# 个人版股票量化交易系统（#coworking-app）

## 当前状态

**需求终稿 v1.2 已完成**（经多 Agent 讨论），等孟军回答 12 个问题后冻结。P0 骨架不受这些问题影响，可以先开工。

## 先看这两份

| 文件 | 内容 |
|---|---|
| [03-requirements-spec-v1.2.md](03-requirements-spec-v1.2.md) | **需求规格书终稿 v1.2**：149 条编号需求，每条带验收标准、阶段、测试编号；含跨模块规则、订单状态表、92 个极端场景、测试数据集、项目结构与阶段划分 |
| [04-questions-for-mengjun.md](04-questions-for-mengjun.md) | **需要孟军拍板的 12 个问题**，每题有选项、推荐项和不回答时的默认处理 |

## 讨论过程

| 轮次 | 文件 | 角色 | 内容 |
|---|---|---|---|
| 第一轮 | [discussion/r1-agent2-logic-review.md](discussion/r1-agent2-logic-review.md) | Agent2 需求逻辑 | 50 条意见（L-01..50），原始需求 69 个要点逐条对照 |
| 第一轮 | [discussion/r1-agent3-engineering-review.md](discussion/r1-agent3-engineering-review.md) | Agent3 生产工程 | 38 条意见（E-01..38），IBKR 行为附官方文档链接 |
| 第一轮 | [discussion/r1-agent45-test-review.md](discussion/r1-agent45-test-review.md) | Agent4/5 测试 | 90 条意见（TR-01..90），含 22 条需求缺口 |
| 第二轮 | [discussion/r2-agent1-decisions.md](discussion/r2-agent1-decisions.md) | Agent1 协调 | 三方共识 33 项、分歧 25 项、178 条意见逐条裁决 |

第一轮三个 Agent 各自独立审查，互相看不到对方意见；第二轮 Agent1 读完三份意见后裁决并写出 v1.2。

## 早期文档（已被 v1.2 取代，保留备查）

| 文件 | 内容 |
|---|---|
| [00-original-request.md](00-original-request.md) | 孟军原始需求 |
| [01-requirements-clarification-v1.0.md](01-requirements-clarification-v1.0.md) | 需求澄清与决策 v1.0 |
| [01b-design-review-v0.4.md](01b-design-review-v0.4.md) | 对 v0.4 框架设计的评审 |
| [02-requirements-spec-v1.1.md](02-requirements-spec-v1.1.md) | 编号版规格书 v1.1（单人整理，未经讨论） |

最终交付的用户手册、开发文档、维护文档会在代码与测试完成后放在本目录。
