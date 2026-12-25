# TAS V1.0 正式测试报告

| 项目 | 内容 |
|---|---|
| 报告编号 | TAS-TEST-REPORT-V1.0 |
| 被测版本 | TAS V1.0 |
| Git 标签 | `v1.0` |
| 提交 | `c943906`（成员3材料接入与公共 `nu` 完成后主线） |
| 测试日期 | 2026-12-24 |
| 执行/记录 | 成员7（Codex 辅助执行自动测试与真实求解器复验） |
| 测试计划 | `Documents/Tests/团队测试计划与用例清单.md` |

## 1. 测试环境

| 项 | 值 |
|---|---|
| 操作系统 | Windows 11 x64 |
| 编译器 | GCC 16.2.0（UCRT64） |
| Qt | 5.15.19 |
| CMake / Ninja | 4.4.4 / 1.13.2 |
| 构建 | Release、`TAS_ENABLE_FASTCAE=OFF` 纯 Qt |
| 求解器 | OpenRadioss 2025-03-18，CommitID `8ab5ac0fc0f9cdaf7683808ff4821640f7943617` |
| 真实求解器路径 | `E:\FastCAE\可执行程序\AppRadioss\OpenRadioss\exec` |

团队文档另记录成员1在 FastCAE/MSVC/Qt 5.14.2 Release 模式下完成 12/12；本报告的执行证据来自上述独立纯 Qt 重建和真实 OpenRadioss 复验。

## 2. 构建与自动化测试结果

- 从空目录完成 **108 个构建步骤**，0 error，6 warning；
- 6 warning 均为 `SourceCode/Model/ModelImporter.cpp` 使用 Qt 已弃用的 `QString::SkipEmptyParts` / 旧 `split` 重载，登记为 `BUG-QUALITY-002`，不阻断 V1.0 功能；
- CTest **12/12 passed**：

| 测试目标 | 结果 | 主要范围 |
|---|---|---|
| MaterialTests | Passed | 材料/截面独立编辑、E/A/泊松比校验、JSON 保留 |
| MaterialIntegrationTests | Passed | 材料页接入主窗口、公共 `nu`、求解输入联动 |
| TASCoreTests | Passed | 工程 v1/v2、`nu` 兼容、ProjectManager |
| TASGuiTests | Passed | 主窗口、模块注册、页面可见性 |
| TASResultTests | Passed | `.tasres`/CSV、结果统计、变形图、异常结果 |
| TASModelTests | Passed | CSV/Gmsh 导入、几何编辑、拓扑检查 |
| TASModelGuiTests | Passed | 模型画布、表格联动、缩放、错误保留 |
| TASLoadMathTests | Passed | 极坐标、荷载合法性、刚体约束 |
| TASLoadTests | Passed | 多工况、荷载/约束编辑、v1/v2 持久化 |
| TASLoadGuiTests | Passed | 荷载/约束页面集成 |
| TASSolverTests | Passed | 输入卡、进程状态、失败注入、`.sty` 解析、结果回填 |
| TASQualityTests | Passed | 统一校验、机构秩、错误转换、JSON Lines 日志 |

原始日志：`DevelopmentRecord/TestLogs/V1.0_ctest.log`；构建警告：`DevelopmentRecord/TestLogs/V1.0_compile_warnings.log`。

## 3. 真实求解器数值回归

在当前电脑真实 OpenRadioss 上执行 `TASSolverTests::realSolverIfAvailable`：

```text
Totals: 3 passed, 0 failed, 0 skipped
```

- m-N-Pa：节点 2 `ux=6.66739e-05 m`，节点 3 `ux=3.33373e-05 m`，`uy=-1.52422e-04 m`；
- mm-N-MPa：节点 2 `ux=0.0666739 mm`，节点 3 `ux=0.0333373 mm`，`uy=-0.152422 mm`；
- 两套单位结果由 `TASSolverTests` 与理论值/成员5 V-002 记录核对通过，最大相对误差约 0.012%；
- 原始日志：`DevelopmentRecord/TestLogs/V1.0_real_solver.log`。

## 4. T01～T24 执行结论

| 用例 | V1.0 结论 | 证据摘要 |
|---|---|---|
| T01～T04 | 通过 | Core/Model/ModelGui 全套通过，工程往返、CSV/Gmsh、非法模型均已覆盖 |
| T05～T06 | 通过 | MaterialTests/MaterialIntegrationTests、公共 `nu` 与 Quality E/A 校验通过 |
| T07～T10 | 通过 | LoadMath/Load/LoadGui 与 Quality 统一校验通过 |
| T11～T14 | 通过 | 缺约束、方形机构、加斜杆恢复、未约束第二连通分量 |
| T15～T16 | 通过 | 求解器配置/分析参数、纯文件名、路径存在性检查 |
| T17 | 通过 | 伪求解器成功/失败/超时/取消及真实两单位求解 |
| T18～T19 | 通过 | Result 全套结果读写/异常测试 |
| T20～T21 | 通过 | JSON Lines 日志、求解摘要、写盘失败保留内存记录 |
| T22 | 通过 | V-001/V-002、真实 OpenRadioss 两单位 |
| T23 | 通过（模块联合证据） | Core/Gui/MaterialIntegration/Solver/Result 全链路接口与页面注册均通过；无单独录屏脚本 |
| T24 | V2.0 执行 | 在 BUG-QUALITY-002 修复与文档整改后进行 V2 回归 |

正式用例 T01～T23 有执行证据；T24 属 V2.0 回归项。V2.0 后续主线由外部小组测试成员委托完成了[组间交叉测试](组间交叉测试记录.md)，测试环境、步骤、结果和待补签名见该记录。

## 5. 缺陷与结论

- `BUG-QUALITY-002`：6 条 Qt 弃用 API 编译警告，严重程度低，计划 V2.0 修复；
- 既有 BUG-RES/QUALITY/GUI 缺陷按缺陷清单状态跟踪；
- V1.0 功能、异常、数值和集成测试通过，可以作为第一版基线。

**结论：V1.0 测试通过并冻结为 `v1.0`；6 条警告进入 V2.0 质量改进。后续组间交叉测试记录已归档，当前主线复核通过。**
