#include "../src/Canva/MetaData.hpp"
#include "../src/metadata/MetaDataJson.hpp"

#include <wx/init.h>

#include <algorithm>
#include <iostream>
#include <memory>
#include <set>
#include <string>

namespace{

int failures = 0;

void check(bool condition, const std::string& message){
    if(!condition){
        std::cerr << "FAIL: " << message << "\n";
        ++failures;
    }
}

void test_resistor(){
    std::unique_ptr<MetaData> md(load_metadata("RESISTOR"));
    check(md != nullptr, "RESISTOR exists");
    if(!md) return;
    check(md->pins.size() == 2, "RESISTOR has 2 explicit pins");
    check(md->pins[0].id == "A" && md->pins[0].number == "1", "RESISTOR pin A=1");
    check(md->pins[1].id == "B" && md->pins[1].number == "2", "RESISTOR pin B=2");
    check(md->reference_prefix == "R", "RESISTOR reference prefix");
    check(!md->footprint.empty(), "RESISTOR footprint");
    check(!md->footprint_choices.empty(), "RESISTOR footprint choices");
    check(!md->footprint_choices.empty() &&
          md->footprint_choices.front().name == md->footprint,
          "RESISTOR default footprint is first choice");
    check(std::any_of(md->footprint_choices.begin(), md->footprint_choices.end(),
                      [](const MetaDataFootprint& choice){
                          return choice.name == "Resistor_SMD:R_0805_2012Metric";
                      }),
          "RESISTOR offers 0805 SMD footprint");
    check(md->params.count("footprint") == 0,
          "RESISTOR footprint is not duplicated in params");
    check(md->value_parameter == "resistance", "RESISTOR value parameter");
    check(md->library_id == "builtin" && md->library_version == "1.0", "RESISTOR library");
    check(md->definition_version == "1", "RESISTOR definition version");
    check(md->params.count("resistance") && md->params["resistance"] == "10k",
          "RESISTOR structured parameter default");
    check(md->parameter_defs.count("resistance") &&
          md->parameter_defs.at("resistance").type == "string",
          "RESISTOR parameter definition");
    check(md->pins[0].direction == "passive" && md->pins[0].electrical_type == "passive",
          "RESISTOR pin electrical metadata");
}

void test_gate(){
    std::unique_ptr<MetaData> md(load_metadata("NAND"));
    check(md != nullptr, "NAND exists");
    if(!md) return;
    check(md->pins.size() == 3, "NAND has 2 inputs + 1 output");
    check(md->pins[0].id == "IN1" && md->pins[1].id == "IN2" && md->pins[2].id == "OUT",
          "NAND pin ids");
    check(md->pins[0].number == "1" && md->pins[2].number == "3", "NAND pad numbers");
    check(md->pins[0].direction == "input" && md->pins[2].direction == "output",
          "NAND pin directions");
    const auto* gate = dynamic_cast<const LogicGateMetaData*>(md.get());
    check(gate && gate->get_inputs() == 2 && gate->get_outputs() == 1, "NAND gate typing");
    check(std::any_of(md->footprint_choices.begin(), md->footprint_choices.end(),
                      [](const MetaDataFootprint& choice){
                          return choice.name == "Package_SO:SOIC-14_3.9x8.7mm_P1.27mm";
                      }),
          "NAND offers SOIC-14 footprint");
}

void test_usable_footprints(){
    MetaData md;
    md.footprint = "Default:Small";
    md.footprint_choices = {
        {"Default:Small", 1},   // 默认封装即使 pads 小于引脚数也必须保留
        {"Small:Two", 2},
        {"Big:Fourteen", 14},
        {"Big:Sixteen", 16},
        {"Big:Fourteen", 14},   // 重复项应去重
    };

    const std::vector<std::string> names = md.usable_footprints(14);
    check(!names.empty() && names.front() == "Default:Small",
          "usable_footprints keeps definition default first");
    check(std::find(names.begin(), names.end(), "Small:Two") == names.end(),
          "usable_footprints filters too-small pads");
    check(std::find(names.begin(), names.end(), "Big:Sixteen") != names.end(),
          "usable_footprints keeps large enough pads");
    check(std::count(names.begin(), names.end(), "Big:Fourteen") == 1,
          "usable_footprints deduplicates names");

    // 引脚数未知（0）时不过滤
    const std::vector<std::string> all = md.usable_footprints(0);
    check(std::find(all.begin(), all.end(), "Small:Two") != all.end(),
          "usable_footprints keeps all choices when pin count is unknown");
}

void test_connector_and_ic(){
    std::unique_ptr<MetaData> header(load_metadata("HEADER"));
    check(header != nullptr, "HEADER exists");
    if(header){
        check(header->pins.size() == 8, "HEADER has 8 explicit pins");
        std::set<std::string> ids, numbers;
        for(const MetaDataPin& p : header->pins){
            ids.insert(p.id);
            numbers.insert(p.number);
        }
        check(ids.size() == header->pins.size(), "HEADER pin ids unique");
        check(numbers.size() == header->pins.size(), "HEADER pad numbers unique");
    }

    std::unique_ptr<MetaData> opamp(load_metadata("IC-COM-Comparator"));
    check(opamp != nullptr, "comparator exists");
    if(opamp){
        check(opamp->pins.size() == 5, "comparator has 5 explicit pins");
        check(opamp->find_pin("V+") && opamp->find_pin("V-"), "comparator power pins");
    }
}

// 符号外观（元数据 2.1）：尺寸、引脚文字开关、电源网络名
void test_symbol_appearance(){
    // 旧元件不写这几个键时保持内建默认：80×80、不显示引脚文字
    std::unique_ptr<MetaData> resistor(load_metadata("RESISTOR"));
    check(resistor != nullptr, "RESISTOR exists (appearance)");
    if(resistor){
        check(resistor->symbol_width == 0 && resistor->symbol_height == 0,
              "RESISTOR leaves symbol size unset (renderer defaults to 80x80)");
        check(!resistor->show_pin_text, "RESISTOR hides pin text (2 pins)");
        check(resistor->power_net.empty(), "RESISTOR is not a power symbol");
    }

    // MCU：大符号 + 必须显示引脚文字
    std::unique_ptr<MetaData> mcu(load_metadata("STM32F103C8T6"));
    check(mcu != nullptr, "STM32F103C8T6 exists");
    if(mcu){
        check(mcu->pins.size() == 48, "STM32F103C8T6 has 48 pins");
        check(mcu->symbol_width == 200 && mcu->symbol_height == 250,
              "STM32F103C8T6 symbol size");
        check(mcu->show_pin_text, "STM32F103C8T6 shows pin text");
        check(mcu->reference_prefix == "U", "STM32F103C8T6 reference prefix");
        check(mcu->get_category() == "IC", "STM32F103C8T6 category is IC");
        check(mcu->footprint == "Package_QFP:LQFP-48_7x7mm_P0.5mm",
              "STM32F103C8T6 footprint");
        std::set<std::string> numbers;
        for(const MetaDataPin& pin : mcu->pins){
            check(!pin.number.empty(), "STM32 pin number not empty: " + pin.id);
            numbers.insert(pin.number);
            // 引脚必须在网格上（10 的倍数），导线才吸得上
            check(pin.x % 10 == 0 && pin.y % 10 == 0,
                  "STM32 pin on grid: " + pin.id);
        }
        check(numbers.size() == 48, "STM32 pad numbers are 1..48 unique");
        check(!numbers.empty() && *numbers.begin() == "1", "STM32 has pad 1");
    }

    // 电源符号：只提供全局网络名，不导出实体元件
    std::unique_ptr<MetaData> gnd(load_metadata("PWR-GND"));
    check(gnd != nullptr, "PWR-GND exists");
    if(gnd){
        check(gnd->power_net == "GND", "PWR-GND declares power_net GND");
        check(gnd->get_category() == "Power", "PWR-GND category is Power");
        check(gnd->pins.size() == 1, "PWR-GND has a single pin");
        check(gnd->symbol_width == 40 && gnd->symbol_height == 40,
              "PWR-GND symbol size");
        check(!gnd->show_pin_text, "PWR-GND hides pin text");
    }
    std::unique_ptr<MetaData> vcc(load_metadata("PWR-VCC"));
    check(vcc != nullptr && vcc->power_net == "VCC", "PWR-VCC declares power_net VCC");
}

void test_all_definitions(){    std::vector<MetaData*> all = load_all_metadata();
    check(!all.empty(), "metadata registry is not empty");
    int withPins = 0;
    for(MetaData* raw : all){
        std::unique_ptr<MetaData> md(raw);
        if(md->get_category() == "Wire") continue;
        check(!md->pins.empty(), "non-wire definition has explicit pins: " + md->get_type());
        if(md->pins.empty()) continue;
        ++withPins;
        std::set<std::string> ids;
        for(const MetaDataPin& pin : md->pins){
            check(!pin.id.empty(), "pin id not empty: " + md->get_type());
            check(ids.insert(pin.id).second,
                  "pin id unique: " + md->get_type() + "/" + pin.id);
            check(!pin.number.empty(), "pin number not empty: " + md->get_type() + "/" + pin.id);
        }
        check(!md->library_id.empty() && !md->library_version.empty() &&
              !md->definition_version.empty(),
              "library and definition versions present: " + md->get_type());
        const std::string category = md->get_category();
        // 排除仿真用端子、层级化模块实例和电源符号，它们不参与 PCB 封装
        if(category != "Ground" && category != "Source" &&
           category != "Simulation" && category != "Hierarchy" &&
           category != "Power"){
            check(!md->footprint.empty(),
                  "physical definition has a default footprint: " + md->get_type());
            check(!md->footprint_choices.empty() &&
                  md->footprint_choices.front().name == md->footprint,
                  "physical definition has default footprint as first choice: " + md->get_type());
        }
    }
    check(withPins >= 100, "most definitions carry explicit pins");
}

} // namespace

int main(){
    // 元数据加载会通过 wxStandardPaths 查找库目录；控制台自检需要先初始化 wx，
    // 否则 wxStandardPaths::Get() 会断言 "create wxApp before calling this"。
    wxInitializer initializer;
    test_resistor();
    test_gate();
    test_usable_footprints();
    test_connector_and_ic();
    test_symbol_appearance();
    test_all_definitions();
    if(failures == 0){
        std::cout << "metadata_selftest: all checks passed\n";
        return 0;
    }
    std::cerr << "metadata_selftest: " << failures << " check(s) failed\n";
    return 1;
}
