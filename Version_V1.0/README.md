# TAS V1.0 发布基线

| 项目 | 内容 |
|---|---|
| 版本 | V1.0 |
| Git 标签 | `v1.0` |
| 基线提交 | `c943906` |
| 日期 | 2026-12-24 |

## 功能范围

- 工程管理、主界面与 FastCAE FITKApplication 集成；
- 模型 CSV/Gmsh 导入、二维显示与几何编辑；
- 材料/截面 E/A、可选泊松比 `nu`、节点坐标编辑；
- 多工况节点荷载、极坐标输入、支座约束与刚体检查；
- OpenRadioss/OpenCourant Starter/Engine 输入生成、调用、`.sty` 解析与 `.tasres` 回填；
- 结果统计、变形图、位移/轴力表、CSV/`.tasres` 导入导出；
- 统一输入校验、结构秩/机构检查、错误转换与 JSON Lines 日志。

## 验证基线

- 空目录构建 108 步，0 error，6 条低严重度 Qt 弃用警告（BUG-QUALITY-002）；
- CTest 12/12 passed；
- 真实 OpenRadioss m-N-Pa 与 mm-N-MPa 三杆桁架求解通过，最大相对误差约 0.012%；
- 详见 `Documents/Tests/TAS_V1.0_正式测试报告.md`。

## 已知问题

1. BUG-QUALITY-002：6 条 Qt 弃用 API 编译警告，进入 V2.0 修复；
2. 后续已由外部小组测试成员委托完成组间交叉测试（基于当前主线`f69affa`），身份和双方签名待本人补填；
3. 本发布基线由纯 Qt Release 独立复验；团队文档另记录 FastCAE/MSVC 12/12。

V2.0 将在不改变功能契约的前提下清理警告并完成回归与质量改进对比。
