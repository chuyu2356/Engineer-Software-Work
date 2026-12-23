# 二维桁架结构受力分析软件（TAS）

> **Truss Analysis System**
> 工程软件工程与质量课程设计项目仓库
> 当前状态：**成员1（主界面 / 工程管理 / FastCAE 集成）已完成并验证；成员2（工程模型管理）已实现并通过模块/界面测试**；成员3～成员7待接入

![TAS 主界面](Documents/Images/TAS_MainWindow.png)

## 项目目标

基于国产开源 CAE 集成平台 **FastCAE**，开发面向二维线弹性桁架结构的分析与质量保障软件，完成最小闭环：

`模型导入/建立 → 材料与截面参数 → 节点荷载与支座约束 → 输入校验 → 求解器调用 → 结果解析 → 结果显示/导出`

课程要求：至少 5 项核心功能、至少 2 次正式技术评审、不少于 15 个测试用例、理论算例验证、组间交叉测试、缺陷清单与回归、V1.0/V2.0 两个版本及完整交付材料。

## 已确认信息

- 团队人数：**7 人**（具体姓名/学号与最终分工待填写）；
- 求解器：**OpenRadioss**（starter/engine 独立可执行程序；本工作区已验证支持 `/TRUSS` + `/PROP/TYPE2`）；
- 开发语言：**C++**；
- 开发环境：FastCAE 源码（`E:\FastCAE`）+ Qt 5.14.2 MSVC2017 64-bit + VS2022 + CMake；
- 当前 FastCAE/AppRadioss 前端没有 Truss 属性类、`/PROP/TYPE2` 适配器或 `/TRUSS` 读写适配器，因此 TAS 需要自行实现 Truss 前后处理或进行二次开发扩展。

## 成员1已交付内容

- **统一数据结构**：节点、杆件、节点荷载、支座约束、节点/杆件结果、求解器配置；
- **工程管理**：`.tasproj`（JSON v1）新建/打开/保存/另存、未保存修改提示、命令行打开工程；
- **主界面**：菜单/工具栏、工程与模块导航树、工程概览页、模块占位页、状态栏；
- **FastCAE 集成**：`TASApp` 使用 `FITKApplication` + `TASMainWindowGenerator` + 全局数据/组件工厂；
- **模块接入接口**：`MainWindow::registerModulePage()`、`ProjectManager` 信号与统一数据访问；
- **示例工程**：`Models/sample_three_bar_truss.tasproj`（三杆三角桁架草案）；
- **构建/运行/部署/测试**：CMake、`scripts/`、`SourceCode/Tests/`；
- **文档**：需求分析 v0.2、总体设计说明书 v0.1、待办流程清单 v0.3、成员1工作记录。

## 成员2已交付内容（隔离副本完成，待成员2本人应用补丁后并入团队分支）

- **模型管理正式页面**：`SourceCode/Model/` 的 `ModelManagerPage` 通过成员1的 `registerModulePage("model", ...)` 替换占位页，复用 `ProjectManager` 与 TASProject v1；
- **模型导入**：C++ 实现 TAS 模型 CSV（`[NODES]`/`[ELEMENTS]`）与 Gmsh 2.2 ASCII 两节点线单元导入，严格校验编号、引用、自环、零长度并给出稳定错误码；
- **二维显示与信息查看**：节点/杆件/编号绘制，适应窗口、缩放、编号开关，节点/杆件只读信息表、双向选择高亮、尺寸/杆长/连通性摘要；
- **几何编辑与诊断**：添加/编辑/删除节点和杆件，节点改号级联引用，阻止删除被引用节点，几何修改清空失效结果，孤立节点/不连通提醒；
- **模型与测试**：基准五节点双斜杆桁架（`.tasproj`、`.tasmodel.csv`、`.msh`）和扩展悬臂桁架；新增 26 个核心测试方法和 8 个界面/集成测试方法；6 张真实 Windows 运行截图；
- **文档**：[模型管理模块设计与使用说明](Documents/04_模型管理模块设计与使用说明.md)、[成员2工作记录](DevelopmentRecord/成员2_工作记录.md)、[成员2功能测试记录](DevelopmentRecord/成员2_功能测试记录.md)及[Excel版测试记录](Documents/Tests/成员2_模型管理功能测试记录.xlsx)。

> 成员2的导入只设置几何，新杆件 E/A 默认 0，需成员3设置；完整几何替换前界面会确认并清空旧荷载/约束/结果。成员2未修改原始 Git 仓库，以上内容通过交付补丁合并。

## 文档索引

| 文档 | 说明 |
|---|---|
| [需求分析](Documents/01_需求分析.md) | 范围、功能/非功能需求、数据接口、质量和验收标准（v0.2） |
| [待办流程清单](Documents/02_待办流程清单.md) | 成员1完成情况、工作阶段、评审/测试/交付与 Git 流程（v0.3） |
| [总体设计说明书](Documents/03_总体设计说明书.md) | 架构、TASCore/TASGui/TASApp 设计、工程文件格式、接口与部署（v0.1） |
| [模型管理模块设计与使用说明](Documents/04_模型管理模块设计与使用说明.md) | 成员2模块架构、格式、规则、操作流程和接口边界 |
| [成员1工作记录](DevelopmentRecord/成员1_工作记录.md) | 成员1任务记录、实现决策与验证证据 |
| [成员2工作记录](DevelopmentRecord/成员2_工作记录.md) / [成员2功能测试记录](DevelopmentRecord/成员2_功能测试记录.md) | 成员2实现、真实测试与截图证据 |
| [二维桁架课程设计_对话归纳与AI交接文档](Documents/References/二维桁架课程设计_对话归纳与AI交接文档.md) | 前期需求与讨论记录 |
| [FastCAE_开发环境交接](Documents/References/FastCAE_开发环境交接.md) | FastCAE 构建环境、已验证能力与限制 |

## 目录结构

```text
TrussAnalysisSystem/
├── CMakeLists.txt
├── README.md
├── .gitignore / .gitattributes
├── SourceCode/
│   ├── Common/            # TASCore：数据结构、工程文件、ProjectManager
│   ├── MainWindow/        # TASGui：主界面、概览页、新建对话框、占位页
│   ├── App/               # TASApp：main + FastCAE FITKApplication 适配
│   ├── Tests/             # TASCoreTests、TASGuiTests
│   ├── Model/             # 成员2：模型导入、二维显示、节点/杆件管理
│   ├── Parameter/         # 待成员3
│   ├── Load/              # 待成员4
│   ├── Solver/            # 待成员5
│   └── Result/            # 待成员6
├── Models/
│   ├── sample_three_bar_truss.tasproj
│   └── README.md
├── scripts/               # build / run_dev / deploy（.ps1 + .cmd）
├── Documents/
│   ├── 01_需求分析.md
│   ├── 02_待办流程清单.md
│   ├── 03_总体设计说明书.md
│   ├── Images/TAS_MainWindow.png
│   ├── References/
│   ├── Reviews/
│   ├── Tests/
│   └── Meetings/
├── DevelopmentRecord/
├── TestCases/
├── Version_V1.0/
├── Version_V2.0/
├── PPT/
└── Video/
```

## 构建与运行

### 依赖

- Qt 5.14.2 MSVC2017 64-bit（本机：`C:\Qt\Qt5.14.2\5.14.2\msvc2017_64`）；
- Visual Studio 2022（MSVC 19.44）；
- CMake ≥ 3.16（本机：`C:\mingw64\bin\cmake.exe`）；
- FastCAE APPRadioss 源码/已构建框架库（本机：`E:\FastCAE\FITK_Apps\APPRadioss`，输出库在 `output\bin`）。

### 使用脚本构建（推荐）

Windows PowerShell 默认可能禁止执行 `.ps1`，可用 `.cmd` 包装或显式指定执行策略：

```powershell
scripts\build.cmd
# 或
powershell -NoProfile -ExecutionPolicy Bypass -File scripts\build.ps1
```

脚本会自动探测 `..\FITK_Apps\APPRadioss`（也可用 `-FastCAERoot` 或环境变量 `FASTCAE_ROOT` 指定）。仅构建纯 Qt 界面开发版（已验证可构建、通过测试并启动）：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File scripts\build.ps1 -NoFastCAE
```

### 手动 CMake 构建

```powershell
cmake -S E:\FastCAE\TrussAnalysisSystem -B E:\FastCAE\TrussAnalysisSystem\build ^
  -G "Visual Studio 17 2022" -A x64 ^
  -DCMAKE_PREFIX_PATH=C:/Qt/Qt5.14.2/5.14.2/msvc2017_64 ^
  -DTAS_FASTCAE_ROOT=E:/FastCAE/FITK_Apps/APPRadioss
cmake --build E:\FastCAE\TrussAnalysisSystem\build --config Release --parallel 8
```

### 运行

```powershell
scripts\run_dev.cmd Models\sample_three_bar_truss.tasproj
```

或直接运行 `build\bin\Release\TASApp.exe`（FastCAE 模式需要 Qt `bin` 目录在 `PATH` 中）。也支持命令行传入 `.tasproj` 工程文件。

### 测试

```powershell
$env:PATH = 'C:\Qt\Qt5.14.2\5.14.2\msvc2017_64\bin;' + $env:PATH
ctest --test-dir build -C Release --output-on-failure
```

当前成员1自测状态（2026-12-21，Release 构建）：

- `TASCoreTests`：9 个测试方法通过（QTest 统计 11 passed）；
- `TASGuiTests`：4 个测试方法通过（QTest 统计 6 passed）；
- `TASApp`：FastCAE 模式启动、打开示例工程、独立部署目录运行均已验证。

### 部署

```powershell
scripts\deploy.cmd
```

输出到 `dist\TAS\`（不提交到 Git）。脚本复制 FastCAE DLL、运行 `windeployqt` 并补充 `Qt5Network.dll`；已验证 `dist\TAS\TASApp.exe` 在不设置 Qt `PATH` 的最小环境中启动。

## 模块接入约定（成员2～成员7）

- 页面通过 `TAS::MainWindow::registerModulePage(key, page)` 替换占位页；
- 模块键：`model`、`material`、`load`、`constraint`、`solver`、`result`；
- 数据访问：`window->projectManager()`；修改 `mutableProject()` 后必须调用 `markModified()`；
- 保留 `TASProject` v1 字段兼容性；新增字段请同步更新序列化、测试和设计说明书；
- 求解器路径等使用 `SolverSettings`，不要硬编码个人电脑路径；
- 详细接口和分工见 [总体设计说明书](Documents/03_总体设计说明书.md)。

## Git 协作

- 远程仓库：`https://github.com/chuyu2356/Engineer-Software-Work.git`（默认分支 `main`）；
- 分支约定：
  - `main`：稳定基线/正式交付；
  - `develop`：日常集成；
  - `feature/<成员>/<主题>`：功能开发；
  - `bugfix/<缺陷编号>-<简述>`：缺陷修复；
- 提交信息示例：`feat(model): ...`、`fix(solver): ...`、`test(result): ...`、`docs(req): ...`；
- 构建产物、Qt 运行时、`dist/` 不提交；大文件使用 Releases/Git LFS 或按老师要求处理；
- 当前待办：邀请团队成员为协作者、设置 `main` 分支保护。

## 当前下一步

1. 成员5确认 OpenRadioss 静态桁架输入/调用/结果解析接口；
2. 成员2本人审阅并应用模型管理补丁，成员3～成员6继续替换对应占位页面；
3. 成员1收集团队名单/分工，组织需求与设计评审，并完成协作者邀请；
4. 团队完成标准算例冻结、≥15 个测试用例、评审、交叉测试、缺陷与 V1.0/V2.0 版本。

---

*AI 辅助生成的内容必须经人工检查和验证；需求/设计最终以评审确认版本为准。*
