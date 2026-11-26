#pragma once
#include <wx/wx.h>
#include <functional>
#include "../Theme/CardPanel.hpp"

class wxStaticText;
class wxTextCtrl;
class ThemedButton;

namespace Erc{ struct ErcResult; }

namespace ErcPanelUI{

// 画布右侧的 ERC 校验结果面板（CardPanel 卡片容器）：
//   顶部一行总结（通过=绿 / 有警告=橙 / 有错误=红），
//   中间是可滚动的诊断列表（错误红字、警告橙字），
//   底部一个「重新检查」按钮（回调由主窗口注入，等价于再点一次菜单）。
// 由主窗口在「工具 → ERC 校验」后把 Erc::ErcResult 填进来并弹出。
class ErcPanel : public CardPanel{
public:
    ErcPanel(wxWindow* parent);

    void set_result(const Erc::ErcResult& result);
    //电路被改动后调用：结果已经不能代表当前电路，在总结行上标注"已过期"
    //（画布上的红色标注此时已被清掉，面板要说明一下原因）
    void set_stale();

    void set_rerun_callback(std::function<void()> callback){
        rerun_callback_ = std::move(callback);
    }

private:
    wxStaticText* summary_;
    wxTextCtrl* log_;
    ThemedButton* rerun_button_;
    std::function<void()> rerun_callback_;
    wxString summary_base_;      //上一次检查的总结文字（标注过期时在它后面追加提示）
    bool has_result_ = false;
    bool stale_ = false;
};

} // namespace ErcPanelUI
