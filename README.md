# 二维桁架结构受力分析软件（TAS）

> 基于 FastCAE 与 OpenRadioss 的二维线弹性桁架建模、求解与结果分析桌面软件。

![版本](https://img.shields.io/badge/version-v2.0.1-blue)
![构建](https://img.shields.io/badge/build-passing-brightgreen)
![测试](https://img.shields.io/badge/CTest-12%2F12-brightgreen)
![平台](https://img.shields.io/badge/platform-Windows%20x64-lightgrey)
![C++](https://img.shields.io/badge/C%2B%2B-17-00599C)

![TAS 结果查看页面](Documents/Images/成员6_结果展示_变形图.png)

## ✨ 功能特性

- **完整分析流程**：工程管理 → 模型导入/编辑 → 材料与截面 → 荷载与支座 → 输入校验 → OpenRadioss 求解 → 结果查看/导出。
- **模型管理**：支持 TAS 几何 CSV、Gmsh 两节点线单元导入，节点/杆件增删改、二维编号显示和拓扑诊断。
- **材料与截面**：按杆件设置弹性模量 E、截面面积 A 和可选泊松比 ν，支持批量编辑和节点坐标修改。
- **荷载与约束**：多荷载工况、Fx/Fy 或极坐标输入、铰支座/滚动支座预设及刚体约束检查。
- **求解前质量校验**：检查模型、材料、荷载、支座和求解器配置；按连通分量检查有效刚度矩阵秩，定位约束不足和内部机构。
- **OpenRadioss 求解**：自动生成 `/TRUSS` Starter/Engine 输入卡，调用 Starter/Engine，解析 `.sty` 位移并计算杆件轴力。
- **结果后处理**：结果摘要、变形图、节点位移表、杆件轴力表，支持 `.tasres` 与 CSV 导入/导出。
- **可移植工程文件**：`.tasproj` 使用 JSON 格式，当前格式版本 v2，兼容读取 v1；无 `nu` 字段的旧工程可正常打开。
- **FastCAE 集成**：可使用 FastCAE `FITKApplication` 启动，也支持纯 Qt 开发模式。

## 🚀 快速开始

### 环境要求

- Windows 10/11 x64
- Git（获取仓库）
- Visual Studio 2022（MSVC，Desktop C++）
- Qt 5.14.2 MSVC2017 64-bit
- CMake ≥ 3.16
- FastCAE APPRadioss（默认 FastCAE 模式需要）
- OpenRadioss Starter/Engine（求解时需要）

### 获取与构建

```powershell
git clone https://github.com/chuyu2356/Engineer-Software-Work.git
cd Engineer-Software-Work
scripts\build.cmd
```

构建脚本默认探测 `..\FITK_Apps\APPRadioss`（适用于本机 `E:\FastCAE\TrussAnalysisSystem` 工作区布局）。如果 FastCAE 位于其他位置，请显式指定：

```powershell
scripts\build.cmd -FastCAERoot E:\FastCAE\FITK_Apps\APPRadioss
```

仅构建纯 Qt 开发模式：

```powershell
scripts\build.cmd -NoFastCAE
```

### 运行示例工程

```powershell
scripts\run_dev.cmd -ProjectFile Models\sample_three_bar_truss.tasproj
```

也可以先部署，再直接运行独立可执行文件：

```powershell
scripts\deploy.cmd
dist\TAS\TASApp.exe Models\sample_three_bar_truss.tasproj
```

示例工程：

| 文件 | 用途 |
|---|---|
| `Models/sample_three_bar_truss.tasproj` | 三杆三角桁架示例 |
| `Models/sample_three_bar_truss_solved.tasproj` | 已求解示例 |
| `Models/sample_three_bar_truss_result.tasres` | 结果文件导入示例 |
| `Models/truss_simple.tasproj` | 模型管理示例 |

## 📖 使用流程

1. **新建/打开工程**：在菜单栏选择新建工程，或打开已有 `.tasproj` 文件。
2. **模型管理**：导入或编辑节点和杆件，确认拓扑和几何尺寸。
3. **材料与截面**：设置各杆件的 E、A（可选 ν），必要时修改节点坐标。
4. **荷载与支座**：创建/切换荷载工况，添加节点荷载和支座约束。
5. **求解设置**：选择 Starter/Engine，确认分析方式，点击“输入检查”。
6. **开始求解**：输入检查通过后运行 OpenRadioss Starter/Engine。
7. **查看结果**：在结果页查看变形图、节点位移和杆件轴力，并导出 `.tasres`/CSV。

## 📚 文档

| 文档 | 内容 |
|---|---|
| [需求分析与设计说明书](Documents/01_需求分析与设计说明书.md) | 项目目标、需求、总体设计、验证结果和关联文档 |
| [模型管理设计与使用说明](Documents/04_模型管理模块设计与使用说明.md) | 导入格式、编辑规则和模块接口 |
| [荷载与约束设计与使用说明](Documents/05_荷载与约束模块设计与使用说明.md) | 多工况、荷载、支座和格式 v2 |
| [输入校验与日志设计](Documents/06_输入校验与日志基础设计.md) | 校验问题码、错误转换和日志契约 |
| [标准算例说明](TestCases/Solver/standard_three_bar_truss/README.md) | 三杆桁架理论解、OpenRadioss 结果和对比方法 |
| [V1.0 发布说明](Version_V1.0/README.md) | V1.0 范围、验证基线和已知问题 |
| [V2.0 最终发布说明](Version_V2.0/README.md) | `v2.0`初始版本、`v2.0.1`最终维护标签、发布后修复和最终回归 |
| [组间交叉测试记录](Documents/Tests/组间交叉测试记录.md) | 4组测试，覆盖重建、自动测试、应用启动、真实求解和数值复核 |
| [软件评审报告](Documents/Reviews/02_软件评审报告.md) | 评审目的、对象、参加角色、检查项、R-001～R-006问题整改与最终结论 |
| [软件测试报告](Documents/Tests/03_软件测试报告.md) | V2.0.1测试范围、环境、T-001～T-024用例、工程计算、交叉测试与缺陷统计 |
| [软件质量改进报告](Documents/Quality/04_软件质量改进报告.md) | V1.0→V2.0.1问题原因、改进过程、回归结果和质量指标对比 |

## 📄 许可证

本仓库为课程设计项目，未单独声明开源许可证；使用的 FastCAE、OpenRadioss、Qt 等第三方组件遵循各自许可证。
