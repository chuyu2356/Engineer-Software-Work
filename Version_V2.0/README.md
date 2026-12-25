# TAS V2.0 发布说明

| 项目 | 内容 |
|---|---|
| 版本 | V2.0 |
| Git 标签 | `v2.0` |
| V1.0 基线 | `c943906` / `v1.0` |
| 主要修复提交 | `f87f559` |
| 日期 | 2026-12-24 |

## V2.0 改进

- 修复 `BUG-QUALITY-002`：`ModelImporter.cpp` 三处改用 `Qt::SkipEmptyParts`；
- V1.0 的 6 条 Qt 弃用编译警告降为 0；
- 不改变模型导入、材料/荷载、求解和结果数据契约。

## 验证

- 空目录构建 108 步，0 error、0 warning；
- CTest 12/12 passed；
- T24 全量回归通过；
- 真实 OpenRadioss m-N-Pa、mm-N-MPa 3 passed，结果与 V1.0 一致；
- 详见 `Documents/Tests/TAS_V2.0_正式测试报告.md` 和 `Documents/Quality/TAS_V1.0_V2.0_质量改进报告.md`。

## 已知流程遗留

外部小组测试成员已委托完成组间交叉测试，记录见`Documents/Tests/组间交叉测试记录.md`，身份和双方签名待补填；V2.0在目标FastCAE/MSVC构建机建议复跑一次。功能、数值、异常、集成和质量改进闭环已完成。
