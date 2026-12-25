# TAS V2.0 正式测试与回归报告

| 项目 | 内容 |
|---|---|
| 报告编号 | TAS-TEST-REPORT-V2.0 |
| 被测版本 | TAS V2.0 |
| V1.0 基线 | `c943906` / `v1.0` |
| V2.0 修复提交 | `f87f559`（`fix(model): 清理 Qt 已弃用拆分接口`） |
| 最终维护标签 | `v2.0.1`（代码基线 `main@11d2928`） |
| 测试日期 | 2026-12-24 |
| 执行/记录 | 成员7（Codex 辅助构建、自动测试、真实求解器回归） |

## 1. 变更范围

V2.0 不改变功能和数据契约，只处理 V1.0 代码/集成评审发现的 `BUG-QUALITY-002`：

- `ModelImporter.cpp` 三处 `QString::SkipEmptyParts` 改为 `Qt::SkipEmptyParts`；
- 三处旧拆分调用均改用 Qt 5.14+ 的新行为枚举，消除 6 条弃用警告；
- 重新执行全量构建、12 套测试、真实 OpenRadioss 两单位回归和 T24。

## 2. 构建结果

| 指标 | V1.0 | V2.0 |
|---|---:|---:|
| 从空目录构建步骤 | 108 | 108 |
| 编译错误 | 0 | 0 |
| 编译警告 | 6 | **0** |
| CTest 通过 | 12/12 | **12/12** |
| 真实求解器用例 | 3/3 | **3/3** |

V2.0 环境同 V1.0：Windows 11 x64、GCC 16.2 UCRT64、Qt 5.15.19、CMake 4.4.4、Ninja、Release、纯 Qt。

原始证据：

- `DevelopmentRecord/TestLogs/V2.0_build_summary.log`
- `DevelopmentRecord/TestLogs/V2.0_ctest.log`
- `DevelopmentRecord/TestLogs/V2.0_real_solver.log`

## 3. T24 回归结果

T24 对 V2.0 修改影响的模型导入、GUI 和全量工程执行回归：

| 受影响集合 | V2.0 结果 | 说明 |
|---|---|---|
| MaterialTests / MaterialIntegrationTests | 通过 | 材料与公共 `nu` 未受 V2 修改影响 |
| TASCoreTests / TASGuiTests | 通过 | 工程读写和页面注册无回归 |
| TASModelTests / TASModelGuiTests | 通过 | Gmsh/CSV 拆分行为与原先一致，非法输入仍被拒绝 |
| TASLoad*Tests | 通过 | 荷载/约束无回归 |
| TASSolverTests | 通过 | 伪求解器全流程与真实两单位求解均通过 |
| TASQualityTests | 通过 | 校验/日志/机构阻断无回归 |

真实 OpenRadioss：

```text
m-N-Pa: node2.ux=6.66739e-05, node3.ux=3.33373e-05, node3.uy=-0.152422e-03
mm-N-MPa: node2.ux=0.0666739, node3.ux=0.0333373, node3.uy=-0.152422
Totals: 3 passed, 0 failed, 0 skipped
```

与 V1.0 软件值一致，无行为回归。

## 4. 结论

- `BUG-QUALITY-002` 修复验证通过并关闭；
- T24 回归通过；
- V2.0 达到“不改变功能、消除 V1.0 已发现低严重度警告并全量回归”的退出准则；
4组完成的[组间交叉测试](组间交叉测试记录.md)对当前主线复核通过。

**结论：TAS V2.0 测试与回归通过，可发布为 `v2.0`；4组交叉测试记录已归档。**

## 5. V2.0.1 最终维护回归

`v2.0` 标签之后主线又合入空荷载工况保护、OpenRadioss 子进程独立 `TEMP/TMP`、测试和文档改动。为让最终交付标签覆盖这些提交，保留旧 `v2.0` 不变，在当前 `main@11d2928` 上执行最终回归并发布 `v2.0.1`：

| 指标 | 最终回归结果 |
|---|---:|
| 从空目录构建步骤 | 108 |
| 编译错误 | 0 |
| 编译警告 | 0 |
| CTest | 12/12 passed |
| 真实 OpenRadioss m-N-Pa/mm-N-MPa | 3 passed、0 failed、0 skipped |
| 最大理论误差 | 约 0.012% |

原始证据：

- `DevelopmentRecord/TestLogs/V2.0.1_final_build_summary.log`
- `DevelopmentRecord/TestLogs/V2.0.1_final_ctest.log`
- `DevelopmentRecord/TestLogs/V2.0.1_final_real_solver.log`

**最终结论：`v2.0.1` 作为 V2 最终维护标签，测试与真实求解回归通过。**
