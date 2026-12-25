# TAS V2.0 最终发布说明

| 项目 | 内容 |
|---|---|
| 版本 | V2.0（初始版与最终维护版） |
| 初始标签 | `v2.0`，提交 `5409743` |
| 最终维护标签 | `v2.0.1` |
| 最终代码基线 | `main@11d2928` |
| V1.0 基线 | `c943906` / `v1.0` |
| 版本序列 | `v1.0` → `v2.0`（警告清理）→ `v2.0.1`（最终维护） |

## V2.0 初始版本

主要修复提交为 `f87f559`：

- `ModelImporter.cpp` 三处改用 `Qt::SkipEmptyParts`，消除 V1.0 的 6 条编译警告；
- 保持模型导入、材料/荷载、求解和结果数据契约不变；
- 空目录构建 108 步、0 warning，CTest 12/12，真实 OpenRadioss 两单位 3/3。

## V2.0.1 最终维护标签

`v2.0` 标签创建后又合入了以下提交，原 `v2.0` 标签保持不动，用新的 `v2.0.1` 标签标记最终交付代码：

- `d5b78d2`：拦截空荷载工况，避免 Starter 崩溃；
- `2ebd913`：为 OpenRadioss 子进程设置独立 `TEMP/TMP`，避免继承不可用系统临时目录导致退出码 43；
- V2.0 后续的测试、四组交叉测试、文档和清理提交。

最终回归（`main@11d2928`）：

- 从空目录构建 108 步，0 error、0 warning；
- CTest 12/12 passed；
- 真实 OpenRadioss m-N-Pa、mm-N-MPa：3 passed、0 failed、0 skipped；
- 最大相对误差保持约 0.012%。

原始证据：

- `DevelopmentRecord/TestLogs/V2.0.1_final_build_summary.log`
- `DevelopmentRecord/TestLogs/V2.0.1_final_ctest.log`
- `DevelopmentRecord/TestLogs/V2.0.1_final_real_solver.log`

## 已知遗留

4组已完成组间交叉测试，记录见 `Documents/Tests/组间交叉测试记录.md`。最终自动回归环境为 Qt 5.15.19 UCRT64/GCC 纯 Qt；目标 FastCAE/MSVC 构建机建议按同一版本再复跑一次。
