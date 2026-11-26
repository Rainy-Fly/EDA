#pragma once
#include <string>
#include <vector>

namespace Simulation{ struct SimProject; }

// 简单 ERC（电气规则检查，Electrical Rule Check）模块（src/ERC）：
// 输入是"画布项目"的仿真视图 Simulation::SimProject（由 SimulationBridge 从
// DealProjectXML::ProjectData 转换而来，与"模拟"菜单看到的是同一份连接关系），
// 输出是一组诊断条目；GUI 侧（主窗口）把 error 级条目对应的元件/导线交给画布
// 标红，并把全部条目显示在右侧的 ERC 结果面板里。
//
// 规则（刻意保持"简单"，覆盖最常见的连线错误）：
//   1) 逻辑门输入引脚未连接 / 所在网络没有驱动源（悬空）       -> error
//   2) 逻辑门输出引脚没有接任何负载                           -> warning
//   3) 端子/灯/探针没有接线                                   -> warning
//   4) 元件完全没有接线                                       -> error（无源/被动元件 -> warning）
//   5) 同一网络有多个输出端（输出与输出短接）                 -> error
//   6) 同一网络既有输出端又有电源/地，或多个电源/地符号        -> error / warning
//   7) 电源正极与地（电源负极）接在同一网络                   -> error
//   8) 孤立导线：两端都没有接到任何元件                       -> warning
//   9) 元件没有引脚定义                                       -> error
// 标了 no_connect 的引脚不参与"未连接"检查（有意不接）。
namespace Erc{

// 一条 ERC 诊断：componentIds / wireIds 指明画布上要标红的对象
//（元件ID / 导线ID，与画布 CanvasItem::id 一致）
struct ErcDiagnostic{
    std::string severity;               //"error" / "warning"
    std::string code;                   //稳定代码，如 ERC_GATE_INPUT_FLOATING
    std::string message;                //给人看的说明（含元件名/ID/引脚）
    std::vector<int> componentIds;      //相关元件（画布标红对象）
    std::vector<int> wireIds;           //相关导线（画布标红对象）
};

struct ErcResult{
    std::vector<ErcDiagnostic> diagnostics;

    bool ok() const;                    //没有任何 error 级诊断
    int errorCount() const;
    int warningCount() const;
};

ErcResult check(const Simulation::SimProject& project);

} // namespace Erc
