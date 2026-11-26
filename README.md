# TinyEDA

一个用 wxWidgets 实现的简易电子设计自动化（EDA）教学项目：在画布上放置逻辑门与电子元件、绘制导线，查看并编辑元件属性。

## 快速开始

### 环境要求

- Windows + MSVC 工具链（下面示例命令假设用 **Visual Studio 17 2022 生成器**；
  用 VS Code + CMake Tools 扩展、或 Ninja/MinGW 生成器都可以，见下面「构建」一节）
- CMake ≥ 3.24
- 第三方依赖由 CMake 的 `FetchContent` 自动拉取（wxWidgets 3.2.11、jsoncpp 1.9.6、
  md4c 0.5.3；Windows 下还有 curl，见「MinGW-w64 上必须注意的几点」），
  首次配置需要能访问 GitHub

### 构建

**方式一：命令行**（多配置生成器，如 Visual Studio 17 2022）

```powershell
cmake -S . -B build
cmake --build build --config Debug --target TinyEDA
```

**方式二：VS Code + CMake Tools 扩展**

打开仓库 → 在状态栏选 **kit**（编译器，如 `Visual Studio Community 2022 - amd64`）和
**variant**（`Debug`）→ 按 **F7** 编译、**Shift+F5** 运行/调试。这种方式**不需要手敲
`--config`**，扩展会按你选的 variant 自动带上。

产物：`build\Debug\TinyEDA.exe`（用 Ninja/MinGW 等单配置生成器时是 `build\TinyEDA.exe`）

> **`--config` 要不要写，取决于 CMake 生成器，跟用哪个编辑器无关**：
> - 多配置生成器（`Visual Studio 17 2022`、`Ninja Multi-Config`）→ 必须 `--config Debug`
> - 单配置生成器（`Ninja`、`MinGW Makefiles`、`NMake Makefiles`）→ 不用，配置时改用
>   `cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug`

### 拉取队友的更新之后

```powershell
git pull
cmake -S . -B build        # 重新配置
cmake --build build --config Debug --target TinyEDA
```

（VS Code + CMake Tools 的话：`git pull` 之后直接 F7 即可，扩展会自己重新配置。）

两条 `cmake` 命令各自的作用：

| 命令 | 作用 |
|---|---|
| `cmake -S . -B build` | **配置**：生成/刷新构建系统（VS 生成器下是 sln/vcxproj，Ninja 下是 build.ninja）。它会把 `src` 下当时存在的 `.cpp` 收集成源文件清单 |
| `cmake --build build --config Debug --target TinyEDA` | **编译**：`--config Debug` 只在多配置生成器下需要；`--target TinyEDA` 只编主程序，避开 jsoncpp 自带测试工程那个必然失败的步骤（否则整条命令返回 exit code 1，看着像编译失败；单配置生成器同样可以加这个 `--target`） |

**为什么拉取后要重新配置**：CMakeLists 用
`file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS "src/*.cpp")` 收集源文件 —— `GLOB` 是在
**配置阶段**扫描目录，而 `CONFIGURE_DEPENDS` 让构建前自动重扫，所以正常情况下**新增文件不需要手动配置**
（已实测：往 `src/` 放一个新 `.cpp`，直接构建就会被收进工程）。

不过这个机制在个别情况下不完全可靠，记住两条经验：

- 构建报 **“无法打开源文件 xxx.cpp”**（通常是**删除**源文件之后）→ 再构建一次即可，或手动 `cmake -S . -B build`
- 链接报 **找不到符号**、或新加的文件看起来没被编译 → 手动 `cmake -S . -B build` 之后再构建

如果 `git pull` 报 `CMakeLists.txt` 冲突（你本地也改过同一个文件），先看 `git diff` 弄清两边各改了什么再合并，
**不要直接丢弃本地改动**；推送后的版本已经包含 `WIN32`、`/utf-8`、`wx::xml` 这些必需项，
如果你本地只是为了这些才改的 CMakeLists，冲突时取远端版本即可。

### 运行

**推荐：双击仓库根目录的 `run_TinyEDA.bat`。** 它做三件事：

1. 把工作目录切到仓库根（必须，原因见下）
2. exe 旁边缺 wxWidgets / jsoncpp / md4c 的 DLL 时**自动从 `build\_deps` 里补一份**
   （重新 clone、或清理过构建目录之后很常见）；MSVC 的 `lib\vc_x64_dll` 与
   MinGW-w64 的 `lib\gcc_x64_dll` 两种目录都会识别
3. 启动 exe：多配置生成器找 `build\Debug\TinyEDA.exe`（其次 `Release`），
   单配置生成器（MinGW/Ninja）找 `build\TinyEDA.exe`；如果**还没构建过**，
   会打印构建命令并停住，不会一闪而过

> 该脚本是 **GBK 编码 + CRLF 换行**（中文 Windows 的 cmd 要求），改动它时请保持，
> 否则 cmd 会把每行第一个字符吃掉、报一堆莫名其妙的语法错误。

不用脚本也可以：命令行 `cd <仓库根>` 后再 `.\build\Debug\TinyEDA.exe`，
或建快捷方式并把「起始位置」设为仓库根 —— 但这两条路 DLL 要自己保证在位（见下）。

**VS Code + CMake Tools 的 Shift+F5（运行/调试）**：默认的工作目录通常是 exe 所在目录
（`build\Debug`），和直接双击 exe 是同一个坑。要么配置成仓库根，要么就用 `run_TinyEDA.bat`。
配置方式（`.vscode/` 已在 `.gitignore` 里，属各人本地设置）：

```jsonc
// .vscode/settings.json
{ "cmake.debugConfig": { "cwd": "${workspaceFolder}" } }
```

或者在 `launch.json` 里给对应的配置加 `"cwd": "${workspaceFolder}"`。

**不建议直接双击 `build\Debug\TinyEDA.exe`**，两个原因：

1. **工作目录必须是仓库根**：程序按「当前目录」或「exe 目录的上一级」查找
   `src/metadata/*.json` 与元件 SVG（`src/Canva/assets/Symbols/`、`src/assets/electronic-symbols/SVG/`）。
   直接双击时工作目录是 `build\Debug`，两处都找不到 —— 界面能开，但**没有元件图标、属性栏也没有元数据**
   （程序对这些缺失是静默容错的，不会报错，不容易发现）。
2. **DLL 要在 exe 旁边**：wxWidgets、jsoncpp 与 md4c 都是动态库，缺了会直接启动失败
   （缺 md4c 时是 Agent 聊天面板的 Markdown 渲染先出问题）。`run_TinyEDA.bat` 会自动补；
   手动补的话按生成器二选一：

```powershell
# MSVC 等多配置生成器（产物在 build\Debug）
Copy-Item build\_deps\wxwidgets-build\lib\vc_x64_dll\*.dll build\Debug\ -Force
Copy-Item build\_deps\jsoncpp-build\src\lib_json\Debug\jsoncpp.dll build\Debug\ -Force
Copy-Item build\_deps\md4c-build\src\Debug\*md4c*.dll build\Debug\ -Force

# MinGW/Ninja 等单配置生成器（产物在 build）
Copy-Item build\_deps\wxwidgets-build\lib\gcc_x64_dll\*.dll build\ -Force
Copy-Item build\_deps\jsoncpp-build\src\lib_json\libjsoncpp.dll build\ -Force
Copy-Item build\_deps\md4c-build\src\libmd4c*.dll build\ -Force
```

> MinGW 编出来的 exe 还依赖 `C:\mingw64\bin` 里的 `libstdc++-6.dll`、`libgcc_s_seh-1.dll`，
> 所以双击脚本前要确认 `C:\mingw64\bin` 在 PATH 里（安装编译器时通常已经加好了）。
> 注意 MSVC 与 MinGW 的 DLL 不能混用，切换生成器后建议换个干净的构建目录。

### MSVC 上必须注意的几点（已写进 CMakeLists）

| 项 | 不这么做会怎样 |
|---|---|
| `add_executable(... WIN32 ...)` | wxWidgets 在 Windows 下的入口是 `WinMain`；不加会 `LNK2019 无法解析的外部符号 main`，运行时还会多弹一个控制台窗口 |
| `if(MSVC) add_compile_options(/utf-8)` | 源码是 UTF-8 无 BOM 且含大量中文字面量，MSVC 默认按本地代码页（GBK）解析 → 乱码/警告 |
| 链接 `wx::xml` | `wxXmlDocument` 在独立的 xml 组件里，不链会有一堆 `LNK2019` |
| 枚举名用 `ERASE` 而不是 `DELETE` | Windows 的 `winnt.h` 把 `DELETE` 定义成访问权限宏（`0x00010000L`），MSVC 下会报语法错误 |
| `DealProjectXML.cpp` 里的 `localtime_r` 兼容宏 | MSVC 没有 POSIX 的 `localtime_r`（只有参数顺序相反的 `localtime_s`）；MinGW-w64 在严格模式下也不声明它，见下一节 |

另外：不带 `--target` 直接跑 `cmake --build build`，会因为 jsoncpp 自带的测试工程
`jsoncpp_test.exe` 找不到 `jsoncpp.dll` 而返回 exit code 1 —— 这与本项目无关。
只编主程序请加 `--target TinyEDA`；想彻底消掉噪音可以在 CMakeLists 里加
`set(JSONCPP_WITH_TESTS OFF CACHE BOOL "" FORCE)`。

### MinGW-w64 上必须注意的几点（已写进 CMakeLists / 源码）

| 项 | 不这么做会怎样 |
|---|---|
| Windows 下用 `FetchContent` 把 curl 源码拉下来编成**静态**库，TLS 用系统自带的 Schannel | MinGW-w64 只装了编译器：既没有 `/usr/include/curl/curl.h`，也没有 `libcurl.a`，链接列表里直接写 `curl` 会 `fatal error: curl/curl.h: No such file or directory`（Linux 上系统装了 libcurl，所以只有 Windows 会踩这个坑） |
| `DealProjectXML.cpp` 的 `localtime_r` 兼容宏要覆盖 `__MINGW32__` | 编译用的是严格模式（`-std=c++20`，见 `CMAKE_CXX_EXTENSIONS OFF`），MinGW-w64 的 `<time.h>` 只在定义了 `_POSIX_C_SOURCE` 时才声明 `localtime_r`，会报 `'localtime_r' was not declared in this scope` |

curl 用 Schannel（直接读系统证书库），所以**不需要** OpenSSL、zlib，也不用装 MSYS2/vcpkg；
代价是首次配置要多拉一次 curl 源码、多编一分钟左右。Linux 上仍然链系统装的 libcurl
（CMakeLists 里按平台分流），队友的构建方式没有变化。

## 功能

### 文件菜单

| 菜单项 | 快捷键 | 行为 |
|---|---|---|
| 新建 | Ctrl+N | 若有未保存修改先询问；然后清空画布、视角复位、清空当前路径 |
| 打开... | Ctrl+O | 先选起始位置（见下），再选文件；**解析失败时画布保持原样** |
| 保存 | Ctrl+S | 没有路径时自动转为「另存为」 |
| 另存为... | Ctrl+Shift+S | 默认文件名 `project.xml`；没写扩展名会自动补 `.xml` |
| 设置默认目录... | — | 选择默认目录并写入用户配置文件 |
| 退出 | Ctrl+Q | 走窗口关闭流程（含未保存确认），退出前把配置落盘 |

其它约定：

- 标题栏显示 `TinyEDA - <文件名>`；有未保存修改时前面加 `*`；新项目还没保存过时显示 `未命名`
- 关闭窗口（右上角 ×）同样会问是否保存
- 「有未保存修改」的判定：放置/删除/移动元件、画完导线、在属性栏改属性都会标记；
  单纯点击选中不算修改（除非「选择」工具确实把元件挪动了）

### 打开项目的三种起始位置

点「打开」后先弹一个对话框选择从哪里开始找：

1. **从最近位置打开** —— 上次打开/保存的项目所在目录（首次运行时不可选）
2. **从根目录打开** —— 项目根目录（当前目录含 `src/`，否则从 exe 位置向上找含 `src/` 的目录）
3. **从默认目录打开** —— 在「设置默认目录...」里设定的目录（未设置时不可选）

目录不存在或还没有记录的选项会自动置灰，默认选中第一个可用项；取消则不打开。

### 用户配置文件

- 位置：`%APPDATA%\TinyEDA\settings.xml`（如 `C:\Users\<你>\AppData\Roaming\TinyEDA\settings.xml`）
- 该位置不可写时（受限环境、便携部署）自动回退到**可执行文件旁边**的 `tinyeda-settings.xml`
- 主程序启动时加载；打开/保存项目、设置默认目录后立即写回；退出前再落盘一次
- 读写失败不会弹错误框（只是设置没保存），也不会影响项目文件的操作

```xml
<?xml version="1.0" encoding="UTF-8"?>
<tinyeda-settings version="1">
  <recent file="C:\work\a.xml" dir="C:\work"/>
  <default-dir path="D:\EDA\projects"/>
</tinyeda-settings>
```

| 元素 | 含义 |
|---|---|
| `recent@file` | 上次打开/保存的项目文件（完整路径） |
| `recent@dir` | 上次打开/保存所在目录（「从最近位置打开」用） |
| `default-dir@path` | 用户设置的默认目录 |

读取容错：文件不存在/损坏/字段缺失一律按默认值处理；记录里的目录已被删除时视为未设置。

### 仿真（模拟菜单）

类似 Logisim 的交互式数字逻辑仿真，直接作用在画布上的**真实元件**上，不需要额外画仿真图：

| 元件 | 仿真角色 |
|---|---|
| 逻辑门 `AND` / `OR` / `NOT` / `NAND` / `NOR` / `XOR` | 按真值表求值，支持多级组合逻辑 |
| **输入端子 `IN_TERMINAL`**（工具栏「输入端」，小方框） | **单击切换 0/1**，单端驱动所接网络；状态存在实例参数 `State` 里 |
| **输出端子 `OUT_TERMINAL`**（工具栏「输出端」，小方框） | 方框内直接显示所接网络电平 0/1/X |
| 开关 `Switch-COM-*`（单刀单掷 / 按钮 / 双掷…） | **单击切换 0/1**；状态存在实例参数 `State` 里，随项目一起保存 |
| 电源 `POWER` / 地 `GND` | 常量源：`+`=1、`-`=0；`GND`=0 |
| 白炽灯 / 指示灯 / LED | 输出灯：值为 1 时在符号外画一圈黄色光晕 |
| 探针 `Miscellaneous-COM-Probe_Point` | 输出探针：显示所接网络的电平 |
| 其它（电阻 / 电容 / 晶体管 / 芯片 / 继电器…） | 不参与仿真：画布左上角画灰色 ✕，状态栏计入错误数 |

显示与操作：

- 导线按电平着色：**1 = 亮绿粗线（带淡绿外发光）**、**0 = 中灰粗线**、X/未知 = 蓝、未参与仿真 = 深灰细线。
  0 特意不用深绿：深绿和亮绿肉眼难分，容易被误读成"已经变 1 了"。
- 引脚小圆点按所在网络着色；端子方框内显示数值；其它元件右上角小徽标显示该元件的值（门=输出、开关=状态、灯/探针=观察值）
- 这些状态标记在**第二遍覆盖层**里统一绘制，不会被相邻元件的位图盖掉
- **单击输入端子/开关**切换 0/1（按住拖动仍是移动元件）；输入一变，下游导线/门/灯立刻跟着变
- 模拟 → **运行 / 暂停**：暂停后保持当前显示、改输入只改状态不重算；模拟 → **单步时钟**：强制重算一次
- 模拟 → **仿真诊断...**：列出运行状态、每个元件的引脚→网络→电平（悬空网络标"无驱动"）、全部诊断码 ——
  出现"接上了但没反应""显示 0/X"时先看这里，能直接看出是悬空、多驱动还是不支持元件
- 连接关系与「保存项目 / 导出 KiCad 网表」共用同一套采集逻辑：导线端点按 XML 2.0 的 pin / junction / label / free 语义处理，
  同名 label（同 `scope`）视为同一网络；旧 1.0 项目按坐标重合兜底
- 状态栏第 4 段：`仿真：运行　网络 １２　错误 ０`（全角数字，避免状态栏字体链接把中文渲染坏）

> **输入/输出端子只用于仿真测试**：它们是测试点，不是物理元件。属性表会显示这一提示；
> 导出 KiCad/PCB 封装网表时，只要画布上还有 `IN_TERMINAL` / `OUT_TERMINAL`，程序会弹出警告并**中止导出**，
> 需要先删除端子再导出。Verilog 导出仍把端子作为模块输入/输出端口（否则模块没有接口）。

约束：本阶段只做**组合逻辑**。时钟/触发器/寄存器/时序、传播延迟与波形、总线位宽、子电路、模拟量都留到后续。

### ERC 校验（工具菜单）

工具 → **ERC 校验...**（F9）对当前电路图做一次简单的电气规则检查（Electrical Rule Check），
检查的是"连线本身有没有问题"，不关心逻辑功能对不对：

| 级别 | 诊断码 | 含义 |
|---|---|---|
| 错误 | `ERC_INPUT_UNCONNECTED` | 输入引脚没接任何导线（门/触发器不知道电平） |
| 错误 | `ERC_INPUT_FLOATING` | 输入接了导线，但整个网络没有任何驱动源 |
| 错误 | `ERC_NET_OUTPUT_SHORT` | 同一网络上有多个输出端（输出与输出短接，电平冲突） |
| 错误 | `ERC_NET_MULTIPLE_DRIVERS` | 输出端与电源/地接在同一网络 |
| 错误 | `ERC_POWER_GROUND_SHORT` | 电源正极与地（电源负极）短接 |
| 错误 | `ERC_COMPONENT_NO_PINS` | 元件没有引脚定义，无法判断连接 |
| 错误 | `ERC_COMPONENT_UNCONNECTED` | 门/电源/端子这类关键元件完全没有接线 |
| 警告 | `ERC_OUTPUT_UNCONNECTED` | 输出引脚没接任何负载 |
| 警告 | `ERC_OUTPUT_UNDRIVEN` | 输出端子/灯/探针接在没人驱动的网络上，会一直显示未知电平 |
| 警告 | `ERC_TERMINAL_UNCONNECTED` | 端子/输出元件没接线 |
| 警告 | `ERC_WIRE_ISOLATED` | 孤立导线：两端都没接到任何元件 |
| 警告 | `ERC_NET_MULTIPLE_GROUNDS` | 多个电源/地符号接在同一网络（通常无害） |
| 警告 | `ERC_COMPONENT_UNCONNECTED` | 电阻/电容等被动元件完全没有接线 |

行为：

- **报错的元件在画布上标红**：红色圆角外框 + 右上角红底感叹号；**报错的导线画成红色粗线**（带浅红外发光）。
  警告只在面板里列出，不标红——避免一张图到处是红色。
- 同时**在画布右侧弹出「ERC 校验结果」面板**：顶部一行总结（绿=通过 / 橙=仅警告 / 红=有错误），
  下面是逐条诊断（错误红字、警告橙字），底部「重新检查」按钮等价于再点一次菜单。
  面板和 Verilog 面板一样可以拖宽，标题栏 `×` 关闭后画布区恢复占满。
- 电路一改动（放置/删除/移动/连线/撤销），画布上的红色标注会自动清掉，
  面板的总结行改标"（电路已修改，请重新检查）"，避免看到过期的红框。
- 连接关系取自与「保存项目 / 导出网表 / 仿真」完全相同的采集入口，所以 ERC 看到的网络和它们一致。
- 因不模拟开关状态：开关引脚只算"可能有驱动"，不会因为开关另一侧悬空而误报输入悬空；
  标了 `no_connect` 的引脚有意跳过"未连接"检查。
- 状态栏第 1 段也会给出本次结果摘要：

```
ERC 校验发现 ３ 个错误、１ 条警告
```

> 实现：`src/ERC/ErcChecker.*`（纯逻辑，不依赖 GUI，可单独自检）+ `src/ERC/ErcPanel.*`（结果面板）；
> 画布侧只有 `Canvas::set_erc_errors/clear_erc_errors` 与覆盖层绘制 `draw_erc_overlay`。

### 功能面板

顶部菜单的「功能面板」统一放置“需要呼出/收起”的侧面板，目前有两项：

| 菜单项 | 快捷键 | 行为 |
|---|---|---|
| AI 助手面板 | F12 | 展开/收起最右侧的 AI 助手；对话与设置用分段页签切换 |
| Verilog 代码面板 | F11 | 展开/收起画布右侧的 Verilog 代码面板 |

- 两个面板标题栏右上角都有 `×`，关闭后菜单勾选同步取消。
- 菜单展开前会按面板实际可见性重新同步勾选，避免快捷键/关闭按钮与菜单状态不一致。
- 菜单位置固定在「文件 / 编辑 / 模拟 / 工具 / 功能面板」，不再单独占用「视图」「Verilog」两个一级菜单。

### 界面主题与动效

- 颜色、圆角、间距、动效时长集中在 `src/Theme/Theme.hpp`；仿真电平颜色仍由画布单独管理。
- 按钮使用 `ThemedButton`：GDI+ 画抗锯齿圆角/阴影/焦点环，GDI 画文字，避免中文发虚；悬停、按压、选中有 80–160ms 的过渡。
- 左侧栏（元件调色板、资源树）、属性栏、AI 面板、Verilog 面板统一用 `CardPanel`：页面底色 + 圆角卡片 + 1px 描边 + 轻阴影。
- 调色板按钮保持 36×36，门/端子/工具图标按 24px 渲染；按钮本身不再放大，避免挤出左侧栏。
- 调色板保持 **2 行 5 列**（按钮 36×36、间隔 3px），两行图标列位严格对齐；第二行是
  `同或门 非门 │ 导线 │ 输入端子 输出端子`，两条 1px 浅色竖线（`UiTheme::Border`，与卡片描边同色系）
  **插在网格间隔正中**、不额外占列，把 门 | 导线 | 输入/输出端子 三种类型划开——
  它们在画布上行为不同（逻辑元件 / 连线 / 仿真激励与观测），比只靠图标区分直观。
  竖线高度与按钮等高（36px），实现见 `ToolBar::make_vertical_rule()`。
- 四个分栏用 `ThemedSplitter`：去掉原生 3D 边框，拖动时实时缩放，悬停显示圆角抓手；分隔器开启窗口级双缓冲（MSW `WS_EX_COMPOSITED`），Canvas 关闭系统擦背景并全部使用 `Refresh(false)`，避免拖动分栏时画布白闪/黑闪。
- 属性栏内容放在可滚动容器里；参数多时出现纵向滚动条，不会被卡片底边截断。
- 从调色板/资源树点选元件时，属性栏立即显示该元件的“待放置”预览（名称/类型/描述），编辑结果会随放置复制到正式实例。
- 门的逻辑引脚与 SVG 引脚线对齐：80px 显示下输入/输出引脚位于 `x=±40`、`y=±10/0`，引脚圆点在符号之上绘制。
- 系统关闭“在 Windows 中显示动画”时，按钮直接跳到终态，不启动定时器。

### 元件封装（footprint）选择

属性栏里每个物理元件都有一行「封装」，用于指定它在 PCB 网表中的 KiCad 封装：

- **默认值**来自元件定义（`src/metadata/*.json` 的 `footprint` 字段），例如标准电阻默认 `Resistor_THT:R_Axial_DIN0207_L6.3mm_D2.5mm_P7.62mm_Horizontal`。
- **下拉候选**来自 `src/metadata/footprint_catalog.json`，按元件的 `type` 优先、`category` 兜底匹配。候选里带 `pads`（焊盘总数），属性栏会按元件引脚数过滤掉太小、装不下的封装；默认封装始终保留。
- **搜索**：在框里输入封装名的一部分（不区分大小写，如 `0805`、`soic`、`dip-14`）即可过滤下拉候选，输入时下拉框会自动展开匹配项；没有匹配时保留完整列表。若输入只匹配一个候选，回车或移开焦点会直接采用它；匹配多个候选时不会把搜索词当成封装，需从下拉里点选。
- 也可以直接在框里输入任意 KiCad 封装名（`库:封装`），不限于候选表。
- 选择只作用于**当前实例**：同类型其他元件仍使用各自的封装；改完会标记“未保存”。
- 清空输入框（或重新选回定义默认值）表示“跟随定义默认”，保存时不会把默认值固化进项目文件。
- 保存到项目 XML 的 `<component footprint="...">`；为空表示使用定义默认。导出 KiCad/OrCAD 网表时，实例封装优先于定义默认。
- 仿真输入/输出端子不显示可编辑封装：导出时由程序自动使用 `TestPoint`；电源/地符号不参与 PCB 导出，也不显示封装选择。

`footprint_catalog.json` 的结构：

```json
{
  "schema_version": "1.0",
  "types": {
    "RESISTOR": [
      { "name": "Resistor_SMD:R_0603_1608Metric", "pads": 2 }
    ]
  },
  "categories": {
    "Resistor": [
      { "name": "Resistor_THT:R_Axial_DIN0207_L6.3mm_D2.5mm_P7.62mm_Horizontal", "pads": 2 }
    ]
  }
}
```

- `types` 优先于 `categories`；数组元素也可以直接写成字符串（等价于 `pads: 0`）。
- `pads: 0` 表示焊盘数未知，不做过滤。
- 文件缺失或 JSON 损坏时静默退化为“只有定义默认封装”，不影响元件放置与导出。

## 代码结构

| 目录/文件 | 职责 |
|---|---|
| `src/DealProjectXML/` | **项目文件（.xml）读写**。上层统一调用这里的 `SaveProject` / `LoadProject` / `CollectFromCanvas` / `ApplyToCanvas` / `ReadXml` / `WriteXml`，格式见下节 |
| `src/Settings/` | 用户配置文件（settings.xml）的读写、项目根目录识别 |
| `src/Theme/` | 共享浅色主题：`Theme.hpp` 的颜色/圆角/间距/动效 token 与绘制工具，`ThemedButton`（抗锯齿圆角 + 阴影 + 动效），`ThemedSplitter`（自绘分隔条抓手），`CardPanel`（统一圆角卡片容器与关闭按钮） |
| `src/MenuBar/` | `MenuBar` 负责菜单结构（含「功能面板」勾选同步）；`FileActions` 实现新建/打开/保存/另存为/设置默认目录/退出与未保存确认；`OpenLocationDialog` 是「从哪开始找」的三选一对话框 |
| `src/Canva/` | 画布：逻辑坐标系与缩放/平移，元件与导线的放置、选中、拖动、删除、克隆、网格与导线绘制；`CanvasItem`/`Symbol`/`Linking` 数据模型；`ItemSVG` 按类型串加载 SVG 与元数据（共享缓存）；`ToolBar` 是左侧栏里的**元件调色板**（与非门…导线 + 选择/删除/克隆），继承 `CardPanel`，画布只借它清按钮高亮；`assets/Tools/*.svg` 是调色板里导线/选择/删除/克隆的小图标（渲染为 24px） |
| `src/metadata/` | 元件元数据 JSON（每个元件一条定义，`type` 是主键）+ JSON 读取器；`footprint_catalog.json` 是按 `type`/`category` 组织的封装候选表（属性栏「封装」下拉框的数据源） |
| `src/Simulation/` | **仿真核心**（与 GUI/wx 无关，可独立自检）：三值逻辑 `LogicValue`、电路/结果类型、结构校验 `SimulationValidator`、迭代求值 `Simulator`、项目适配 `SimulationAdapter`（连通性并查集 + 元件→角色映射）、会话 `SimulationSession`；自检在 `tests/simulation_selftest.cpp`（61 项）与 `tests/simulation_adapter_selftest.cpp`（47 项） |
| `src/Canva/SimulationBridge.*` | 项目数据 → 仿真输入的桥接：解析元件引脚并按实例旋转/镜像变换成绝对坐标，搬运导线端点/junction/label/no-connect |
| `src/ERC/` | **ERC 电气规则检查**：`ErcChecker.*` 是纯逻辑（输入仿真视图 `SimProject`，输出带元件/导线 ID 的诊断列表，不依赖 GUI，可单独自检）；`ErcPanel.*` 是画布右侧的结果面板（`CardPanel`：总结行 + 逐条诊断 + 「重新检查」按钮） |
| `src/Explorer/` | 左侧栏下半部分的资源树（`CardPanel`）：按类别列出所有元件（天线/音频/…/**门**/…/晶体管 共 16 类，类别名沿用英文类别名的字母序；「门」= `LogicGate`，收纳 `gates.json` 里 7 个逻辑门），点击后进入放置模式 |
| `src/AttributeBar/` | 画布下方的属性栏（`CardPanel` + `wxScrolledWindow`）：显示并编辑当前元件的元数据；端子会显示“仅用于仿真”提示；调色板/资源树点选时显示待放置预览 |
| `src/App.cpp`、`src/App.hpp` | 程序入口（`wxIMPLEMENT_APP`，注册图片格式处理器后创建主窗口） |
| `src/MainFrame.*` | 主窗口布局（类似 Logisim）：左侧栏 = 元件调色板 + 资源树，中间 = 画布 + 属性栏，最右 = 可折叠的 AI 助手面板；五个分栏统一使用 `ThemedSplitter`（画布区外面还套了一层 ERC 结果面板分栏，默认隐藏）。底部状态栏四段：① 状态/提示 ② 光标逻辑坐标 ③ 缩放与网格 ④ 仿真摘要（数字用**全角**、提示语不混半角字母 —— 状态栏是原生控件，中文与半角字符混排会被 GDI 的字体链接渲染得发虚发花）；同时持有仿真会话、绑定模拟菜单并按内容变化去抖重建仿真，负责「功能面板」菜单勾选同步与「工具 → ERC 校验」的结果分发 |
| `src/TinyEDA.rc`、`src/TinyEDA.manifest`、`src/assets/TinyEDA.ico` | **Windows 资源脚本**：往 exe 里嵌「comctl32 v6 清单」和「程序图标」。清单让控件用现代主题外观，`wxButton::SetBitmap` 依赖的 `BCM_SETIMAGELIST` 才被支持（否则左侧调色板的图标不显示）；图标是 16/20/24/32/40/48/64/96/128/256 十个尺寸的 `.ico`（由 `src/assets/make_app_icon.py` 从 `app_icon_source.png` 生成），决定 exe 在资源管理器/任务栏上的样子；窗口标题栏与任务栏按钮的图标由 `MainFrame` 用 `SetIcons()` 从同一份资源按尺寸取出（高 DPI 下才不糊）。CMake 里 `enable_language(RC)` + `target_sources` 挂上，只在 `WIN32` 下生效 |

> 约定：项目文件（`.xml`）的读写**只有 `src/DealProjectXML` 一处实现**，其它模块不要再各写一套；
> 以后要保存新的内容，改那一处即可。用户配置文件的读写同理，只在 `src/Settings`。
>
> 新增源文件直接放进 `src/` 即可，CMake 会自动收进工程（靠
> `file(GLOB_RECURSE ... CONFIGURE_DEPENDS)`）；**删除**源文件后第一次构建可能报
> “无法打开源文件 xxx.cpp”，再构建一次即可（或手动 `cmake -S . -B build`）。
> 新增文件若没被编译、或链接时报找不到符号，也手动跑一次 configure。

## 项目描述文件（.xml）定义

项目以单个 XML 文件保存（如 `project.xml`），同时包含**项目信息**与**电路图各元件信息**，类似 Logisim 的 `.circ` 文件。读写由 `src/DealProjectXML` 实现。

### 总体结构

```
teda-project           根元素（schema-version 属性标明格式版本）
├── info               项目信息
│   ├── name           项目名
│   ├── author         作者
│   ├── created        创建时间（ISO 8601）
│   ├── modified       最近修改时间（ISO 8601）
│   ├── description    项目描述
│   └── view           画布视口（offset-x/offset-y 逻辑原点、scale 缩放、grid-step 网格步长）
└── circuit            电路图
    ├── component      元件（门类/通用元件，Symbol）：位置 + 元数据
    │   ├── description  元件描述（可覆盖元数据默认值）
    │   └── param        通用参数（DataBits/resistance/... 键值对，可多个）
    └── wire           导线/总线（Linking）：折点序列
        ├── param      通用参数（可多个）
        └── point      折点（x/y，至少 2 个）
```

### 根元素

```xml
<teda-project schema-version="1.0">
```

| 属性 | 类型 | 必填 | 说明 |
|---|---|---|---|
| `schema-version` | 字符串 | 是 | 格式版本号，当前为 `1.0`。加载时按版本做兼容处理 |

### 项目信息 `<info>`

```xml
<info>
  <name>我的第一个电路</name>
  <author>nokna</author>
  <created>2025-10-08T15:30:00+08:00</created>
  <modified>2025-10-08T15:31:00+08:00</modified>
  <description>与非门驱动 LED 示例</description>
  <view offset-x="-40" offset-y="-30" scale="1.0" grid-step="10"/>
</info>
```

| 元素 | 类型 | 必填 | 说明 |
|---|---|---|---|
| `name` | 字符串 | 是 | 项目名 |
| `author` | 字符串 | 否 | 作者 |
| `created` | 时间 | 是 | 创建时间，ISO 8601 格式 |
| `modified` | 时间 | 否 | 最近修改时间 |
| `description` | 字符串 | 否 | 项目描述 |
| `view` | 元素 | 否 | 画布视口；`offset-x/offset-y` 为画布左上角对应的逻辑网格坐标，`scale` 为缩放比例，`grid-step` 为网格步长（默认 10）。加载后恢复画布视角 |

### 电路图 `<circuit>`

电路图包含任意多个 `<component>` 与 `<wire>`，顺序不限。

#### 元件 `<component>`（门类/通用元件）

```xml
<component id="1" type="NAND" name="与非门" category="LogicGate" x="0" y="0">
  <description>与非门：两个输入均为1时输出0，否则输出1</description>
  <param key="DataBits">1</param>
  <param key="inputs">2</param>
  <param key="outputs">1</param>
</component>
```

| 属性 | 类型 | 必填 | 说明 |
|---|---|---|---|
| `id` | 正整数 | 是 | 元件实例 ID，在 `<circuit>` 内唯一（对应 `CanvasItem::id`） |
| `type` | 字符串 | 是 | 元件类型串，与 `src/metadata/*.json` 中元数据的 `type` 字段一致（如 `"NAND"`、`"Resistor-IEC-Standard"`、`"IC-COM-FlipFlop-ClockedD"`），是加载时恢复元数据的**主键** |
| `name` | 字符串 | 是 | 中文显示名（如 `"与非门"`、`"标准电阻(IEC)"`），冗余字段，便于阅读，也可作加载兜底键 |
| `category` | 字符串 | 否 | 类别（如 `"LogicGate"`、`"Resistor"`），冗余字段；用于判定元数据子类（`LogicGate` → `LogicGateMetaData`） |
| `x`、`y` | 整数 | 是 | 元件锚点（图片中心）在逻辑网格上的坐标（对应 `CanvasItem::coords_x/coords_y`，已吸附网格） |
| `footprint` | 字符串 | 否 | 实例封装覆盖（KiCad 封装名，如 `Resistor_SMD:R_0805_2012Metric`）。为空/不存在表示使用元件定义默认封装；导出网表时实例值优先 |

> 2.0 格式还支持 `rotation`、`mirror`、`reference`、`value`、`library`、`definition-version` 等实例属性，均由 `src/DealProjectXML` 统一读写。

子元素：

| 元素 | 类型 | 必填 | 说明 |
|---|---|---|---|
| `description` | 字符串 | 否 | 元件描述；存在时覆盖元数据默认描述（写入 `MetaData::set_description`） |
| `param` | 键值对 | 否 | 通用参数，可多个；`key` 属性为参数名，文本为值。加载后写入 `MetaData::params`；对逻辑门，`DataBits`/`inputs`/`outputs` 同时写入类型化字段 |

#### 导线/总线 `<wire>`（Linking）

```xml
<wire id="3" type="WIRE" name="导线">
  <param key="DataBits">1</param>
  <point x="10" y="0"/>
  <point x="10" y="60"/>
  <point x="100" y="60"/>
</wire>
```

| 属性 | 类型 | 必填 | 说明 |
|---|---|---|---|
| `id` | 正整数 | 是 | 实例 ID，`<circuit>` 内唯一 |
| `type` | 字符串 | 是 | `"WIRE"`（导线）或 `"BUS"`（总线） |
| `name` | 字符串 | 否 | 中文显示名（`"导线"`/`"总线"`） |

子元素：

| 元素 | 类型 | 必填 | 说明 |
|---|---|---|---|
| `param` | 键值对 | 否 | 通用参数（如 `DataBits`），同 `component/param` |
| `point` | 坐标 | 是（≥2 个） | 折点序列，`x`/`y` 为逻辑网格坐标（对应 `Linking::points`）；导线无 `x/y` 属性，位置由折点决定 |

### 与 C++ 数据模型的对应

| XML | C++ |
|---|---|
| `teda-project@schema-version` | 文件格式版本 |
| `info/*` | 项目元信息（名称/作者/时间/描述） |
| `info/view` | `Canvas::offset_coords`、`Canvas::scale`、`GridStep` |
| `circuit/component` | `CanvasItem`（`Symbol` 子类） |
| `component@id` | `CanvasItem::id` |
| `component@type` | 元数据查找键（`MetaDataJson::load_metadata`） |
| `component@x/@y` | `CanvasItem::coords_x/coords_y` |
| `component/description` | `MetaData::set_description` |
| `component/param` | `MetaData::params` |
| `circuit/wire` | `Linking` 子类 |
| `wire/point` | `Linking::points` |

### 完整示例

```xml
<?xml version="1.0" encoding="UTF-8"?>
<!-- TinyEDA 项目描述文件 -->
<teda-project schema-version="1.0">

  <!-- 项目信息 -->
  <info>
    <name>与非门驱动 LED</name>
    <author>nokna</author>
    <created>2025-10-08T15:30:00+08:00</created>
    <modified>2025-10-08T15:31:00+08:00</modified>
    <description>示例：与非门输出经限流电阻点亮 LED</description>
    <view offset-x="-40" offset-y="-30" scale="1.0" grid-step="10"/>
  </info>

  <!-- 电路图 -->
  <circuit>

    <!-- 与非门：输出为1时点亮LED -->
    <component id="1" type="NAND" name="与非门" category="LogicGate" x="0" y="0">
      <description>与非门：两个输入均为1时输出0，否则输出1</description>
      <param key="DataBits">1</param>
    </component>

    <!-- 限流电阻（属性栏改过的值会保存在param里） -->
    <component id="2" type="Resistor-IEC-Standard" name="标准电阻(IEC)" category="Resistor" x="200" y="0">
      <param key="resistance">4.7k</param>
      <param key="tolerance">5%</param>
    </component>

    <!-- 发光二极管 -->
    <component id="3" type="Diode-COM-LED" name="发光二极管(LED)" category="Diode" x="320" y="0">
    </component>

    <!-- 导线：从与非门输出到电阻 -->
    <wire id="4" type="WIRE" name="导线">
      <point x="75" y="0"/>
      <point x="75" y="60"/>
      <point x="200" y="60"/>
    </wire>

  </circuit>
</teda-project>
```

### 容错与版本扩展

- **容错原则**：与现有代码"图片缺失/元数据缺失不报错"一致，加载时忽略未知元素、未知属性与无法解析的字段，缺失的 `type` 对应的元件按空元数据创建。
- **版本兼容**：`schema-version` 用于向前兼容。未来新增元素类型（如文本标注 `annotation`、子电路、总线标签等）或字段时递增主版本号，加载器按版本分支处理。
- **坐标单位**：所有坐标均为逻辑网格坐标（整数），网格步长由 `info/view@grid-step` 决定（默认 10），与画布吸附一致。

## 已知问题与约定

- **`src/UI_frame_1.cpp` 目前不参与构建**（见 CMakeLists 的排除规则）。它是分步教程式的独立示例，
  自带 `wxIMPLEMENT_APP(MyApp)` 与 `MyFrame`，与 `demoApp.cpp` 的应用入口重复：一起编会
  `LNK2005`（`WinMain` / `wxCreateApp` / `wxTheAppInitializer` 重复定义）→ `LNK1169`。
  它是否取代 `demoApp`/`demoMainFrame` 需要团队决定，决定前先排除；文件仍保留在版本库
  （它 include 的 `src/mondrian.xpm` 也一并保留）。另外它用的是 `#include "Explorer\ExplorerPane.h"`
  （反斜杠），MSVC 能编过，GCC/MinGW 不行。
- **`<wire>` 没有 `<description>`**：规范里给 `<wire>` 定义的子元素只有 `param`/`point`，
  所以导线上被编辑过的「描述」不会写进文件（而属性栏对导线仍显示可编辑的描述框）。
  要修的话：规范里给 wire 补一个 `<description>`，或者属性栏对导线隐藏它。
- `<modified>` 每次保存都会刷新为当时时间（设计如此）；`<name>` 为空时写成 `Untitled`。
- 本机工作区里保留、但不参与构建、也不进版本库的文件：`src/ExplorerBak/`（备份目录）、
  `src/main.cpp`（本地测试入口）、`src/Explorer.zip`。CMakeLists 里有对应的排除规则。
- 直接 `cmake --build build` 会因 jsoncpp 自带测试工程返回 exit code 1（与本项目无关），
  只编主程序请用 `--target TinyEDA`。
