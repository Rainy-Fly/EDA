#include"./Communicate.hpp"

#include<curl/curl.h>
#include<cstdlib>
#include<algorithm>
#include<map>
#include<memory>

namespace{

// libcurl 全局初始化（进程内只做一次；不调用 global_cleanup，程序退出交给系统回收）
void ensure_curl_init(){
    static const bool init = []{
        curl_global_init(CURL_GLOBAL_DEFAULT);
        return true;
    }();
    (void)init;
}

// libcurl 写回调：把响应体累积进 std::string
size_t write_cb(char* ptr, size_t size, size_t nmemb, void* userdata){
    auto* buf = static_cast<std::string*>(userdata);
    buf->append(ptr, size * nmemb);
    return size * nmemb;
}

// libcurl 进度回调：abort 返回true时中断（非0退出码）。
// 注意：判断中断必须写 (*abort)() 真正调用函数；
// 写 (abort && *abort) 时 *abort 在布尔上下文只会调 operator bool()（判非空），
// 只要函数非空就恒为 true，会把所有请求立即中断（CURLE_ABORTED_BY_CALLBACK）
int progress_cb(void* userdata, curl_off_t, curl_off_t, curl_off_t, curl_off_t){
    auto* abort = static_cast<const std::function<bool()>*>(userdata);
    if(!abort) return 0;              //没有中断回调：永不中断
    return (*abort)() ? 1 : 0;        //真正调用回调，按返回值决定是否中断
}

// ---------------------- 流式（SSE）解析 ----------------------

// 一个 SSE 数据块（`data: {...}` 或 `data: [DONE]`）的解析状态。
struct StreamCtx{
    std::string content;                    //已累积的文本
    Json::Value tool_calls;                 //工具调用分片（按 index 合并）
    std::string finish_reason;
    bool done = false;                      //收到 [DONE]
    std::string line;                       //行缓冲（跨 write_cb 调用）
    std::string raw;                        //原始响应（错误诊断用）
    std::function<void(const std::string&)> on_text;
};

// 合并一个 tool_calls 分片进累积结构。
// 流式接口把工具调用拆成多个 delta（同 index 的 id/name/arguments 分片出现），
// 必须按 index 合并：arguments 是 JSON 字符串，逐片拼接。
void merge_tool_call(Json::Value& accumulator, const Json::Value& piece){
    if(!piece.isObject()) return;
    const int index = piece.get("index", -1).asInt();
    if(index < 0) return;
    if(!accumulator.isObject()) accumulator = Json::objectValue;
    Json::Value& slot = accumulator[std::to_string(index)];
    if(slot.isNull()) slot = Json::objectValue;
    if(piece.isMember("id") && piece["id"].isString())
        slot["id"] = piece["id"];
    if(piece.isMember("function") && piece["function"].isObject()){
        if(!slot.isMember("function")) slot["function"] = Json::objectValue;
        const Json::Value& fn = piece["function"];
        if(fn.isMember("name") && fn["name"].isString())
            slot["function"]["name"] = fn["name"];
        if(fn.isMember("arguments") && fn["arguments"].isString()){
            std::string prev = slot["function"].isMember("arguments")
                                   ? slot["function"]["arguments"].asString()
                                   : "";
            slot["function"]["arguments"] = prev + fn["arguments"].asString();
        }
    }
}

// 处理一行 SSE 数据：`data: <payload>` 或 `data: [DONE]`。
// 其余行（event:/id:/注释/空行）忽略。
void process_sse_line(StreamCtx& ctx, const std::string& line){
    if(line.rfind("data:", 0) != 0) return;
    std::string payload = line.substr(5);
    if(!payload.empty() && payload.front() == ' ') payload.erase(payload.begin());
    if(payload == "[DONE]"){
        ctx.done = true;
        return;
    }
    if(payload.empty()) return;

    Json::Value root;
    {
        Json::CharReaderBuilder builder;
        std::unique_ptr<Json::CharReader> reader(builder.newCharReader());
        std::string errs;
        if(!reader->parse(payload.data(), payload.data() + payload.size(), &root, &errs) ||
           !root.isObject()){
            return;   //非 JSON 块（注释/异常块）忽略，不打断流
        }
    }
    const Json::Value& choices = root["choices"];
    if(!choices.isArray() || choices.empty()) return;
    const Json::Value& delta = choices[0]["delta"];
    if(delta.isObject()){
        if(delta.isMember("content") && delta["content"].isString()){
            const std::string text = delta["content"].asString();
            ctx.content += text;
            if(ctx.on_text) ctx.on_text(text);
        }
        if(delta.isMember("tool_calls") && delta["tool_calls"].isArray()){
            for(const Json::Value& piece : delta["tool_calls"])
                merge_tool_call(ctx.tool_calls, piece);
        }
    }
    if(choices[0].isMember("finish_reason") && choices[0]["finish_reason"].isString()){
        ctx.finish_reason = choices[0]["finish_reason"].asString();
    }
}

// libcurl 写回调（流式）：把字节按行切分喂给 process_sse_line
size_t sse_write_cb(char* ptr, size_t size, size_t nmemb, void* userdata){
    auto* ctx = static_cast<StreamCtx*>(userdata);
    const size_t n = size * nmemb;
    ctx->raw.append(ptr, n);
    ctx->line.append(ptr, n);
    std::string::size_type pos = 0;
    while(true){
        const std::string::size_type nl = ctx->line.find('\n', pos);
        if(nl == std::string::npos) break;
        std::string line = ctx->line.substr(pos, nl - pos);
        pos = nl + 1;
        if(!line.empty() && line.back() == '\r') line.pop_back();
        process_sse_line(*ctx, line);
    }
    ctx->line.erase(0, pos);
    return n;
}

// 把按 index 合并的分片 map 组装成标准 tool_calls 数组
Json::Value finalize_tool_calls(const Json::Value& accumulator){
    Json::Value array(Json::arrayValue);
    if(!accumulator.isObject()) return array;
    std::vector<std::string> keys;
    for(const auto& key : accumulator.getMemberNames()) keys.push_back(key);
    std::sort(keys.begin(), keys.end(),
              [](const std::string& a, const std::string& b){
                  return std::atoi(a.c_str()) < std::atoi(b.c_str());
              });
    for(const std::string& key : keys){
        const Json::Value& slot = accumulator[key];
        if(!slot.isObject()) continue;
        Json::Value call;
        call["id"] = slot.get("id", Json::Value("")).asString();
        call["type"] = "function";
        call["function"] = slot["function"];
        array.append(call);
    }
    return array;
}

} // namespace

namespace Agent{

ChatResponse ChatCompletions(const std::string& base_url,
                             const std::string& api_key,
                             const std::string& model,
                             const Json::Value& messages,
                             const Json::Value& tools,
                             const std::function<bool()>& abort){
    ChatResponse resp;
    ensure_curl_init();

    // 组请求体
    Json::Value body;
    body["model"] = model.empty() ? "deepseek-chat" : model;
    body["messages"] = messages;
    if(tools.isArray() && !tools.empty()){
        body["tools"] = tools;
        body["tool_choice"] = "auto";
    }
    const std::string payload = body.toStyledString();

    // URL：base_url + /chat/completions（去掉多余的末尾斜杠）
    std::string url = base_url;
    while(!url.empty() && url.back() == '/') url.pop_back();
    url += "/chat/completions";

    std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> curl(
        curl_easy_init(), &curl_easy_cleanup);
    if(!curl){
        resp.error = "curl_easy_init 失败";
        return resp;
    }

    // 请求头
    curl_slist* headers = nullptr;
    headers = curl_slist_append(headers, "Content-Type: application/json");
    if(!api_key.empty()){
        headers = curl_slist_append(headers,
            (std::string("Authorization: Bearer ") + api_key).c_str());
    }
    std::string response_body;

    curl_easy_setopt(curl.get(), CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl.get(), CURLOPT_POST, 1L);
    curl_easy_setopt(curl.get(), CURLOPT_POSTFIELDS, payload.c_str());
    curl_easy_setopt(curl.get(), CURLOPT_POSTFIELDSIZE_LARGE, (curl_off_t)payload.size());
    curl_easy_setopt(curl.get(), CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl.get(), CURLOPT_WRITEFUNCTION, write_cb);
    curl_easy_setopt(curl.get(), CURLOPT_WRITEDATA, &response_body);
    curl_easy_setopt(curl.get(), CURLOPT_CONNECTTIMEOUT, 15L);   //建连超时15s
    //整体超时1200s（20分钟）：AI 回复走非流式接口，服务器要生成完整响应才返回；
    //复杂任务下 agent 多轮工具调用会让上下文增长、单轮回复变长，生成时间可能超过
    //600s（此前已从 180s 提到 600s 仍会偶发超时），故放宽到 1200s。
    curl_easy_setopt(curl.get(), CURLOPT_TIMEOUT, 1200L);
    curl_easy_setopt(curl.get(), CURLOPT_USERAGENT, "TinyEDA-Agent/0.1");
    //自动解压 gzip 等：不设置的话，若网络环境强制压缩，响应体会变成乱码解析失败
    curl_easy_setopt(curl.get(), CURLOPT_ACCEPT_ENCODING, "");
    if(abort){
        curl_easy_setopt(curl.get(), CURLOPT_NOPROGRESS, 0L);    //启用进度回调以便中断
        curl_easy_setopt(curl.get(), CURLOPT_XFERINFOFUNCTION, progress_cb);
        curl_easy_setopt(curl.get(), CURLOPT_XFERINFODATA, &abort);
    }

    const CURLcode rc = curl_easy_perform(curl.get());
    curl_slist_free_all(headers);

    if(rc != CURLE_OK){
        resp.error = std::string("网络请求失败: ") + curl_easy_strerror(rc);
        if(rc == CURLE_OPERATION_TIMEDOUT){
            resp.error += "（超过1200秒未收到完整响应：请求已发出且连接正常，"
                          "通常是非流式接口在等服务端生成完整回复，"
                          "复杂任务/长回复/推理模型或高峰期时容易超时。"
                          "请稍后重试；若持续出现，可确认模型为 deepseek-chat 而非推理模型，"
                          "或清空对话历史减小上下文）";
        }
        return resp;
    }

    long http_code = 0;
    curl_easy_getinfo(curl.get(), CURLINFO_RESPONSE_CODE, &http_code);

    // 非2xx：先给错误，尽量带出服务器信息。
    // 注意响应体可能不是 JSON（例如 DeepSeek 不带 key 时返回纯文本
    // "Authentication Fails (governor)"），不能先解析 JSON 再报错
    if(http_code < 200 || http_code >= 300){
        std::string detail;
        Json::Value root;
        {
            Json::CharReaderBuilder builder;
            std::unique_ptr<Json::CharReader> reader(builder.newCharReader());
            std::string errs;
            if(reader->parse(response_body.data(),
                             response_body.data() + response_body.size(),
                             &root, &errs) && root.isObject()){
                if(root.isMember("error") && root["error"].isObject()){
                    const Json::Value& e = root["error"];
                    if(e.isMember("message")) detail = e["message"].asString();
                    if(e.isMember("type"))    detail += std::string(" (") + e["type"].asString() + ")";
                }else if(root.isMember("message")){
                    detail = root["message"].asString();
                }
            }
        }
        if(detail.empty()){
            // 响应体不是JSON：把原文贴出来（截断），一眼能看出是谁在拒绝
            if(!response_body.empty()){
                detail = response_body;
                if(detail.size() > 200) detail = detail.substr(0, 200) + "…(截断)";
            }else{
                detail = "(空响应体)";
            }
        }
        resp.error = "HTTP " + std::to_string(http_code) + ": " + detail;
        if(http_code == 401){
            resp.error += api_key.empty()
                ? "（未提供 API Key：请在设置面板填写并点击“保存并设为当前”）"
                : "（API Key 无效或已失效，请检查设置）";
        }
        return resp;
    }

    // 2xx：解析 JSON 响应
    Json::Value root;
    {
        Json::CharReaderBuilder builder;
        std::unique_ptr<Json::CharReader> reader(builder.newCharReader());
        std::string errs;
        if(!reader->parse(response_body.data(), response_body.data() + response_body.size(),
                          &root, &errs)){
            resp.error = "响应不是合法JSON: " + errs + " (HTTP " + std::to_string(http_code) + ")";
            return resp;
        }
    }
    resp.raw = root;

    // 取 choices[0].message
    const Json::Value& choices = root["choices"];
    if(!choices.isArray() || choices.empty()){
        resp.error = "响应缺少 choices";
        return resp;
    }
    const Json::Value& message = choices[0]["message"];
    if(!message.isObject()){
        resp.error = "响应缺少 message";
        return resp;
    }
    if(message.isMember("content") && message["content"].isString()){
        resp.content = message["content"].asString();
    }
    if(message.isMember("tool_calls")){
        resp.tool_calls = message["tool_calls"];
    }
    if(choices[0].isMember("finish_reason") && choices[0]["finish_reason"].isString()){
        resp.finish_reason = choices[0]["finish_reason"].asString();
    }
    resp.ok = true;
    return resp;
}

ChatResponse ChatCompletionsStream(const std::string& base_url,
                                   const std::string& api_key,
                                   const std::string& model,
                                   const Json::Value& messages,
                                   const Json::Value& tools,
                                   const std::function<void(const std::string&)>& on_text,
                                   const std::function<bool()>& abort){
    ChatResponse resp;
    ensure_curl_init();

    // 组请求体（stream=true）
    Json::Value body;
    body["model"] = model.empty() ? "deepseek-chat" : model;
    body["messages"] = messages;
    if(tools.isArray() && !tools.empty()){
        body["tools"] = tools;
        body["tool_choice"] = "auto";
    }
    body["stream"] = true;
    const std::string payload = body.toStyledString();

    std::string url = base_url;
    while(!url.empty() && url.back() == '/') url.pop_back();
    url += "/chat/completions";

    std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> curl(
        curl_easy_init(), &curl_easy_cleanup);
    if(!curl){
        resp.error = "curl_easy_init 失败";
        return resp;
    }

    curl_slist* headers = nullptr;
    headers = curl_slist_append(headers, "Content-Type: application/json");
    if(!api_key.empty()){
        headers = curl_slist_append(headers,
            (std::string("Authorization: Bearer ") + api_key).c_str());
    }

    StreamCtx ctx;
    ctx.on_text = on_text;
    //原始响应直接由 sse_write_cb 累积进 ctx.raw（错误诊断用）

    curl_easy_setopt(curl.get(), CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl.get(), CURLOPT_POST, 1L);
    curl_easy_setopt(curl.get(), CURLOPT_POSTFIELDS, payload.c_str());
    curl_easy_setopt(curl.get(), CURLOPT_POSTFIELDSIZE_LARGE, (curl_off_t)payload.size());
    curl_easy_setopt(curl.get(), CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl.get(), CURLOPT_WRITEFUNCTION, sse_write_cb);
    curl_easy_setopt(curl.get(), CURLOPT_WRITEDATA, &ctx);
    curl_easy_setopt(curl.get(), CURLOPT_CONNECTTIMEOUT, 15L);   //建连超时15s
    //整体兜底超时1200s：流式下服务端持续发数据不会触发；只在连接挂死时兜底
    curl_easy_setopt(curl.get(), CURLOPT_TIMEOUT, 1200L);
    curl_easy_setopt(curl.get(), CURLOPT_USERAGENT, "TinyEDA-Agent/0.1");
    curl_easy_setopt(curl.get(), CURLOPT_ACCEPT_ENCODING, "");
    if(abort){
        curl_easy_setopt(curl.get(), CURLOPT_NOPROGRESS, 0L);
        curl_easy_setopt(curl.get(), CURLOPT_XFERINFOFUNCTION, progress_cb);
        curl_easy_setopt(curl.get(), CURLOPT_XFERINFODATA, &abort);
    }

    const CURLcode rc = curl_easy_perform(curl.get());
    curl_slist_free_all(headers);

    if(rc != CURLE_OK){
        resp.error = std::string("网络请求失败: ") + curl_easy_strerror(rc);
        if(rc == CURLE_OPERATION_TIMEDOUT){
            resp.error += "（超过1200秒连接无活动：流式请求下服务端应持续返回数据，"
                          "若仍超时通常是网络中断或服务端卡死，请稍后重试）";
        }
        return resp;
    }

    long http_code = 0;
    curl_easy_getinfo(curl.get(), CURLINFO_RESPONSE_CODE, &http_code);

    // 非2xx：错误信息可能以 JSON（error.message）或纯文本返回，都放进 error
    if(http_code < 200 || http_code >= 300){
        std::string detail;
        Json::Value root;
        {
            Json::CharReaderBuilder builder;
            std::unique_ptr<Json::CharReader> reader(builder.newCharReader());
            std::string errs;
            if(reader->parse(ctx.raw.data(),
                             ctx.raw.data() + ctx.raw.size(),
                             &root, &errs) && root.isObject()){
                if(root.isMember("error") && root["error"].isObject()){
                    const Json::Value& e = root["error"];
                    if(e.isMember("message")) detail = e["message"].asString();
                    if(e.isMember("type"))    detail += std::string(" (") + e["type"].asString() + ")";
                }else if(root.isMember("message")){
                    detail = root["message"].asString();
                }
            }
        }
        if(detail.empty()){
            detail = ctx.raw.empty() ? "(空响应体)"
                                     : ctx.raw.substr(0, 200) + "…(截断)";
        }
        resp.error = "HTTP " + std::to_string(http_code) + ": " + detail;
        if(http_code == 401){
            resp.error += api_key.empty()
                ? "（未提供 API Key：请在设置面板填写并点击“保存并设为当前”）"
                : "（API Key 无效或已失效，请检查设置）";
        }
        return resp;
    }

    // 2xx：拼好的内容/工具调用/finish_reason 已在 SSE 解析中累积
    resp.content = ctx.content;
    resp.tool_calls = finalize_tool_calls(ctx.tool_calls);
    resp.finish_reason = ctx.finish_reason;
    resp.ok = true;
    return resp;
}

} // namespace Agent
