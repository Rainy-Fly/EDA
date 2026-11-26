#include"./AttributeBar.hpp"
#include"../Canva/CanvasItem.hpp"
#include"../Canva/MetaData.hpp"

#include<wx/statline.h>
#include<wx/scrolwin.h>
#include<wx/combobox.h>
#include<wx/weakref.h>
#include"../Theme/Theme.hpp"

#include<memory>
#include<string>
#include<vector>

namespace{

// 封装名首尾空白会变成导出网表里的脏字符串；只裁空白，不改大小写。
std::string trim_footprint(const std::string& text){
    const std::size_t begin = text.find_first_not_of(" \t\r\n");
    if(begin == std::string::npos) return std::string();
    const std::size_t end = text.find_last_not_of(" \t\r\n");
    return text.substr(begin, end - begin + 1);
}

} // namespace

AttributeBar::AttributeBar(wxWindow* parent)
    : CardPanel(parent, wxID_ANY, wxString::FromUTF8("属性"), false,
                parent->FromDIP(UiTheme::SpaceXs)),
      current_item(nullptr), updating(false){
    SetMinSize(wxSize(200, 140));

    //属性行容器：参数多时（IC/继电器/端子提示）可以纵向滚动，而不是被卡片底边截断。
    //标题/卡片边框由 CardPanel 统一画。
    scroller_ = new wxScrolledWindow(this, wxID_ANY, wxDefaultPosition,
                                     wxDefaultSize, wxVSCROLL);
    scroller_->SetBackgroundColour(UiTheme::Surface);
    scroller_->SetScrollRate(0, FromDIP(8));
    Content()->Add(scroller_, 1, wxEXPAND);
    content_sizer = new wxBoxSizer(wxVERTICAL);
    scroller_->SetSizer(content_sizer);
    rebuild();
}

void AttributeBar::set_item(CanvasItem* item){
    current_item = item;
    rebuild();
}

//按 current_item 重建属性行：先清空旧行，再写入当前元件的各项信息。
//重建期间 updating=true，抑制编辑框SetValue触发的写回
void AttributeBar::rebuild(){
    updating = true;
    content_sizer->Clear(true);   //清空旧的属性行（true=连同子窗口一起销毁）

    wxFlexGridSizer* grid = new wxFlexGridSizer(2, 4, 6);
    grid->AddGrowableCol(1, 1);   //值列可伸展（编辑框铺满）

    if(!current_item){
        add_label_value(grid, wxString::FromUTF8("提示"), wxString::FromUTF8("未选择元件\n在画布上点击元件查看属性"));
        content_sizer->Add(grid, 0, wxEXPAND);
        content_sizer->Layout();
        scroller_->FitInside();
        Layout();
        updating = false;
        return;
    }

    MetaData* md = current_item->metadata;

    // 元件基本信息（只读：名称/ID是元件身份标识，坐标非元数据）
    add_label_value(grid, wxString::FromUTF8("名称"),
                    wxString::FromUTF8(current_item->name.c_str()));

    // 输入/输出端子只是仿真测试点，不是物理元件；提示放在最上面，避免参数多时被滚出视野。
    const std::string meta_type = md ? md->get_type() : std::string();
    const bool simulation_terminal =
        meta_type == "IN_TERMINAL" || meta_type == "OUT_TERMINAL" ||
        (md && md->get_category() == "Simulation");
    if(simulation_terminal){
        add_label_value(grid, wxString::FromUTF8("用途"),
                        wxString::FromUTF8("仿真测试点；导出 KiCad 网表时作为测试点(Test Point)元件导出。"),
                        UiTheme::Warning);
    }

    // 放置预览：从调色板/资源树点选元件后，ghost 还没有正式实例 ID 和固定坐标
    if(current_item->ghost_mode){
        add_label_value(grid, wxString::FromUTF8("状态"),
                        wxString::FromUTF8("待放置（单击画布放下）"),
                        UiTheme::Brand700);
        add_label_value(grid, wxString::FromUTF8("ID"),
                        wxString::FromUTF8("—（放置后分配）"));
    }else{
        add_label_value(grid, wxString::FromUTF8("ID"),
                        wxString::Format(wxT("%d"), current_item->id));
    }

    // 类型：通用元件显示元数据类型串（如 "Resistor-IEC-Standard"），门类显示中文名
    wxString type_label = wxString::FromUTF8(item_type_label(current_item->type));
    if(current_item->type == ItemType::GENERIC && current_item->metadata){
        type_label = wxString::FromUTF8(current_item->metadata->get_type().c_str());
    }
    add_label_value(grid, wxString::FromUTF8("类型"), type_label);
    if(current_item->ghost_mode){
        add_label_value(grid, wxString::FromUTF8("坐标"),
                        wxString::FromUTF8("跟随鼠标"));
    }else{
        add_label_value(grid, wxString::FromUTF8("坐标"),
                        wxString::Format(wxT("(%d, %d)"),
                                         current_item->coords_x, current_item->coords_y));
    }

    // 元数据信息（可编辑，写回该元件自己的MetaData）
    if(md){
        const std::string category = md->get_category();
        add_label_value(grid, wxString::FromUTF8("类别"),
                        wxString::FromUTF8(category.c_str()));   //类别只读（结构性）

        // 封装：物理元件的候选来自 footprint_catalog.json；导线/电源地/仿真端子不提供编辑。
        const bool is_wire = dynamic_cast<Linking*>(current_item) != nullptr;
        if(is_wire){
            // 导线/总线没有物理封装，不显示这一行
        }else if(simulation_terminal){
            add_label_value(grid, wxString::FromUTF8("封装"),
                            wxString::FromUTF8("TestPoint（导出时自动使用）"),
                            UiTheme::TextSecondary);
        }else if(category == "Ground" || category == "Source" || category == "Power"){
            // 电源符号只提供全局网络名，没有封装；导出网表时按 power_net 合成网络标签
            add_label_value(grid, wxString::FromUTF8("封装"),
                            wxString::FromUTF8("（不参与 PCB 导出）"),
                            UiTheme::TextSecondary);
        }else{
            add_footprint_value(grid, current_item);
        }

        add_editable_value(grid, wxString::FromUTF8("描述"),
                           "description", wxString::FromUTF8(md->get_description().c_str()));

        // 位号/值属于【实例】而不是元件定义：同一型号的两个电阻位号不同（R1/R2），
        // 值也可能不同（10k/22k）。写回 CanvasItem::reference / value（XML 已支持读写）。
        if(!is_wire){
            add_instance_value(grid, wxString::FromUTF8("位号"), true,
                               wxString::FromUTF8(current_item->reference.c_str()));
            add_instance_value(grid, wxString::FromUTF8("值"), false,
                               wxString::FromUTF8(current_item->value.c_str()));
        }

        // 逻辑门：输入/输出引脚数由符号类型决定（2输入与门、1输入非门…），
        // 是固定属性而非可配置参数，不显示、不可编辑；
        // DataBits（数据位宽）作为可编辑参数保留
        const bool is_gate = (dynamic_cast<LogicGateMetaData*>(md) != nullptr);
        if(LogicGateMetaData* gate = dynamic_cast<LogicGateMetaData*>(md)){
            add_editable_value(grid, wxString::FromUTF8("DataBits"), "DataBits",
                               wxString::Format(wxT("%d"), gate->get_data_bits()));
        }

        // 其余通用参数可编辑。门类已用类型化字段显示 inputs/outputs/DataBits，避免重复；
        // 其他类别（导线/总线/电源…）的 DataBits 等仍从params中显示
        static const std::vector<std::string> hidden = {
            "inputs", "outputs", "DataBits",
        };
        for(const auto& kv : md->get_params()){
            //封装已有专用下拉框；旧内存里若残留 params["footprint"] 也不重复显示
            if(kv.first == "footprint") continue;
            if(is_gate){
                bool skip = false;
                for(const std::string& h : hidden){
                    if(kv.first == h){ skip = true; break; }
                }
                if(skip) continue;
            }
            add_editable_value(grid, wxString::FromUTF8(kv.first.c_str()),
                               kv.first, wxString::FromUTF8(kv.second.c_str()));
        }
    }else{
        add_label_value(grid, wxString::FromUTF8("元数据"),
                        wxString::FromUTF8("（无）"));
    }

    content_sizer->Add(grid, 0, wxEXPAND);
    content_sizer->Layout();
    scroller_->FitInside();
    Layout();
    updating = false;
}

//把编辑后的新值写入【当前元件的元数据】。
//门类的inputs/outputs/DataBits走类型化setter（同时更新params）；
//description走基类setter；其余写入通用params表
void AttributeBar::set_metadata_value(MetaData* md, const std::string& key,
                                      const std::string& value){
    if(!md) return;
    auto to_int = [&](int def)->int{
        try{ return std::stoi(value); }catch(...){ return def; }
    };
    if(LogicGateMetaData* gate = dynamic_cast<LogicGateMetaData*>(md)){
        if(key == "inputs"){    gate->set_inputs(to_int(gate->get_inputs()));    return; }
        if(key == "outputs"){   gate->set_outputs(to_int(gate->get_outputs()));  return; }
        if(key == "DataBits"){  gate->set_data_bits(to_int(gate->get_data_bits())); return; }
    }
    if(key == "description"){ md->set_description(value); return; }
    md->params[key] = value;
}

//封装行“标签: [可编辑下拉框]”
//候选 = 定义默认 + footprint_catalog 中与引脚数兼容的项 + 当前实例值（自定义/旧项目）。
//输入框同时兼作搜索框：输入任意子串会过滤下拉候选（不区分大小写）。
void AttributeBar::add_footprint_value(wxSizer* sizer, CanvasItem* item){
    if(!item) return;
    wxWindow* parent = scroller_ ? static_cast<wxWindow*>(scroller_) : this;
    wxStaticText* lbl = new wxStaticText(parent, wxID_ANY, wxString::FromUTF8("封装"));
    lbl->SetForegroundColour(UiTheme::TextSecondary);

    std::vector<std::string> choices;
    if(item->metadata){
        // 引脚数用元件定义的显式引脚数；旧定义没有引脚时不过滤（0 表示未知）。
        choices = item->metadata->usable_footprints(item->metadata->pins.size());
    }
    const std::string current = item->effective_footprint();
    if(!current.empty()){
        bool found = false;
        for(const std::string& choice : choices){
            if(choice == current){ found = true; break; }
        }
        if(!found) choices.insert(choices.begin(), current);
    }

    wxArrayString items;
    for(const std::string& choice : choices)
        items.Add(wxString::FromUTF8(choice.c_str()));

    wxComboBox* combo = new wxComboBox(parent, wxID_ANY,
                                       wxString::FromUTF8(current.c_str()),
                                       wxDefaultPosition, wxSize(160, -1),
                                       items, wxTE_PROCESS_ENTER);
    combo->SetBackgroundColour(UiTheme::Surface);
    combo->SetForegroundColour(UiTheme::Text);
    combo->SetMinSize(wxSize(160, -1));
    combo->SetToolTip(wxString::FromUTF8(current.c_str()));

    // 封装搜索：wxComboBox 没有内置的“子串过滤”，输入时重建自己的候选项，
    // 只保留包含输入串的项（不区分大小写）。输入框内容不会被改掉：
    // wxComboBox::Clear 会连文本一起清空，所以重建后要把原文恢复到光标位置。
    auto filtering = std::make_shared<bool>(false);
    auto apply_filter = [combo, items, filtering](const wxString& text, bool popup){
        if(*filtering) return;
        *filtering = true;

        const wxString needle = text.Lower();
        wxArrayString matches;
        bool has_match = false;
        bool exact_match = false;
        for(const wxString& item : items){
            if(item == text) exact_match = true;
            if(needle.empty() || item.Lower().Find(needle) != wxNOT_FOUND){
                matches.Add(item);
                has_match = true;
            }
        }
        // 输入完整候选名时不缩小列表、也不再自动展开：这通常是从下拉里点选
        // 或直接粘贴完整封装名，再过滤只会让列表只剩一项。
        if(exact_match){
            matches = items;
            has_match = false;
        }
        // 没有匹配时恢复完整列表：用户可能正在输入候选表之外的自定义封装名。
        if(matches.IsEmpty()) matches = items;

        const wxString current_text = combo->GetValue();
        const long insertion = combo->GetInsertionPoint();
        combo->Freeze();
        combo->Clear();          // 会同时清空文本，下面恢复
        for(const wxString& item : matches) combo->Append(item);
        combo->ChangeValue(current_text);
        combo->SetInsertionPoint(insertion);
        combo->Thaw();

        *filtering = false;
        // 有匹配且用户正在这个输入框里打字时才自动展开，避免输入自定义名字
        // 时反复弹出完整列表，也避免程序化改值（如载入项目）时突然弹下拉。
        if(popup && has_match && !needle.empty() && combo->HasFocus()) combo->Popup();
    };

    auto commit = [this, item, combo, filtering, items, apply_filter](){
        if(updating || *filtering || !item) return;   //重建/过滤期间的事件：忽略

        // 搜索到一半就回车/点走时，不要把 "0805" 这种搜索词当封装写进网表：
        // 恰好一个候选时直接采用它；匹配多个候选时恢复原来的生效封装。
        const wxString typed = combo->GetValue();
        const std::string trimmed = trim_footprint(typed.ToStdString());
        std::string value = trimmed;
        if(!trimmed.empty()){
            const wxString query = wxString::FromUTF8(trimmed.c_str()).Lower();
            int match_count = 0;
            std::string only_match;
            bool exact = false;
            for(const wxString& candidate : items){
                if(candidate == typed){ exact = true; break; }
                if(candidate.Lower().Find(query) != wxNOT_FOUND){
                    ++match_count;
                    only_match = candidate.ToStdString();
                }
            }
            if(!exact){
                if(match_count == 1)
                    value = only_match;
                else if(match_count > 1)
                    value = item->effective_footprint();
            }
        }

        set_footprint_value(item, value);
        const wxString normalized = wxString::FromUTF8(item->effective_footprint().c_str());
        if(combo->GetValue() != normalized) combo->ChangeValue(normalized);
        combo->SetToolTip(normalized);
        // 选定/失焦/回车后恢复完整候选列表，下次点开下拉仍能看到所有封装。
        apply_filter(wxEmptyString, false);
    };
    // 聚焦时全选当前封装名：用户直接输入 "0805" 就是替换成搜索词，
    // 而不是在很长的默认封装名末尾追加。
    combo->Bind(wxEVT_SET_FOCUS, [combo](wxFocusEvent& e){
        // 控件可能在 CallAfter 执行前被属性栏重建销毁，用 weak ref 避免悬空
        wxWeakRef<wxComboBox> weak(combo);
        combo->CallAfter([weak]{
            if(weak) weak->SelectAll();
        });
        e.Skip();
    });
    combo->Bind(wxEVT_TEXT, [apply_filter, combo](wxCommandEvent&){
        apply_filter(combo->GetValue(), true);
    });
    combo->Bind(wxEVT_COMBOBOX, [commit, combo](wxCommandEvent&){
        // 过滤后的列表里选中的是完整封装名；显式取列表项，避免依赖
        // Windows 在 CBN_SELCHANGE 与 EN_CHANGE 之间的先后顺序。
        const int selection = combo->GetSelection();
        if(selection != wxNOT_FOUND) combo->ChangeValue(combo->GetString(selection));
        commit();
    });
    combo->Bind(wxEVT_TEXT_ENTER, [commit](wxCommandEvent&){ commit(); });
    combo->Bind(wxEVT_KILL_FOCUS, [commit](wxFocusEvent& e){ commit(); e.Skip(); });

    sizer->Add(lbl, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
    sizer->Add(combo, 1, wxEXPAND);
}

//把封装写回【当前元件实例】：
//空值或等于定义默认值 -> 清空实例覆盖（表示跟随定义默认）；否则存实例覆盖。
//封装是结构化属性，不再同步写 metadata->params["footprint"]，避免双来源。
void AttributeBar::set_footprint_value(CanvasItem* item, const std::string& value){
    if(!item) return;
    const std::string before = item->effective_footprint();
    const std::string trimmed = trim_footprint(value);
    const std::string default_footprint =
        item->metadata ? item->metadata->footprint : std::string();

    if(trimmed.empty() || trimmed == default_footprint)
        item->footprint.clear();
    else
        item->footprint = trimmed;

    //只有生效封装真的变了才标记未保存
    if(item->effective_footprint() != before && edited_callback)
        edited_callback();
}

//只读行“标签: 值”
void AttributeBar::add_label_value(wxSizer* sizer, const wxString& label,
                                   const wxString& value,
                                   const wxColour& value_colour){
    wxWindow* parent = scroller_ ? static_cast<wxWindow*>(scroller_) : this;
    wxStaticText* lbl = new wxStaticText(parent, wxID_ANY, label);
    lbl->SetForegroundColour(UiTheme::TextSecondary);
    wxStaticText* val = new wxStaticText(parent, wxID_ANY, value);
    val->SetForegroundColour(value_colour.IsOk() ? value_colour : UiTheme::Text);
    sizer->Add(lbl, 0, wxALIGN_TOP | wxRIGHT, 8);
    sizer->Add(val, 1, wxALIGN_TOP | wxEXPAND);
}

//可编辑行“标签: [编辑框]”：内容变化时写回元数据
void AttributeBar::add_editable_value(wxSizer* sizer, const wxString& label,
                                      const std::string& meta_key,
                                      const wxString& value){
    wxWindow* parent = scroller_ ? static_cast<wxWindow*>(scroller_) : this;
    wxStaticText* lbl = new wxStaticText(parent, wxID_ANY, label);
    lbl->SetForegroundColour(UiTheme::TextSecondary);
    wxTextCtrl* edit = new wxTextCtrl(parent, wxID_ANY, value, wxDefaultPosition,
                                      wxSize(120, -1));
    edit->SetBackgroundColour(UiTheme::Surface);
    edit->SetForegroundColour(UiTheme::Text);
    edit->Bind(wxEVT_TEXT, [this, meta_key](wxCommandEvent& e){
        if(updating) return;   //重建期SetValue触发的TEXT事件：忽略
        if(!current_item) return;
        wxTextCtrl* tc = dynamic_cast<wxTextCtrl*>(e.GetEventObject());
        if(tc){
            set_metadata_value(current_item->metadata, meta_key,
                               tc->GetValue().ToStdString());
            //改属性也是改项目内容：通知菜单栏标记“未保存”
            if(edited_callback) edited_callback();
        }
    });
    sizer->Add(lbl, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
    sizer->Add(edit, 1, wxEXPAND);
}

//可编辑行“标签: [编辑框]”：写回【元件实例】的位号/值（不是元数据）。
//这两项在项目 XML 里是 <component reference=… value=…>，属于实例覆盖，见 ProjectFile。
void AttributeBar::add_instance_value(wxSizer* sizer, const wxString& label,
                                      bool is_reference, const wxString& value){
    wxWindow* parent = scroller_ ? static_cast<wxWindow*>(scroller_) : this;
    wxStaticText* lbl = new wxStaticText(parent, wxID_ANY, label);
    lbl->SetForegroundColour(UiTheme::TextSecondary);
    wxTextCtrl* edit = new wxTextCtrl(parent, wxID_ANY, value, wxDefaultPosition,
                                      wxSize(120, -1));
    edit->SetBackgroundColour(UiTheme::Surface);
    edit->SetForegroundColour(UiTheme::Text);
    edit->Bind(wxEVT_TEXT, [this, is_reference](wxCommandEvent& e){
        if(updating) return;   //重建期SetValue触发的TEXT事件：忽略
        if(!current_item) return;
        wxTextCtrl* tc = dynamic_cast<wxTextCtrl*>(e.GetEventObject());
        if(!tc) return;
        std::string text = tc->GetValue().ToStdString();
        std::string& target = is_reference ? current_item->reference : current_item->value;
        if(target == text) return;   //没变：不标记未保存（避免空敲）
        target = text;
        //改位号/值也是改项目内容：通知菜单栏标记"未保存"，同时让画布重画标注
        if(edited_callback) edited_callback();
    });
    sizer->Add(lbl, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
    sizer->Add(edit, 1, wxEXPAND);
}
