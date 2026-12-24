# 二维桁架结构受力分析软件（TAS）

> **Truss Analysis System**
> 工程软件工程与质量课程设计项目仓库
> 当前状态：**TAS V1.0（`c943906`/`v1.0`）与 V2.0（`f87f559`/`v2.0`）均已发布**。V1.0 完成 108 步构建、CTest 12/12、真实 OpenRadioss 两单位验证；V2.0 修复 BUG-QUALITY-002，将 6 条编译警告降为 **0**，CTest 12/12、真实求解 3/3、T24 回归通过。已登记缺陷 6/6 关闭；组间交叉测试与答辩交付包装待外部/团队完成。

![TAS 主界面](Documents/Images/TAS_MainWindow.png)

## 项目目标

基于国产开源 CAE 集成平台 **FastCAE**，开发面向二维线弹性桁架结构的分析与质量保障软件，完成最小闭环：

`模型导入/建立 → 材料与截面参数 → 节点荷载与支座约束 → 输入校验 → 求解器调用 → 结果解析 → 结果显示/导出`

课程要求：至少 5 项核心功能、至少 2 次正式技术评审、不少于 15 个测试用例、理论算例验证、组间交叉测试、缺陷清单与回归、V1.0/V2.0 两个版本及完整交付材料。

## 已确认信息

- 团队人数：**7 人**（名单与最终分工已收集）；
- 求解器：**OpenRadioss**（starter/engine 独立可执行程序；本工作区已验证支持 `/TRUSS` + `/PROP/TYPE2`）；
- 开发语言：**C++**；
- 开发环境：FastCAE 源码（`E:\FastCAE`）+ Qt 5.14.2 MSVC2017 64-bit + VS2022 + CMake；
- 当前 FastCAE/AppRadioss 前端没有 Truss 属性类、`/PROP/TYPE2` 适配器或 `/TRUSS` 读写适配器，因此 TAS 需要自行实现 Truss 前后处理或进行二次开发扩展。

## 已完成模块与交付内容

| 模块 | 负责人 | 状态 | 说明 |
|---|---|---|---|
| 数据结构、工程管理、主界面、FastCAE 集成 | 成员1 | 已完成初版 | `.tasproj` 工程读写、主界面、概览页、模块注册接口、FastCAE `FITKApplication` 接入 |
| 结果展示与数据管理 | 成员6 | 已完成并合入 | `SourceCode/Result`（TASResult 库）：结果统计/校验、变形图、位移与轴力表、CSV/`.tasres` 导入导出 |
| 模型管理 | 成员2 | 已完成并通过 PR #3 合入 | `SourceCode/Model`（TASModel 库）：CSV/Gmsh 几何导入、节点/杆件编号二维显示、信息表与画布联动、几何增删改和拓扑诊断 |
| 材料与截面 | 成员3 | 已完成 B-04 接线并支持可选 `nu` | `SourceCode/Parameter`（`TASParameter`）：E/A、节点坐标、可选泊松比编辑，嵌入模式复用主窗口工程；公共 `Element`/`TASProject` 读写 `nu`，旧工程无该字段时保持未设置；`TASApp` 已注册材料页；`MaterialTests`/`MaterialIntegrationTests` 已进入主工程 CTest |
| 节点荷载/支座约束 | 成员4 | 已完成并合入 | `SourceCode/Load`（TASLoad 库）：多工况荷载、Fx/Fy 与极坐标输入、支座约束、刚体约束检查；`TASProject` 数据格式升级到 v2 并兼容 v1 |
| OpenRadioss 求解适配 | 成员5 | 已完成并通过 PR #6 合入 | `SourceCode/Solver`（TASSolver 库）：OpenRadioss 输入生成、Starter/Engine 调用、`.sty` 位移解析、杆件轴力计算、`.tasres` 回填、求解页面；真实算例最大相对误差约 0.012% |
| 输入校验、错误日志与质量基础 | 成员7 | 已接入求解页/服务 | `SourceCode/Quality`（TASQuality）：结构化输入校验、连通分量刚度矩阵秩检查、统一错误转换、JSON Lines 日志；统一入口为 `SolverInputValidator::validateAll()`，每次运行写 `tas-YYYYMMDD.log`；另有 T01～T24 计划与缺陷/评审/报告模板 |

### 成员1已交付内容

- **统一数据结构**：节点、杆件、节点荷载、支座约束、节点/杆件结果、求解器配置；
- **工程管理**：`.tasproj`（JSON，当前格式版本 v2，兼容读取 v1）新建/打开/保存/另存、未保存修改提示、命令行打开工程；
- **主界面**：菜单/工具栏、工程与模块导航树、工程概览页、模块占位页、状态栏；
- **FastCAE 集成**：`TASApp` 使用 `FITKApplication` + `TASMainWindowGenerator` + 全局数据/组件工厂；
- **模块接入接口**：`MainWindow::registerModulePage()`、`TASModuleInstaller` 集中注册、`ProjectManager` 信号与统一数据访问；
- **示例工程**：`Models/sample_three_bar_truss.tasproj`（三杆三角桁架草案）；
- **构建/运行/部署/测试**：CMake、`scripts/`、`SourceCode/Tests/`；
- **文档**：需求分析、总体设计说明书、待办流程清单、成员1工作记录。

### 成员6已交付内容（结果模块，2026-12-23 合入）

- `SourceCode/Result`（静态库 `TASResult`）：
  - `ResultAnalyzer`：结果摘要、最大位移/拉压轴力统计、变形坐标换算、自动放大系数、结果合法性校验；
  - `ResultFileIO`：`.tasres`（JSON v1）导入/导出、CSV 导出（UTF-8 BOM，节点位移/杆件轴力两节）；
  - `ResultDeformedView`：变形图（未变形虚线 + 按轴力着色变形线、图例、放大系数、节点编号）；
  - `ResultPage`：摘要区、导入/导出工具条、变形图/节点位移/杆件轴力三个页签、异常提示；
- `SourceCode/App/TASModuleInstaller`：将结果页注册到主窗口 `result` 模块，替换原占位页；
- `SourceCode/Tests/TASResultTests.cpp`：18 项自动化用例 + 1 项截图用例（默认跳过）；
- 示例：`Models/sample_three_bar_truss_solved.tasproj`、`Models/sample_three_bar_truss_result.tasres`；
- 理论算例 V-001：三杆三角桁架理论解与软件结果显示/导出校核，结果记录见 `Documents/Tests/成员6_结果模块测试记录.md`；
- 结果展示截图：`Documents/Images/成员6_结果展示_变形图.png`、`成员6_结果展示_节点位移.png`、`成员6_结果展示_杆件轴力.png`。

> 结果页与 `.tasres` 契约的设计说明见总体设计说明书 §6.4。成员6的测试记录为纯 Qt 模式（`TAS_ENABLE_FASTCAE=OFF`）执行；成员1在合并成员2/4/5/7后的 FastCAE 模式下重新构建并确认 10/10 测试套件通过（见下文测试结果）。

### 成员2已交付内容（工程模型管理，2026-12-23 通过 PR #3 合入）

- `SourceCode/Model`（静态库 `TASModel`）：`ModelImporter`（TAS 几何 CSV、Gmsh 2.2 ASCII 两节点线单元及错误码）、`ModelService`（节点/杆件增删改、引用级联、替换规则、长度/范围/连通性诊断）、`TrussModelView`（节点/杆件/编号绘制、适应窗口、缩放与选择高亮）、`ModelManagerPage`（信息表、编辑对话框、成功/失败反馈）；
- `SourceCode/App/TASModuleInstaller`：在 `installModulePages()` 中注册模型管理页，沿用成员1/6 的集中接入约定；
- 模型：`Models/truss_simple.tasproj`、`Models/truss_simple.tasmodel.csv`、`Models/truss_simple.msh`、`Models/truss_cantilever.tasmodel.csv`；新杆件 E/A 默认 0，材料/截面由成员3设置；
- 测试：`SourceCode/Tests/TASModelTests.cpp`（26 个核心测试方法）与 `TASModelGuiTests.cpp`（8 个界面/集成方法），覆盖导入、非法输入保留原数据、编辑、保存往返、选择/缩放与摘要；
- 文档与证据：[模型管理模块设计与使用说明](Documents/04_模型管理模块设计与使用说明.md)、[成员2工作记录](DevelopmentRecord/成员2_工作记录.md)、[成员2功能测试记录](DevelopmentRecord/成员2_功能测试记录.md)、[Excel版测试记录](Documents/Tests/成员2_模型管理功能测试记录.xlsx)，以及 `DevelopmentRecord/Images/Model/` 下 6 张真实运行截图和 `DevelopmentRecord/TestLogs/` 原始日志。

> 成员2的模块级记录不替代团队正式评审、组间交叉测试和总体质量报告；成员1已在合并后的 FastCAE 模式 Release 构建中复验全部 10/10 测试套件。

### 成员3已交付内容（材料与截面，PR #4 + PR #8 + B-04 正式接线）

- `SourceCode/Parameter` + `SourceCode/Tests/MaterialTests.cpp`：
  - 独立程序 `TASMember3` 可打开 `.tasproj`，编辑杆件 E/A、可选泊松比 `nu` 和节点坐标；
  - `ParameterDocument` 独立读写工程并保留原工程版本、荷载工况、约束、求解设置及未知字段；
  - 成员3记录包含 40 项业务用例（含 V2.0 后补充回归）；`MaterialTests` 当前 42 passed、0 failed（含框架计数）；独立工程 CTest 1/1 与 `MaterialTests` 41 passed 为成员1此前验证结果；
  - 文档与证据：[成员3工作记录](DevelopmentRecord/成员3_工作记录.md)、[成员3参数边界值测试记录](Documents/Tests/成员3_参数边界值测试记录.md)、`Documents/Images/M3_*.png`。
- PR #8 接入准备与 B-04 正式接线（已合入主工程）：
  - `MaterialModule.h` 提供 `TAS::installMaterialPage(MainWindow&)`；
  - `MaterialPage` 新增嵌入模式 `MaterialPage(ProjectManager&, QWidget*)`，直接复用主窗口工程；
  - 成员1完成 B-04：根 `SourceCode/CMakeLists.txt` 加入 `add_subdirectory(Parameter)`，`TASApp` 链接 `TASParameter`，`TASModuleInstaller::installModulePages()` 调用 `installMaterialPage(*window)`；
  - `MaterialTests`（40 项业务用例，含显式 0 ν 回归）与 `MaterialIntegrationTests`（10 项业务用例，包含嵌入模式泊松比编辑/清空、混合值、越界历史值和求解输入 E/A/ν 验证）已进入主工程 CTest；
  - 公共 `Element` 通过 `std::optional<double> nu` 保存可选泊松比；`TASProject` 缺省时不写 `nu`，显式 0 会保留，旧工程无 `nu` 时可正常读取；嵌入模式与独立编辑器均可编辑/清空泊松比；
  - 求解器 `/MAT/LAW1` 使用 `nu`（缺省值 0.3 保持旧工程与标准算例兼容），材料分组按 `(E, nu)` 进行。
- **当前集成边界**：成员3范围已全部接入主工程，主工程 CTest **12/12**；旧工程兼容通过 `nu` 缺省/显式 0/无效值测试；后续进入 V1.0 正式测试与评审。


### 成员4已交付内容（节点荷载与支座约束，2026-12-23 合入）

- `SourceCode/Load`（静态库 `TASLoad`）：
  - `LoadPage`：工况新建/切换/重命名/删除，节点荷载 Fx/Fy 或“大小/方向角”输入，表格显示合力与方向，同一工况同一节点只保留一条合力，修改后清空结果；
  - `BoundaryPage`：铰支座、X 向滚动支座、Y 向滚动支座预设，节点约束增删改及状态提示；
  - `LoadConditionService`：荷载、约束、工况的统一写入与校验接口，失败不修改工程，成功调用 `markModified()`；
  - `LoadMath`：纯 C++17 极坐标换算、荷载合法性检查与刚体约束检查（不替代刚度矩阵奇异/内部机构检查）；
- 数据模型升级：`TASProject::FormatVersion = 2`，新增 `LoadCase`、`activeLoadCaseName`、`inactiveLoadCases`；只有一个默认工况时仍写 version 1，存在多工况/自定义工况名时写 version 2，读取兼容 v1；
- 模块接入：成员4原先在 `TASMainWindow` 构造函数中直接注册荷载/约束页；成员1集成时统一迁移到 `TASModuleInstaller::installModulePages()`；
- 测试：`TASLoadMathTests`（独立数学检查）、`TASLoadTests`（8 个 QTest 方法）、`TASLoadGuiTests`（1 个 GUI 方法），在合并后的 FastCAE 模式 CTest 10/10 中通过；
- 文档与证据：[荷载与约束模块设计与使用说明](Documents/05_荷载与约束模块设计与使用说明.md)、[成员4工作记录](DevelopmentRecord/成员4_工作记录.md)、[成员4荷载约束模块集成测试记录](Documents/Tests/成员4_荷载与约束模块集成测试记录.md)。

> 成员4的代码最初由 10 个提交直接推送到 `main`（未走 PR）；成员1已将成员2的 PR #3 与这些提交合并，使 `main`/`develop` 统一，并补齐注册与文档。

### 成员7已交付内容（输入校验、日志与求解集成，PR #7 已合入）

- `SourceCode/Quality`（静态库 `TASQuality`，只依赖 TASCore/Qt Core）：
  - `InputValidator`：检查单位、空模型、节点/杆件 ID、坐标、引用、长度、`E/A`、当前/非当前工况、荷载、支座、OpenRadioss/OpenCourant、自动探测配置、分析方式/线程/超时/阻尼与可选路径；输出带问题码、对象、字段、用户建议的结构化 `ValidationIssue`；
  - 结构秩检查：按杆件连通分量组装约束后的有效刚度矩阵并选主元消去，定位刚体约束不足、未约束分量和支座看似足够时的内部机构；不替代真实求解；
  - `ErrorHandler`：统一生成模块、问题码、用户消息、技术详情和修正建议，并限制多条提示长度；
  - `AppLogger`：内存与 UTF-8 JSON Lines 日文件日志；`logSolverRun()` 记录命令、工作目录、退出码、正常/超时、耗时及截断到 64 KiB 的 stdout/stderr；写盘失败仍保留内存记录；
- 求解集成：`SolverInputValidator::validateAll()` 委托统一校验；`SolverPage` 与 `SolverService::start()` 在机构、约束、参数或配置非法时阻止进程启动；`SolverService` 结束时写 `Info/SOLVER_RUN_OK` 或 `Error/SOLVER_RUN_FAILED` JSON Lines 日志，包含完整 Starter/Engine 命令、退出码、耗时、正常/超时及截断输出；
- `SourceCode/Tests/TASQualityTests.cpp`：21 个功能测试方法（QTest 统计 23 passed），原始输出见 `DevelopmentRecord/TestLogs/TASQualityTests_integration.log`，包括方形四杆机构检出、斜杆恢复满秩、OpenCourant/运行参数和日志落盘；
- 质量文档与模板：
  - [输入校验与日志基础设计](Documents/06_输入校验与日志基础设计.md)
  - [团队测试计划与用例清单](Documents/Tests/团队测试计划与用例清单.md)（T01～T24）
  - [团队缺陷清单](Documents/Defects/缺陷清单.md)（已录入成员6的 3 个真实缺陷和成员7的 1 个 MSVC 头文件缺陷）
  - [评审记录模板](Documents/Reviews/评审记录模板.md)、[测试报告模板](Documents/Tests/测试报告模板.md)、[质量改进报告模板](Documents/Quality/质量改进报告模板.md)
  - [成员7工作记录](DevelopmentRecord/成员7_工作记录.md)

> 当前边界：统一校验和结构化日志已接入求解链路；模型/荷载/结果页面保留自己的即时提示。模板不代表评审二、V1.0 测试或质量改进报告已经完成。
>
> 2026-12-24 集成复验发现 `ErrorHandler.cpp` 缺少 `<QStringList>`，在 MSVC/Qt 5.14.2 下编译失败；已在提交 `f938c39` 补齐头文件，FastCAE 模式 10/10 通过。

### 成员5已交付内容（求解计算模块，2026-12-24 通过 PR #6 合入）

- `SourceCode/Solver`（静态库 `TASSolver`）：
  - `OpenRadiossDeck`：生成 Starter/Engine 输入卡，支持 `/TRUSS`、`/PROP/TYPE2`、`/MAT/LAW1`、`/BCS`、`/CLOAD`；按唯一 `(E,nu)`、唯一 A 拆分材料/截面/部件，`nu` 缺省沿用 0.3；支持 `m-N-Pa` 与 `mm-N-MPa` 单位声明；
  - `SolverInputValidator`：求解前最小校验（编号、E/A/可选 `nu`、节点引用、约束数量、单位体系与配置）；空荷载或全零荷载工况在启动 `Starter` 前以错误阻断（`BUG-SOLVER-001`），不再触发 OpenRadioss 退出码 43；
  - `OpenRadiossResult`：解析 `.sty` 节点位移，按 `N = EA/L·ΔL` 计算杆件轴力，受拉为正、受压为负；
  - `SolverService`：异步调用 Starter/Engine，自动推导运行环境，记录日志，处理超时/取消/失败，更新工程结果并导出 `.tasres`；
  - `SolverPage`：求解器路径/工作目录/分析方式配置、输入检查、运行/取消、状态/日志、跳转结果页；
- `SourceCode/Tests`：新增 `TASSolverTests.cpp` 与无求解器回归用的 `TASFakeRadioss.cpp`；默认 16 passed / 2 skipped，真实求解器用例在配置环境变量后通过；
- 标准算例：`TestCases/Solver/standard_three_bar_truss/`（m-N-Pa 与 mm-N-MPa 两套输入、原始 `.sty` 与 `.tasres` 结果），V-002 位移/轴力最大相对误差约 0.012%；
- 说明：实际验证使用 OpenCourant 20261011（OpenRadioss 社区续作，输入格式兼容）；默认采用显式动力松弛，隐式线性方式需要 MUMPS；
- 详细记录：[成员5求解模块测试记录](Documents/Tests/成员5_求解模块测试记录.md)、[成员5工作记录](DevelopmentRecord/成员5_工作记录.md)、[标准算例说明](TestCases/Solver/standard_three_bar_truss/README.md)。

> 成员1在合并后的 FastCAE 模式 Release 构建中通过 CTest 10/10，并使用本机 `E:\FastCAE\可执行程序\AppRadioss\OpenRadioss\exec` 下的 Starter/Engine 实跑 `realSolverIfAvailable`：m-N-Pa 与 mm-N-MPa 均通过，位移/轴力与成员5 V-002 记录一致。
>
> 说明：该版本 OpenRadioss Starter 无法处理空荷载或全零荷载工况（缺少有效 `/CLOAD` 时会以 `forrtl: severe (43): file name specification error` 退出）。TAS 现在在输入检查阶段将这种情况列为错误，提示“在当前工况添加至少一个非零节点荷载，或切换到有荷载的工况”，不会启动外部求解器。

![求解设置页面](Documents/Images/成员5_求解设置_求解完成.png)

## 文档索引

| 文档 | 说明 |
|---|---|
| [需求分析](Documents/01_需求分析.md) | 范围、功能/非功能需求、数据接口、质量和验收标准（v0.9） |
| [待办流程清单](Documents/02_待办流程清单.md) | 当前进展、团队待办、工作阶段、评审/测试/交付与 Git 流程（v0.13） |
| [总体设计说明书](Documents/03_总体设计说明书.md) | 架构、TASCore/TASGui/TASModel/TASParameter/TASLoad/TASSolver/TASResult/TASQuality/TASApp 设计、工程文件 v2、`.tasres` 与成员7校验日志接口（v0.12） |
| [输入校验与日志基础设计](Documents/06_输入校验与日志基础设计.md) | 成员7问题码、统一校验规则、连通分量刚度矩阵秩检查、错误与 JSON Lines 日志契约 |
| [团队测试计划与用例清单](Documents/Tests/团队测试计划与用例清单.md) | T01～T24 正式用例计划、已有模块证据与待执行边界 |
| [团队缺陷清单](Documents/Defects/缺陷清单.md) | 真实缺陷登记、状态定义和新增缺陷模板 |
| [评审记录模板](Documents/Reviews/评审记录模板.md) / [测试报告模板](Documents/Tests/测试报告模板.md) / [质量改进报告模板](Documents/Quality/质量改进报告模板.md) | 评审二、V1.0/V2.0 测试与质量改进的待填写模板 |
| [成员7求解质量集成评审记录](Documents/Reviews/REV-02_20261224_成员7求解质量集成评审.md) | PR #7代码与集成评审范围、检查项、发现、验证证据与“通过、同意合入”结论 |
| [V1.0正式测试报告](Documents/Tests/TAS_V1.0_正式测试报告.md) | V1.0环境、108步构建、12/12测试、真实求解器与T01～T24执行结论 |
| [V1.0项目级评审记录](Documents/Reviews/REV-02_20261224_TAS_V1.0项目级代码与集成评审.md) | 评审二全项目范围、检查项、BUG-QUALITY-002及V2整改要求 |
| [V1.0发布说明](Version_V1.0/README.md) | V1.0标签、功能范围、验证基线和已知问题 |
| [V2.0正式测试报告](Documents/Tests/TAS_V2.0_正式测试报告.md) | BUG-QUALITY-002修复后的108步0警告构建、12/12、真实求解3/3与T24回归 |
| [V1.0→V2.0质量改进报告](Documents/Quality/TAS_V1.0_V2.0_质量改进报告.md) | 真实警告缺陷、根因、修复提交、回归及改进前后定量指标 |
| [V2.0发布说明](Version_V2.0/README.md) | V2.0改进、验证结果、标签与流程遗留 |
| [成员7工作记录](DevelopmentRecord/成员7_工作记录.md) | 成员7实现、测试、文档与后续交接 |
| [成员1工作记录](DevelopmentRecord/成员1_工作记录.md) | 成员1任务记录、实现决策与集成同步记录 |
| [成员6工作记录](DevelopmentRecord/成员6_工作记录.md) | 结果模块实现清单、设计决策与交接说明 |
| [成员6结果模块测试记录](Documents/Tests/成员6_结果模块测试记录.md) | 18 项自动化用例、V-001 理论解校核、3 个缺陷整改记录 |
| [成员5求解模块测试记录](Documents/Tests/成员5_求解模块测试记录.md) | OpenRadioss 输入生成、调用、结果解析、V-002 标准算例与失败场景测试记录 |
| [成员5工作记录](DevelopmentRecord/成员5_工作记录.md) | 求解模块实现清单、设计决策、接口与交接说明 |
| [成员5标准算例](TestCases/Solver/standard_three_bar_truss/README.md) | 三杆桁架理论解、真实求解结果、相对误差与复现方式 |
| [模型管理模块设计与使用说明](Documents/04_模型管理模块设计与使用说明.md) | 成员2模块架构、格式、规则、操作流程和接口边界 |
| [荷载与约束模块设计与使用说明](Documents/05_荷载与约束模块设计与使用说明.md) | 成员4模块数据模型、多工况、校验、界面操作与格式 v2 兼容说明 |
| [成员2工作记录](DevelopmentRecord/成员2_工作记录.md) / [成员2功能测试记录](DevelopmentRecord/成员2_功能测试记录.md) | 成员2实现、真实测试、截图与自检改进证据 |
| [成员3工作记录](DevelopmentRecord/成员3_工作记录.md) / [成员3参数边界值测试记录](Documents/Tests/成员3_参数边界值测试记录.md) | 成员3材料/截面编辑器的实现、测试与 B-04 正式接入主工程记录 |
| [成员4工作记录](DevelopmentRecord/成员4_工作记录.md) / [成员4集成测试记录](Documents/Tests/成员4_荷载与约束模块集成测试记录.md) | 成员4提交内容整理与合并后 FastCAE 模式验证证据 |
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
│   ├── Quality/           # TASQuality：输入校验、结构秩检查、错误转换、日志（成员7）
│   ├── MainWindow/        # TASGui：主界面、概览页、新建对话框、占位页
│   ├── Result/            # TASResult：结果分析/文件读写/结果页（成员6）
│   ├── App/               # TASApp：main + FastCAE FITKApplication 适配 + TASModuleInstaller
│   ├── Tests/             # Core/Gui/Result/Model/Load/Quality/Solver 测试与 TASFakeRadioss
│   ├── Model/             # TASModel：模型导入、二维显示、节点/杆件管理（成员2）
│   ├── Parameter/         # TASParameter/独立 TASMember3 材料与截面编辑器（成员3，B-04 已接入主界面）
│   ├── Load/              # TASLoad：节点荷载、工况与支座约束（成员4）
│   └── Solver/            # TASSolver：输入生成、校验、进程调用、结果解析、求解页面（成员5）
├── Models/
│   ├── sample_three_bar_truss.tasproj
│   ├── sample_three_bar_truss_solved.tasproj
│   ├── sample_three_bar_truss_result.tasres
│   ├── truss_simple.tasproj / truss_simple.tasmodel.csv / truss_simple.msh
│   ├── truss_cantilever.tasmodel.csv
│   └── README.md
├── scripts/               # build / run_dev / deploy（.ps1 + .cmd）
├── Documents/
│   ├── 01_需求分析.md
│   ├── 02_待办流程清单.md
│   ├── 03_总体设计说明书.md
│   ├── 06_输入校验与日志基础设计.md
│   ├── Defects/           # 团队缺陷清单
│   ├── Quality/           # 质量改进报告模板
│   ├── 04_模型管理模块设计与使用说明.md
│   ├── 05_荷载与约束模块设计与使用说明.md
│   ├── Images/            # 主界面、结果模块与求解页面截图
│   ├── Tests/             # 成员2/4/5/6测试记录、成员7测试计划
│   ├── References/
│   ├── Reviews/
│   └── Meetings/
├── DevelopmentRecord/     # 成员1/2/4/5/6/7工作记录与测试证据
├── TestCases/
│   └── Solver/            # 成员5标准算例输入、结果与说明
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

- 已求解示例（含理论解）：`Models\sample_three_bar_truss_solved.tasproj`；
- 结果文件示例（导入/显示演示）：`Models\sample_three_bar_truss_result.tasres`；
- 或直接运行 `build\bin\Release\TASApp.exe`（FastCAE 模式需要 Qt `bin` 目录在 `PATH` 中）；
- 也支持命令行传入 `.tasproj` 工程文件；
- 纯 Qt 启动模式可用 `TAS_START_PAGE=result` 直接打开结果页；FastCAE 模式当前需在主窗口中手动切换页面（该环境变量目前仅在独立 Qt 启动分支处理）。

### 求解器配置

- 在“求解设置”页填写 Starter（`starter_win64.exe`）和 Engine（`engine_win64.exe`）路径；留空时可从 `OPENRADIOSS_PATH`、`OPENCOURANT_PATH`、`FASTCAE_ROOT` 或 `PATH` 自动探测；
- 默认分析方式为显式动力松弛（`/DYREL`），自动估算阻尼周期；若求解器带 MUMPS，可选择隐式线性静力；
- 支持 `m-N-Pa`（`kg/m/s`）与 `mm-N-MPa`（`Mg/mm/s`）；密度留空或为 0 时使用对应单位体系的默认钢材密度；
- 每次求解会在工作目录生成 `Runname_0000.rad`、`Runname_0001.rad`、`.sty`、`solver_run.log` 和 `.tasres` 结果文件；
- 当前验证使用 OpenCourant 20261011；团队环境可直接指向 `E:\FastCAE\可执行程序\AppRadioss\OpenRadioss\exec` 下的 Starter/Engine。

### 测试

```powershell
$env:PATH = 'C:\Qt\Qt5.14.2\5.14.2\msvc2017_64\bin;' + $env:PATH
ctest --test-dir build -C Release --output-on-failure
```

当前最新验证状态（2026-12-24，完成成员3 B-04 接线后的 FastCAE 模式 Release 构建）：

```text
MaterialTests             Passed
MaterialIntegrationTests  Passed
TASCoreTests              Passed
TASGuiTests               Passed
TASResultTests            Passed
TASModelTests             Passed
TASModelGuiTests          Passed
TASLoadMathTests          Passed
TASLoadTests              Passed
TASLoadGuiTests           Passed
TASSolverTests            Passed
TASQualityTests           Passed
100% tests passed out of 12
```

- `MaterialTests`：成员3材料/截面独立用例，40 项业务用例通过（QTest 42 passed，含成员3 V2.0 后补充回归）；已纳入主工程 CTest；
- `MaterialIntegrationTests`：10 项业务用例通过（QTest 12 passed），覆盖共享工程编辑、外部刷新、泊松比编辑/清空、显式 0 与未设置区分、混合值、旧独立编辑器 ν 文件、越界历史值、非法批改、工程切换和求解输入 E/A/ν 验证；
- `TASCoreTests`：11 个测试方法（QTest 统计 13 passed），含 nu 可选字段、显式 0、旧工程和非法类型回归；
- `TASGuiTests`：4 个测试方法（QTest 统计 6 passed）；本次增加页面切换可见性回归断言；
- `TASResultTests`：QTest 统计 20 passed、0 failed、1 skipped；跳过项为仅在设置 `TAS_SHOT_DIR` 时运行的文档截图用例；成员6的测试记录另含 1 项应用集成冒烟与 V-001 理论解校核；
- `TASModelTests` / `TASModelGuiTests`：成员2记录为 26 个核心测试方法（QTest 统计 28 passed）与 8 个界面/集成方法（QTest 统计 11 passed），覆盖 CSV/Gmsh 导入、非法输入、编辑、保存往返、显示与界面集成；
- `TASLoadMathTests`：独立 C++ 数学检查（极坐标换算、合法性、刚体约束）；
- `TASLoadTests`：8 个 QTest 方法，覆盖荷载/工况/支座增删改、约束检查、v1/v2 持久化迁移与非法工况元数据；
- `TASLoadGuiTests`：1 个 GUI 测试方法，覆盖 LoadPage/BoundaryPage 操作与状态刷新；
- `TASSolverTests`：成员7集成记录默认 17 passed、2 skipped；公共 `nu` 接入后 `/MAT/LAW1` 按 `(E,nu)` 分组、缺省 0.3 兼容旧工程；成员1用本机 OpenRadioss 实跑 `realSolverIfAvailable`，**3 passed、0 failed**（含 init/cleanup），m-N-Pa 与 mm-N-MPa 两套算例均通过并写出 `SOLVER_RUN_OK` 结构化日志；
- `TASQualityTests`：21 个功能测试方法（QTest 统计 23 passed），成员1在合并 PR #7 后的 FastCAE/MSVC 环境复验通过；
- 成员1的 12/12 为完成 B-04 与公共 `nu` 支持后、FastCAE 模式 Release 构建中的实际执行结果；成员3于同日 V2.0 后补充 7 个 nu 边界与旧工程回归方法，在纯 Qt Release（MSVC 19.44 + Qt 5.15.2，`TAS_ENABLE_FASTCAE=OFF`）重新构建并全量复测 **12/12**：`MaterialTests` 42 passed、`MaterialIntegrationTests` 12 passed、`TASCoreTests` 13 passed，日志见 `DevelopmentRecord/TestLogs/member3_nu_regression_*.log`。成员2/4/6/7的模块级记录与成员5的纯 Qt 记录见对应文档。

### 成员7基础库验证（历史记录：2026-12-23，纯 Qt Release）

在包含 `TASQuality` 的成员7分支独立重建并执行：

```text
TASCoreTests / TASGuiTests / TASResultTests / TASModelTests / TASModelGuiTests
TASLoadMathTests / TASLoadTests / TASLoadGuiTests / TASQualityTests
100% tests passed, 0 tests failed out of 9
```

- `TASQualityTests`：19 个功能测试方法，QTest 统计 `21 passed、0 failed、0 skipped`；
- 覆盖合法/非法节点杆件、`E/A`、荷载/工况、支座、求解器/路径、刚体不足、内部机构、未约束连通分量、错误格式和日志落盘；
- 本次未重新执行 FastCAE/MSVC 模式；该模式需在完整 MSVC/Qt MSVC/FastCAE 开发环境中复验。

### 成员5求解模块合并验证（历史记录：2026-12-24，纯 Qt Release）

合并 `main` 的成员2/4/7与成员5求解模块后，重新配置并构建，执行全部 10 个测试目标：

```text
TASCoreTests / TASGuiTests / TASResultTests / TASModelTests / TASModelGuiTests
TASLoadMathTests / TASLoadTests / TASLoadGuiTests / TASSolverTests / TASQualityTests
100% tests passed, 0 tests failed out of 10
```

- `TASSolverTests`：16 passed、0 failed、2 skipped；设置 `TAS_OPENRADIOSS_STARTER` / `TAS_OPENRADIOSS_ENGINE` 后，m-N-Pa 与 mm-N-MPa 真实求解器用例均通过；
- 本次为纯 Qt 模式（Qt 5.15.17 MinGW）合并验证；FastCAE/MSVC 模式的 10/10 复验已在 2026-12-24 由成员1完成（见上文最新验证状态）；
- 合并后 `TASModuleInstaller` 同时注册模型、荷载、约束、求解、结果页面，原成员2/4页面与成员5求解页可共存。

### 成员7求解集成验证（2026-12-24，纯 Qt Release）

将统一校验/结构化日志接入求解流程后，从空目录重建 95 个步骤：

- `TASQualityTests`：21 个功能方法，QTest `23 passed、0 failed`；
- `TASSolverTests`：默认环境 `17 passed、2 skipped`；新增机构阻断与 `SOLVER_RUN_OK` 日志断言；
- 设置当前电脑 `E:\FastCAE\可执行程序\AppRadioss\OpenRadioss` 的 Starter/Engine 后，真实求解器用例 `3 passed、0 failed、0 skipped`，m-N-Pa 与 mm-N-MPa 两套均完成；
- 真实工作目录生成 `tas-20261224.log`，含 `level=info`、`code=SOLVER_RUN_OK`、`exitCode=0`、完整命令、耗时和求解输出；
- 原始日志见 `DevelopmentRecord/TestLogs/TASQualityTests_integration.log`、`TASSolverTests_quality_integration.log`、`TASSolverTests_real_solver_quality_integration.log`。

### 部署

```powershell
scripts\deploy.cmd
```

输出到 `dist\TAS\`（不提交到 Git）。脚本复制 FastCAE DLL、运行 `windeployqt` 并补充 `Qt5Network.dll`；成员1此前已验证 `dist\TAS\TASApp.exe` 在未设置 Qt `PATH` 的最小环境中启动。完成 B-04 接线后，本地 `build` 目录已重新构建并通过 12/12 测试；如需生成包含最新模块与文档格式的最新部署包，重新执行 `scripts\deploy.cmd` 即可。

## 模块接入约定

- 所有模块注册集中在 `SourceCode/App/TASModuleInstaller.cpp` 的 `installModulePages()` 中；已完成的模型、材料/截面、节点荷载、支座约束、求解、结果页均在此注册，后续成员在该函数中补一行注册即可；
- 模型模块的参考实现与接口见 `SourceCode/Model/`、`Documents/04_模型管理模块设计与使用说明.md`；
- 荷载/约束模块的参考实现与接口见 `SourceCode/Load/`、`Documents/05_荷载与约束模块设计与使用说明.md`；
- 求解模块的参考实现与接口见 `SourceCode/Solver/`、`Documents/03_总体设计说明书.md` §6；
- 页面仍可通过 `TAS::MainWindow::registerModulePage(key, page)` 替换占位页；
- 模块键：`model`、`material`、`load`、`constraint`、`solver`、`result`；
- 数据访问：`window->projectManager()`；修改 `mutableProject()` 后必须调用 `markModified()`；
- `TASProject` 当前格式版本为 v2（兼容读取 v1；仅默认工况时仍写 v1，多工况/自定义工况名写 v2）；新增字段请同步更新序列化、测试和设计说明书；
- 求解器路径等使用 `SolverSettings`，不要硬编码个人电脑路径；
- 结果模块的参考实现与接口见 `SourceCode/Result/`、`Documents/03_总体设计说明书.md` §6.4；
- 详细接口和分工见 [总体设计说明书](Documents/03_总体设计说明书.md)。

## Git 协作

- 远程仓库：`https://github.com/chuyu2356/Engineer-Software-Work.git`（默认分支 `main`）；
- 当前状态：`main` 已包含成员6 PR #1、成员2 PR #3、成员3 PR #4/#8、成员7 PR #5/#7、成员5 PR #6及头文件修复；V1.0/V2.0质量闭合分支已提交`v1.0`与`v2.0`标签并推送待PR合入；
- 分支约定：
  - `main`：稳定基线/正式交付；
  - `develop`：日常集成；
  - `feature/<成员>/<主题>`：功能开发；
  - `bugfix/<缺陷编号>-<简述>`：缺陷修复；
- 提交信息示例：`feat(model): ...`、`fix(solver): ...`、`test(result): ...`、`docs(req): ...`；
- 构建产物、Qt 运行时、`dist/` 不提交；大文件使用 Releases/Git LFS 或按老师要求处理；
- 协作状态：团队成员协作者邀请与 `main` 分支保护已完成。

## 当前下一步

1. 评审并合并 V2.0 质量闭合分支，确认远程`main`与`v2.0`标签同步；
2. 联系其他小组完成至少1次真实组间交叉测试并归档；
3. 在目标FastCAE/MSVC构建环境对V2.0复跑12套测试；
4. 准备答辩PPT、演示视频、每位成员个人总结和最终压缩包；
5. 按任务书核对全部交付物并完成最终提交。
