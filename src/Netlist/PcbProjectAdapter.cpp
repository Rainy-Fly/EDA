#include "PcbProjectAdapter.hpp"

#include "../Canva/CanvasItem.hpp"
#include "../metadata/MetaDataJson.hpp"

#include <algorithm>
#include <cctype>
#include <map>
#include <memory>
#include <string>
#include <unordered_set>
#include <vector>

namespace NetlistData {
namespace {

std::string trim(const std::string& text) {
    std::size_t begin = 0;
    while (begin < text.size() && std::isspace(static_cast<unsigned char>(text[begin]))) ++begin;
    std::size_t end = text.size();
    while (end > begin && std::isspace(static_cast<unsigned char>(text[end - 1]))) --end;
    return text.substr(begin, end - begin);
}

std::vector<std::string> split(const std::string& text, const std::string& separators) {
    std::vector<std::string> result;
    std::size_t start = 0;
    while (start <= text.size()) {
        const std::size_t end = text.find_first_of(separators, start);
        const std::string token = trim(text.substr(start, end == std::string::npos ? std::string::npos : end - start));
        if (!token.empty()) result.push_back(token);
        if (end == std::string::npos) break;
        start = end + 1;
    }
    return result;
}

// pin_numbers 支持两种写法：
//   "A=1;B=2"      按引脚 ID 显式映射
//   "1,2"          按元数据/画布引脚顺序位置映射
struct PinNumberSpec {
    std::map<std::string, std::string> byName;
    std::vector<std::string> positional;

    bool empty() const { return byName.empty() && positional.empty(); }

    std::string number_for(const std::string& pinId, std::size_t index) const {
        if (!byName.empty()) {
            const auto it = byName.find(pinId);
            return it == byName.end() ? std::string() : it->second;
        }
        return index < positional.size() ? positional[index] : std::string();
    }
};

PinNumberSpec parse_pin_numbers(const std::string& text) {
    PinNumberSpec spec;
    const std::string trimmed = trim(text);
    if (trimmed.empty()) return spec;

    for (const std::string& token : split(trimmed, ";,")) {
        const std::size_t equal = token.find('=');
        if (equal == std::string::npos) {
            spec.positional.push_back(token);
        } else {
            const std::string key = trim(token.substr(0, equal));
            const std::string value = trim(token.substr(equal + 1));
            if (!key.empty() && !value.empty()) spec.byName.emplace(key, value);
        }
    }
    if (!spec.byName.empty()) spec.positional.clear();
    return spec;
}

std::string param_of(const DealProjectXML::ComponentData& component,
                     const MetaData* metadata, const std::string& key) {
    const auto it = component.params.find(key);
    if (it != component.params.end()) return it->second;
    return metadata ? metadata->get_param(key) : std::string();
}

} // namespace

PcbProjectSnapshot BuildPcbSnapshotFromProject(const DealProjectXML::ProjectData& project) {
    PcbProjectSnapshot snapshot;
    snapshot.projectName = project.info.name;

    std::unordered_set<std::string> usedPinIds;
    // 显式端点引用需要按“实例 ID + 引脚 ID”找到更新后的绝对坐标。
    std::map<std::pair<int, std::string>, PcbPoint> pinPositions;
    for (const auto& componentData : project.components) {
        PcbSnapshotComponent component;
        component.instanceId = std::to_string(componentData.id);
        component.type = componentData.type;

        std::unique_ptr<MetaData> metadata(load_metadata(componentData.type));
        if (!metadata && !componentData.name.empty()) metadata.reset(load_metadata(componentData.name));

        component.category = !componentData.category.empty()
                                 ? componentData.category
                                 : (metadata ? metadata->get_category() : std::string());
        // 输入/输出端子是仿真测试点；导出时把它们当作 KiCad 测试点(Test Point)
        // 元件，而不是拒绝导出（位号用元数据里的 IN/OUT 前缀自动编号）。
        const bool isTerminal =
            component.type == "IN_TERMINAL" || component.type == "OUT_TERMINAL" ||
            component.category == "Simulation";
        component.simulationOnly = false;
        component.exportable = !component.simulationOnly &&
                               component.category != "Ground" &&
                               component.category != "Source" &&
                               component.category != "Power";   //电源符号只提供网络名，不是实体元件
        // 电源符号的网络名（元数据 power_net）：非空即在网表里合成一条全局电源网络
        if (metadata) component.powerNet = metadata->power_net;

        // 实例覆盖优先；没有覆盖时使用 2.0 元数据中的定义默认值。
        component.reference = !componentData.reference.empty()
                                  ? componentData.reference
                                  : param_of(componentData, metadata.get(), "reference");
        component.referencePrefix = metadata && !metadata->reference_prefix.empty()
                                        ? metadata->reference_prefix
                                        : param_of(componentData, metadata.get(), "reference_prefix");
        component.value = !componentData.value.empty()
                              ? componentData.value
                              : param_of(componentData, metadata.get(), "value");
        if (component.value.empty() && metadata) {
            if (!metadata->value_parameter.empty())
                component.value = param_of(componentData, metadata.get(), metadata->value_parameter);
            if (component.value.empty()) component.value = metadata->value;
        }
        component.footprint = !componentData.footprint.empty()
                                  ? componentData.footprint
                                  : param_of(componentData, metadata.get(), "footprint");
        if (component.footprint.empty() && metadata) component.footprint = metadata->footprint;
        if (component.value.empty() && metadata) component.value = metadata->get_type();

        // 端子没有物理封装，导出时统一按 KiCad 测试点(Test Point)处理：
        // 默认封装 TestPoint 库的标准过孔焊盘、默认值 IN/OUT，
        // 位号沿用元数据的 reference_prefix 自动编号。
        if (isTerminal) {
            if (component.footprint.empty())
                component.footprint = "TestPoint:TestPoint_THTPad_1.0x1.0mm_Drill0.5mm";
            if (component.value.empty() || component.value == component.type)
                component.value = (component.type == "IN_TERMINAL") ? "IN" : "OUT";
        }

        if (!metadata) {
            Diagnostic diagnostic;
            diagnostic.severity = "error";
            diagnostic.code = "PCB_NETLIST_COMPONENT_METADATA_MISSING";
            diagnostic.message = "Component metadata could not be loaded; pins and PCB attributes are unknown.";
            diagnostic.objectIds.push_back(component.instanceId);
            snapshot.diagnostics.push_back(std::move(diagnostic));
            snapshot.components.push_back(std::move(component));
            continue;
        }

        // 只读复用画布的引脚布局规则；不构造 CanvasItem，避免消耗全局元件 id。
        const std::vector<Pin> pins = item_pins_for(metadata.get(), componentData.name);
        // 旧项目可能只有 pin_numbers 参数；2.0 元数据优先使用 pins[].number。
        const PinNumberSpec legacyPinNumbers =
            parse_pin_numbers(param_of(componentData, metadata.get(), "pin_numbers"));

        usedPinIds.clear();
        for (std::size_t index = 0; index < pins.size(); ++index) {
            const Pin& pin = pins[index];
            PcbSnapshotPin snapshotPin;
            snapshotPin.name = pin.name.empty() ? pin.id : pin.name;
            snapshotPin.id = pin.id.empty() ? pin.name : pin.id;
            if (snapshotPin.id.empty() || !usedPinIds.insert(snapshotPin.id).second) {
                snapshotPin.id = pin.id + "#" + std::to_string(index + 1);
                usedPinIds.insert(snapshotPin.id);
            }
            std::string numberOverride;
            for (const DealProjectXML::PinOverrideData& overridePin : componentData.pin_overrides) {
                if (overridePin.id == pin.id) {
                    numberOverride = overridePin.number;
                    break;
                }
            }
            if (!numberOverride.empty())
                snapshotPin.number = numberOverride;
            else if (!pin.number.empty())
                snapshotPin.number = pin.number;
            else
                snapshotPin.number = legacyPinNumbers.number_for(pin.id, index);
            const wxPoint offset = transform_pin_offset(pin.offset, componentData.rotation,
                                                        componentData.mirror);
            snapshotPin.position = PcbPoint{componentData.x + offset.x,
                                            componentData.y + offset.y};
            if (const MetaDataPin* defined = metadata->find_pin(pin.id)) {
                if (!defined->electrical_type.empty())
                    snapshotPin.electricalType = defined->electrical_type;
                else if (!defined->direction.empty())
                    snapshotPin.electricalType = defined->direction;
            }
            pinPositions[{componentData.id, pin.id}] = snapshotPin.position;
            component.pins.push_back(std::move(snapshotPin));
        }

        snapshot.components.push_back(std::move(component));
    }

    // ---- 显式 junction / label 注解 ----
    std::map<std::string, PcbPoint> junctionPositions;
    for (const auto& junctionData : project.junctions) {
        PcbSnapshotJunction junction;
        junction.id = junctionData.id;
        junction.position = PcbPoint{junctionData.x, junctionData.y};
        junctionPositions[junction.id] = junction.position;
        snapshot.junctions.push_back(std::move(junction));
    }
    std::map<std::string, PcbPoint> labelPositions;
    for (const auto& labelData : project.labels) {
        PcbSnapshotLabel label;
        label.id = labelData.id;
        label.text = labelData.text;
        label.scope = labelData.scope;
        label.position = PcbPoint{labelData.x, labelData.y};
        labelPositions[label.id] = label.position;
        snapshot.labels.push_back(std::move(label));
    }

    // 电源符号（GND/VCC/+3V3…）：不导出实体元件，而是在它的引脚坐标合成一条
    // scope="power" 的网络标签。网表里“同 scope 同名”的标签节点是同一个，
    // 所以画布上两处互不相连的 GND 会并成一个全局网络——这就是 KiCad 的电源符号语义。
    // synthetic=true 让网表不再对它们报“标签没有导线引用”。
    for (const auto& c : snapshot.components) {
        if (c.powerNet.empty() || c.pins.empty()) continue;
        PcbSnapshotLabel label;
        label.id = "pwr:" + c.instanceId;      //唯一，且不会与用户标签 id 撞车
        label.text = c.powerNet;
        label.scope = "power";
        label.position = c.pins.front().position;   //电源符号只有一个引脚
        label.synthetic = true;
        snapshot.labels.push_back(std::move(label));
    }

    // 把显式端点写入快照，并用引用对象的当前坐标校正几何端点。
    // 这样元件移动后保存的项目仍按电气引用生成正确网表。
    auto fill_endpoint = [&](const DealProjectXML::WireEndpointData& source,
                             const PcbPoint& fallback,
                             PcbSnapshotEndpoint* target,
                             const std::string& wireId){
        target->kind = source.kind;
        if(source.kind == "pin"){
            target->componentId = std::to_string(source.component_id);
            target->pinId = source.pin_id;
        }else if(source.kind == "junction"){
            target->junctionId = source.junction_id;
        }else if(source.kind == "label"){
            target->labelId = source.label_id;
        }

        PcbPoint resolved = fallback;
        bool snapped = false;
        if(source.kind == "pin"){
            const auto it = pinPositions.find({source.component_id, source.pin_id});
            if(it != pinPositions.end()){ resolved = it->second; snapped = true; }
        }else if(source.kind == "junction"){
            const auto it = junctionPositions.find(source.junction_id);
            if(it != junctionPositions.end()){ resolved = it->second; snapped = true; }
        }else if(source.kind == "label"){
            const auto it = labelPositions.find(source.label_id);
            if(it != labelPositions.end()){ resolved = it->second; snapped = true; }
        }
        target->point = resolved;
        if(snapped && !(resolved == fallback)){
            Diagnostic diagnostic;
            diagnostic.severity = "warning";
            diagnostic.code = "PCB_NETLIST_ENDPOINT_GEOMETRY_SNAPPED";
            diagnostic.message =
                "Wire endpoint geometry did not match its electrical reference; "
                "the referenced pin/junction/label position was used.";
            diagnostic.objectIds.push_back(wireId);
            snapshot.diagnostics.push_back(std::move(diagnostic));
        }
    };

    for (const auto& wireData : project.wires) {
        PcbSnapshotWire wire;
        wire.id = std::to_string(wireData.id);
        wire.bus = wireData.type == "BUS";
        wire.points.reserve(wireData.points.size());
        for (const wxPoint& point : wireData.points) {
            wire.points.push_back(PcbPoint{point.x, point.y});
        }
        if(wire.points.size() >= 2){
            fill_endpoint(wireData.start, wire.points.front(), &wire.start, wire.id);
            fill_endpoint(wireData.end, wire.points.back(), &wire.end, wire.id);
            wire.points.front() = wire.start.point;
            wire.points.back() = wire.end.point;
        }
        snapshot.wires.push_back(std::move(wire));
    }

    return snapshot;
}

} // namespace NetlistData
