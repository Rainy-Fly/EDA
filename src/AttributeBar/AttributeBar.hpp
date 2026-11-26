#pragma once
#include<wx/wx.h>
#include<string>
#include<functional>
#include"../Theme/CardPanel.hpp"

class CanvasItem;
class MetaData;
class wxScrolledWindow;

// 属性栏：CardPanel，维持对“当前元件”(CanvasItem*)的引用，
// 显示该元件的信息（名称/ID/类型/坐标），以及其元数据中的 DataBits、输入/输出数、描述、通用参数等。
// 元数据值可编辑：编辑框内容变化时写回【当前元件自己的元数据】(MetaData)，不影响其他元件。
// 由外部（demoMainFrame 等）把画布选中/放置的元件通过 set_item 注入；
// 传 nullptr 表示当前没有选中元件（显示占位提示）。
class AttributeBar : public CardPanel{
public:
    explicit AttributeBar(wxWindow* parent);
    ~AttributeBar() override = default;

    // 设置当前元件并刷新显示
    void set_item(CanvasItem* item);
    // 当前元件（nullptr 表示未选择）
    CanvasItem* get_item() const { return current_item; }

    // 注册“属性被编辑”回调：编辑框写回元数据成功后触发，
    // 供菜单栏把项目标记为“有未保存的修改”（传空则取消）
    void set_edited_callback(std::function<void()> callback){
        edited_callback = std::move(callback);
    }

private:
    CanvasItem* current_item;   //指向当前元件的引用（不拥有，由画布管理）
    wxScrolledWindow* scroller_; //属性行滚动容器（参数多时不会截断）
    wxSizer* content_sizer;     //属性行容器（每次刷新重建）
    bool updating;              //重建期间抑制编辑框写回
    std::function<void()> edited_callback;   //属性编辑回调（可为空）

    void rebuild();                                             //按 current_item 重建属性行
    void add_label_value(wxSizer* sizer, const wxString& label,
                         const wxString& value,
                         const wxColour& value_colour = wxNullColour);   //只读行“标签: 值”
    void add_editable_value(wxSizer* sizer, const wxString& label,
                            const std::string& meta_key,
                            const wxString& value);             //可编辑行：改后写回元数据
    // 可编辑行：改后写回【元件实例】而不是元数据（位号/值属于实例，见于 CanvasItem）
    void add_instance_value(wxSizer* sizer, const wxString& label,
                            bool is_reference, const wxString& value);
    void add_footprint_value(wxSizer* sizer, CanvasItem* item);  //封装行：可编辑下拉框
    void set_footprint_value(CanvasItem* item,
                             const std::string& value);         //写回实例封装覆盖
    static void set_metadata_value(MetaData* md, const std::string& key,
                                   const std::string& value);   //把新值写入元数据
};
