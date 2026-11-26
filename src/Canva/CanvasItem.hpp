#pragma once
#include<string>
#include<map>
#include<vector>
#include<wx/wx.h>
#include"./MetaData.hpp"

// 元件类型：每类元器件都是一个type。
// load_config 根据 type/name 从 src/metadata/*.json 中读取元数据并返回 MetaData*
enum class ItemType{
    NAND,   // 与非门
    AND,    // 与门
    OR,     // 或门
    NOR,    // 或非门
    XOR,    // 异或门
    XNOR,   // 同或门
    NOT,    // 非门
    WIRE,   // 导线
    GENERIC,// 通用元件（电阻/电容/二极管/…来自电子符号库，类型串由元数据决定）
};

// ItemType -> 类型字符串（与 src/metadata/*.json 中元数据的 type 字段对应，如 "NAND"/"WIRE"）
const char* item_type_name(ItemType type);
// ItemType -> 中文显示名（如 "与非门"），供属性栏等界面显示
const char* item_type_label(ItemType type);

// 从SVG bundle按指定像素尺寸重绘，并去掉wxBitmapBundle::GetBitmap()为HiDPI设置的scale factor。
// 否则GTK按“逻辑尺寸”（物理宽÷scale factor）绘制，会把尺寸变化抵消：
// 例如GetBitmap(24)的scale factor=24/150，实际会按150绘制，图标又大又糊。
// 返回的位图物理尺寸=width×height、scale factor=1（bundle无效时返回空位图）
wxBitmap render_svg(const wxBitmapBundle& svg, int width, int height);

// 可放置元件的父类
class CanvasItem{
public:
    std::string name;   //元件名字，如 "与非门"
    int id;
    int coords_x;  //网格坐标x，用于吸附（锚点：图片中心对应的逻辑坐标）
    int coords_y;  // 网格坐标y,用于吸附
    ItemType type;
    const wxBitmapBundle* svg; //源SVG引用：由ItemSVG从assets提取并共享缓存，构造后不变；放大缩小时由画布按scale重绘成位图（本类不拥有，不释放）
    MetaData* metadata;      //元数据：构造时经 load_config 从 src/metadata/*.json 读取（可能为空）
    bool ghost_mode;         //是否为虚影（放置时跟随鼠标的半透明元件）

    //---- 项目实例状态（XML 2.0）----
    // 这些是“实例覆盖”，不是元件定义本身；默认值来自 metadata。
    int rotation = 0;                 //0/90/180/270，顺时针
    std::string mirror = "none";      //none/x/y；x=水平翻转，y=垂直翻转
    std::string reference;            //位号覆盖（空=使用定义默认/自动编号）
    std::string value;                //值覆盖（空=使用定义默认/参数）
    std::string footprint;            //封装覆盖（空=使用定义默认）
    std::map<std::string, std::string> pin_number_overrides; //引脚ID -> 焊盘号

    // 当前生效封装：实例覆盖优先，否则回退到元件定义默认值。
    // 属性栏显示、保存、导出都应以这个值为准。
    std::string effective_footprint() const{
        return !footprint.empty() ? footprint
                                  : (metadata ? metadata->footprint : std::string());
    }

    //构造函数：持有SVG引用（来自ItemSVG共享缓存，不拥有）与元数据
    CanvasItem(const std::string& name, ItemType type,
               const wxBitmapBundle* svg, MetaData* metadata = nullptr);
    virtual ~CanvasItem();

    //读取配置：从 src/metadata/ 下的JSON文件读取元件元数据（找不到返回nullptr不报错）
    static MetaData* load_config(ItemType type, const std::string& name);

    //从项目文件恢复实例ID时调用：确保后续自增ID不会与已恢复的冲突
    static void reserve_id(int id);

    //把SVG矢量按画布scale重绘成位图（尺寸与虚影状态都没变时直接用缓存，零成本）。
    //元件不再持有子窗口：位图由画布onPaint统一绘制——这样SVG的透明区域才能真的透出
    //画布背景。用wxStaticBitmap时MSW会先用窗口背景色刷一层底（画布没设过背景色 ⇒
    //系统灰），透明像素会变成灰块。
    //  大小 = SVG默认尺寸(150) × scale（限制在[1, MaxDisplaySize]内）
    void update_bitmap(float scale);

    //元件在画布客户区里的矩形：图片中心对准 (coords - offset_coords) × scale
    wxRect display_rect(float scale, const wxPoint& offset_coords) const;

    //命中检测：点是否落在元件显示矩形内（替代原来 item->ui_node->GetRect() 的判定）
    bool hit_test(const wxPoint& pos, float scale, const wxPoint& offset_coords) const;

    //已渲染好的位图（画布onPaint直接画它；尚未渲染时 IsOk()==false）
    const wxBitmap& bitmap() const { return rendered_bitmap; }

private:
    static int next_id;
    int rendered_width;         //当前已渲染位图的尺寸（=0表示尚未渲染）
    int rendered_height;
    int rendered_source_width;  //变换前的源位图尺寸（缓存判断用）
    int rendered_source_height;
    bool rendered_ghost;        //渲染缓存对应的ghost_mode（虚影状态变了要重画）
    int rendered_rotation;      //渲染缓存对应的旋转角
    std::string rendered_mirror;//渲染缓存对应的镜像
    wxBitmap rendered_bitmap;   //当前显示的位图（缓存，避免重复重绘）
};

// 器件实例类	: 与非门、电阻、电容、芯片、模块、子图、连接器、电源/地符号、激励源
class Symbol:public CanvasItem{
public:
    using CanvasItem::CanvasItem;
    //没有自己的窗口：位图由画布onPaint按scale绘制（见CanvasItem::update_bitmap）
};

// 导线端点引用（XML 2.0）。kind 为空表示旧版仅几何连接。
struct WireEndpointRef{
    std::string kind;            //pin/junction/label/free；空=未解析
    int component_id = 0;
    std::string pin_id;
    std::string junction_id;
    std::string label_id;
};

// 连线/网络类	导线、总线、节点、网络标签、电源/地端口、页连接符
class Linking : public CanvasItem{
public:
    using CanvasItem::CanvasItem;
    //连线端点/折点（逻辑坐标coords，已吸附网格）。
    //导线没有位图，由画布onPaint直接绘制折线
    std::vector<wxPoint> points;
    WireEndpointRef start_endpoint;   //电气首端点（优先于首点坐标）
    WireEndpointRef end_endpoint;     //电气末端点
};

// 引脚：相对元件锚点（图片中心）的逻辑网格坐标偏移。
// offset 已经是实例变换（旋转/镜像）后的偏移；id 是元件定义内的稳定逻辑引脚标识。
struct Pin{
    std::string id;       //稳定引脚ID（"IN1"/"OUT"/"B"/"C"/...）
    std::string name;     //显示名（通常与id相同）
    std::string number;   //物理焊盘号（可能为空）
    wxPoint offset;       //相对锚点的网格坐标偏移（如 (-50, -10)）
};

// 对引脚偏移应用实例的旋转/镜像（先镜像，再顺时针旋转）。
// mirror: none/x/y；x=水平翻转，y=垂直翻转。
wxPoint transform_pin_offset(wxPoint offset, int rotation, const std::string& mirror);

// 计算元件的引脚（启发式：与SVG符号的实际引脚不完全一致，仅保证网格对齐，
// 供导线吸附与正交布线使用）：
//   逻辑门：左输入/右输出，纵向均匀分布（来自元数据inputs/outputs）；
//   晶体管：基极左、集电极/发射极右；运放/比较器：反相/同相输入+输出；
//   地：上方引脚；电源：上下引脚；继电器：线圈+触点；其余：左右两引脚。
std::vector<Pin> item_pins(const CanvasItem& item);

// 与 item_pins 相同的引脚布局规则，但不构造 CanvasItem（不消耗全局 id），
// 供网表导出等只读逻辑复用。
std::vector<Pin> item_pins_for(const MetaData* metadata, const std::string& name);

// 把折线锚点序列展开为正交（水平/垂直）折线：相邻锚点之间插入一个拐角点。
// 相邻两点在同一直线时插入退化为无（不产生重复点）。保证导线只有横竖段、无斜线。
std::vector<wxPoint> orthogonal_expand(const std::vector<wxPoint>& anchors);
