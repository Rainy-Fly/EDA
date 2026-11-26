#pragma once

#include <wx/colour.h>
#include <wx/gdicmn.h>

class wxGraphicsContext;

// TinyEDA 的共享纯白单色主题：页面/卡片纯白、描边与文字为中性灰阶、全部直角、无阴影。
// 仿真电平与语法高亮颜色仍由各自模块管理，避免这里覆盖掉语义编码。
namespace UiTheme{

// 品牌青色已移除；这组 token 保留原名，现在是按明度排的中性灰阶，
// 用来维持原来“主色/次色/强调/浅底”的层级关系。
inline const wxColour Brand950(0x0F, 0x0F, 0x0F);
inline const wxColour Brand900(0x1F, 0x1F, 0x1F);
inline const wxColour Brand800(0x33, 0x33, 0x33);
inline const wxColour Brand700(0x54, 0x54, 0x54);
inline const wxColour Brand500(0x8A, 0x8A, 0x8A);
inline const wxColour Brand200(0xDC, 0xDC, 0xDC);
inline const wxColour Brand100(0xF0, 0xF0, 0xF0);
inline const wxColour Brand50(0xFA, 0xFA, 0xFA);

// 页面与卡片同为纯白：卡片边界只靠 1px 中性灰描边区分。
inline const wxColour Page(0xFF, 0xFF, 0xFF);
inline const wxColour Surface(0xFF, 0xFF, 0xFF);
inline const wxColour Subtle(0xF5, 0xF5, 0xF5);
inline const wxColour Hover(0xF2, 0xF2, 0xF2);
inline const wxColour Pressed(0xE6, 0xE6, 0xE6);
inline const wxColour BorderSubtle(0xE5, 0xE5, 0xE5);
inline const wxColour Border(0xD4, 0xD4, 0xD4);
inline const wxColour BorderStrong(0xB3, 0xB3, 0xB3);
inline const wxColour Text(0x1A, 0x1A, 0x1A);
inline const wxColour TextSecondary(0x59, 0x59, 0x59);
inline const wxColour TextTertiary(0x8C, 0x8C, 0x8C);
inline const wxColour TextDisabled(0xB8, 0xB8, 0xB8);

inline const wxColour ShadowColor(0x00, 0x00, 0x00, 24);
inline const wxColour FocusRing(0x1A, 0x1A, 0x1A, 150);

inline const wxColour Success(0x1F, 0x7A, 0x4D);
inline const wxColour SuccessBg(0xE7, 0xF7, 0xEF);
inline const wxColour Warning(0x9A, 0x5A, 0x00);
inline const wxColour WarningBg(0xFF, 0xF4, 0xE0);
inline const wxColour Danger(0xC9, 0x36, 0x36);
inline const wxColour DangerBg(0xFD, 0xEC, 0xEC);

// 统一尺寸与动效节奏（绘制前用 wxWindow::FromDIP 换算成物理像素）。
// 直角主题：两个半径都是 0；token 与 SetCornerRadius 仍保留，以后可改回圆角。
inline constexpr int RadiusButton = 0;
inline constexpr int RadiusCard = 0;
inline constexpr int SpaceXs = 4;
inline constexpr int SpaceSm = 8;
inline constexpr int SpaceMd = 12;
inline constexpr int SpaceLg = 16;
inline constexpr int HoverMs = 140;
inline constexpr int PressMs = 80;
inline constexpr int SelectMs = 160;

// 颜色插值：t=0 取 a，t=1 取 b。动效使用它把两套状态色平滑过渡。
wxColour Mix(const wxColour& a, const wxColour& b, double t);
// 只替换 alpha，保留 RGB（用于阴影/焦点环）。
wxColour WithAlpha(const wxColour& color, unsigned char alpha);
// Windows 下尊重“在 Windows 中显示动画”设置；其他平台默认开启。
bool AnimationsEnabled();

struct CardStyle{
    wxColour fill = Surface;
    wxColour border = BorderSubtle;
    int radius = RadiusCard;
    bool shadow = false;   // 扁平直角主题默认不画阴影
};

// 卡片与阴影都只画形状，不画文字；文字交给 wxDC，避免 GDI+ 文本发虚。
void DrawSoftShadow(wxGraphicsContext& gc, const wxRect& rect, int radius,
                    int offsetY, int layers, int maxAlpha);
void DrawCard(wxGraphicsContext& gc, const wxRect& rect, const CardStyle& style);

} // namespace UiTheme