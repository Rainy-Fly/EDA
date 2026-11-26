#include "ErcChecker.hpp"

#include "../Simulation/SimulationAdapter.hpp"
#include "../Simulation/SimulationProject.hpp"

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace Erc{
namespace{

// 逻辑门类型（与仿真适配层的 gate 集合保持一致）
bool is_gate_type(const std::string& type){
    static const std::set<std::string> kGates = {
        "AND", "OR", "NOT", "NAND", "NOR", "XOR", "XNOR", "D_FF", "CLK"};
    return kGates.count(type) > 0;
}

// 观察类元件：OUT_TERMINAL / 探针 / 灯（接在输出侧的"看"元件）
bool is_observation_type(const std::string& type){
    return type == "OUT_TERMINAL" ||
           type == "Miscellaneous-COM-Probe_Point" ||
           type == "Miscellaneous-COM-Lamp-Incandescent" ||
           type == "Miscellaneous-COM-Lamp-Indicator" ||
           type == "Diode-COM-LED";
}

bool is_source_type(const std::string& type){ return type == "POWER" || type == "GND"; }

// 引脚是不是"驱动源"：返回
//   1  = 常量 1（电源正极）
//   0  = 常量 0（地 / 电源负极）
//   -1 = 动态输出端（逻辑门输出 / 输入端子，电平由电路决定）
//   -2 = 不驱动（无源引脚）
int pin_drive_class(const Simulation::SimComponent& component,
                    const Simulation::SimPinRef& pin){
    if(component.type == "POWER") return (pin.id == "+") ? 1 : 0;
    if(component.type == "GND") return 0;
    if(pin.direction == "output") return -1;
    return -2;
}

// 开关类元件（含按钮/SPDT 等）：引脚是 passive，但闭合时会导通两侧网络。
// ERC 不模拟开关状态，所以它的引脚只能算"可能有驱动"，不能当强输出端，
// 否则"开关 -> 门输入"这种最常见接法会被误报成输入悬空。
bool is_switch_component(const Simulation::SimComponent& component){
    if(component.type.rfind("Switch-COM-", 0) == 0) return true;
    return component.category == "Switch";
}

} // namespace

bool ErcResult::ok() const{ return errorCount() == 0; }

int ErcResult::errorCount() const{
    int count = 0;
    for(const ErcDiagnostic& diagnostic : diagnostics)
        if(diagnostic.severity == "error") ++count;
    return count;
}

int ErcResult::warningCount() const{
    int count = 0;
    for(const ErcDiagnostic& diagnostic : diagnostics)
        if(diagnostic.severity == "warning") ++count;
    return count;
}

ErcResult check(const Simulation::SimProject& project){
    ErcResult result;
    const auto add = [&result](const std::string& severity, const std::string& code,
                               const std::string& message,
                               std::vector<int> componentIds = {},
                               std::vector<int> wireIds = {}){
        ErcDiagnostic diagnostic;
        diagnostic.severity = severity;
        diagnostic.code = code;
        diagnostic.message = message;
        diagnostic.componentIds = std::move(componentIds);
        diagnostic.wireIds = std::move(wireIds);
        result.diagnostics.push_back(std::move(diagnostic));
    };

    // 有意不连接的引脚（no_connect）：跳过"未连接"检查
    std::set<std::pair<int, std::string>> noConnect;
    for(const auto& nc : project.noConnects) noConnect.insert(nc);

    // 复用仿真适配层的连通性分析（与"模拟"菜单同一份连接关系）：
    //   引脚 -> 网络、导线 -> 网络
    const Simulation::SimulationModel model = Simulation::build_simulation_model(project);
    const auto& pinNet = model.binding.pinNet;    // (元件ID, 引脚ID) -> 网络
    const auto& wireNet = model.binding.wireNet;  // 导线ID -> 网络

    // 每个网络的终端数（引脚 + 导线都算一个终端）
    std::map<std::string, int> terminals;
    for(const auto& entry : pinNet)  terminals[entry.second] += 1;
    for(const auto& entry : wireNet) terminals[entry.second] += 1;

    // 每个网络的驱动信息与所属导线
    struct NetInfo{
        int strongCount = 0;                 // 强驱动源：门输出 / 输入端子（电平由电路决定）
        int const1Count = 0;                 // 常量 1（电源正极）
        int const0Count = 0;                 // 常量 0（地 / 电源负极）
        int passthroughCount = 0;            // 开关类引脚（可能有驱动，但不算强输出）
        std::vector<int> driverIds;          // 驱动它的元件ID（升序）
        // 该网络是否"有驱动源"：输入悬空检查用。开关算作可能有驱动，
        // 避免"开关 -> 门输入"这种正常接法被误报
        bool driven() const{
            return strongCount + const1Count + const0Count + passthroughCount > 0;
        }
    };
    std::map<std::string, NetInfo> netInfo;
    std::map<std::string, std::vector<int>> netWires;

    for(const Simulation::SimComponent& component : project.components){
        const bool switch_like = is_switch_component(component);
        for(const Simulation::SimPinRef& pin : component.pins){
            const auto it = pinNet.find({component.id, pin.id});
            if(it == pinNet.end()) continue;
            const std::string& net = it->second;
            const int drive = pin_drive_class(component, pin);
            NetInfo& info = netInfo[net];
            if(drive == 1){
                ++info.const1Count;
            }else if(drive == 0){
                ++info.const0Count;
            }else if(drive == -1){
                ++info.strongCount;
            }else if(switch_like){
                ++info.passthroughCount;
            }else{
                continue;   // 普通无源引脚（电阻/灯/探针）：不算驱动，也不记入 driverIds
            }
            if(std::find(info.driverIds.begin(), info.driverIds.end(), component.id)
                   == info.driverIds.end()){
                info.driverIds.push_back(component.id);
            }
        }
    }
    for(const auto& entry : wireNet) netWires[entry.second].push_back(entry.first);
    for(auto& entry : netWires) std::sort(entry.second.begin(), entry.second.end());

    //---- 网络级检查（输出短接 / 电源地短接 / 多驱动源）----
    for(const auto& entry : netInfo){
        const std::string& net = entry.first;
        const NetInfo& info = entry.second;
        const std::vector<int>& wires = netWires[net];
        const int constCount = info.const1Count + info.const0Count;

        if(info.strongCount >= 2){
            add("error", "ERC_NET_OUTPUT_SHORT",
                "网络有多个输出端短接（输出与输出直接相连），会导致电平冲突",
                info.driverIds, wires);
        }else if(info.const1Count > 0 && info.const0Count > 0){
            add("error", "ERC_POWER_GROUND_SHORT",
                "电源与地短接：同一网络上既有电源正极又有地（电源负极）",
                info.driverIds, wires);
        }else if(info.strongCount >= 1 && constCount >= 1){
            add("error", "ERC_NET_MULTIPLE_DRIVERS",
                "输出端与电源/地短接：同一网络被输出端和常量源同时驱动",
                info.driverIds, wires);
        }else if(constCount >= 2){
            add("warning", "ERC_NET_MULTIPLE_GROUNDS",
                "多个电源/地符号接在同一网络（通常无害，按多驱动源处理）",
                info.driverIds, wires);
        }
    }

    //---- 孤立导线 ----
    for(const auto& entry : wireNet){
        const int wireId = entry.first;
        const std::string& net = entry.second;
        if(terminals[net] <= 1){
            add("warning", "ERC_WIRE_ISOLATED",
                "孤立导线：两端都没有连接到任何元件", {}, {wireId});
        }
    }

    //---- 元件级检查 ----
    for(const Simulation::SimComponent& component : project.components){
        const int id = component.id;
        const std::string& name = component.name.empty() ? component.type : component.name;
        const std::string head = name + "(#" + std::to_string(id) + ")";

        if(component.pins.empty()){
            add("error", "ERC_COMPONENT_NO_PINS",
                "元件没有引脚定义：" + head, {id});
            continue;
        }

        int connectedCount = 0;
        bool anyPinFlag = false;   //该元件是否已经因引脚级问题报过错
        bool allNoConnect = true;  //所有引脚都标记了"不连接"

        for(const Simulation::SimPinRef& pin : component.pins){
            const auto it = pinNet.find({id, pin.id});
            if(it == pinNet.end()) continue;
            const std::string& net = it->second;
            const bool connected = terminals[net] > 1;
            if(connected) ++connectedCount;

            if(noConnect.count({id, pin.id}) > 0) continue;
            allNoConnect = false;

            if(!connected){
                //---- 引脚没接任何东西 ----
                if(component.type == "IN_TERMINAL" ||
                   is_observation_type(component.type)){
                    add("warning", "ERC_TERMINAL_UNCONNECTED",
                        "端子/输出元件未接线：" + head + " 的 " + pin.id +
                        " 引脚没有接任何导线", {id});
                    anyPinFlag = true;
                }else if(pin.direction == "input"){
                    add("error", "ERC_INPUT_UNCONNECTED",
                        "输入引脚未连接：" + head + " 的 " + pin.id +
                        " 引脚没有接任何导线", {id});
                    anyPinFlag = true;
                }else if(pin.direction == "output"){
                    add("warning", "ERC_OUTPUT_UNCONNECTED",
                        "输出引脚未连接：" + head + " 的 " + pin.id +
                        " 引脚没有接任何负载", {id});
                    anyPinFlag = true;
                }
            }else{
                //---- 引脚接了线，但所在网络没有被任何驱动源驱动 ----
                const NetInfo& info = netInfo[net];
                if(pin.direction == "input" &&
                   !is_observation_type(component.type) &&
                   !is_switch_component(component) &&
                   !info.driven()){
                    //门/触发器的输入悬空是硬错误：不知道电平，电路行为不确定
                    add("error", "ERC_INPUT_FLOATING",
                        "输入悬空：" + head + " 的 " + pin.id +
                        " 引脚所在网络没有驱动源", {id}, netWires[net]);
                    anyPinFlag = true;
                }else if(is_observation_type(component.type) && !info.driven()){
                    //输出端子/灯/探针接在没人驱动的网络上：能看到电平才怪
                    add("warning", "ERC_OUTPUT_UNDRIVEN",
                        "输出端没有驱动源：" + head + " 的 " + pin.id +
                        " 引脚所在网络没有驱动源，将一直显示未知电平", {id}, netWires[net]);
                    anyPinFlag = true;
                }
            }
        }

        //---- 元件整体没接任何线（且上面没有更具体的报错）----
        if(connectedCount == 0 && !anyPinFlag && !allNoConnect){
            const bool serious = is_gate_type(component.type) ||
                                 is_source_type(component.type) ||
                                 is_observation_type(component.type) ||
                                 component.type == "IN_TERMINAL";
            add(serious ? "error" : "warning", "ERC_COMPONENT_UNCONNECTED",
                "元件完全没有接线：" + head, {id});
        }
    }

    return result;
}

} // namespace Erc
