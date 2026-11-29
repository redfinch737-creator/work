# TD-IB-01..nn —— IBKR 回报序列（Fake 券商回放脚本，TST-08、§6.4）

- 编号 / 版本：TD-IB v1（TD-IB-01、TD-IB-27 由 Agent3 编写；TD-IB-28 由 Agent4 于 2026-11-29 补充）
- 来源：P0 **手工编写**；P3a 前用 Paper 录制替换（TST-08④），录制文件入库前账户号替换为 `DU0000000` 等占位值（TST-07）
- 用途：OMS、CON、LOG、RSK-02/09；**P0 需要的**：CON-04.AC2（TD-IB-27）、ARC-08.AC2（TD-IB-28）、TST-08 回放框架自测（TD-IB-01）
- 解析：`tests/fakes/TdIbScript.h`（`ParseTdIbScript`）；回放：`tests/fakes/FakeBroker.h`（`LoadScript` / `StartScript`）
- **错误码与回调顺序以契约测试实测为准**（§6.4）；手工序列中的顺序是按 IBKR 文档推断的，标注 `"source": "manual"`

## 文件

每个序列两个文件：

- `TD-IB-nn-<短名>.jsonl` —— 回调序列，每行一个 JSON 对象：

  | 字段 | 必填 | 说明 |
  |---|---|---|
  | `t_ms` | 是 | 相对时间（毫秒）。默认相对 `StartScript()` 时刻；有 `after` 时相对该请求被调用的时刻 |
  | `after` | 否 | `"<请求名>#<第几次>"`，请求名 ∈ connect / placeOrder / modifyOrder / cancelOrder / reqOpenOrders / reqExecutions / reqPositions / reqCurrentTime，如 `"placeOrder#1"` |
  | `cb` | 是 | 回调名（TWS EWrapper 名）：connectAck、connectionClosed、nextValidId、managedAccounts、orderStatus、openOrder、openOrderEnd、execDetails、execDetailsEnd、commissionReport、position、positionEnd、error、currentTime、marketDataType、tickPrice |
  | `f` | 是 | 字段对象；数值型的价格 / 股数 / 金额写十进制字符串；时间写 UTC ISO-8601 |

  常用字段：`orderStatus {orderId, status, filled, remaining, avgFillPrice, permId, clientId}`；
  `execDetails {execId, orderId, permId, clientId, orderRef, conId, side("BOT"/"SLD"), shares, price, time, account, correctsExecId?}`；
  `error {id, code, message}`；`managedAccounts {accounts: "DU0000001,DU0000002"}`；`nextValidId {orderId}`。

- `TD-IB-nn-<短名>.meta.json` —— 说明（TST-08③）：

  ```json
  { "id": "TD-IB-01", "title": "正常成交", "source": "manual",
    "description": "...", "related": ["OMS-02", "§4.4#1,#5,#10"],
    "expected_final_state": { "orders": [ { "orderId": 1001, "status": "Filled", "filledQty": "10" } ] } }
  ```

## 首批序列编号（§6.4 的 27 项 + P0 补充 1 项）

| 编号 | 序列 | 主要关联 | 最晚 |
|---|---|---|---|
| TD-IB-01 | 正常成交 | §4.4#1/5/10、TST-08 自测 | **P0（已给示例）** |
| TD-IB-02 | 部分成交后撤单 | EX-OD-01、§4.4#9/11/13 | P3a |
| TD-IB-03 | 撤单请求与成交同时到达 | EX-OD-02、§4.4#14/15 | P3a |
| TD-IB-04 | 撤单被拒（已成交） | §4.4#15、RSK-09.AC2 | P3a |
| TD-IB-05 | 重复 execDetails | EX-OD-03、§4.4#27 | P3a |
| TD-IB-06 | 成交更正 | EX-OD-04、§4.4#28 | P3a |
| TD-IB-07 | 券商拒单 | EX-OD-06、§4.4#18 | P3a |
| TD-IB-08 | Inactive | §4.4#18/24 | P3a |
| TD-IB-09 | PendingSubmit 后无回报 | EX-OD-05、§4.4#6–8 | P3a |
| TD-IB-10 | PendingCancel 后无回报 | §4.4#16 | P3a |
| TD-IB-11 | 下单后立即断线 | EX-CN-01、§4.4#21 | P3a |
| TD-IB-12 | 断线期间成交 | EX-CN-02 | P3a |
| TD-IB-13 | 1100 → 1101 | EX-CN-06、CON-02 | P1a |
| TD-IB-14 | 1100 → 1102 | CON-02 | P1a |
| TD-IB-15 | socket 断开后重连 | CON-02 | P1a |
| TD-IB-16 | 限速错误（100、162） | OMS-05、DAT-06 | P1b/P3a |
| TD-IB-17 | clientId 被占用（326） | EX-AD-02 | P1a |
| TD-IB-18 | 端口变更（1300） | CON-02 | P1a |
| TD-IB-19 | 行情类型切换（marketDataType 1/2/3/4） | CON-07 | P1a |
| TD-IB-20 | 无订阅（354） | EX-MD-09 | P1a |
| TD-IB-21 | 竞争会话（10197） | EX-MD-09 | P1a |
| TD-IB-22 | 券商调整限价 | EX-OD-07、§4.4#20 | P3a |
| TD-IB-23 | 保护止损单被触发成交 | §4.2#6 | P3a |
| TD-IB-24 | 止损单与止盈单同时触发（OCA） | EX-RS-02 | P4 |
| TD-IB-25 | GTC 止损单在拆股后被调整或撤销 | EX-RS-08、RT-03 | P3a |
| TD-IB-26 | 外部手工单（不同 clientId）成交 | LOG-02 | P3a |
| TD-IB-27 | managedAccounts 与配置不符 | **CON-04.AC2（P0）** | **P0（已给示例）** |
| TD-IB-28 | nextValidId 小于本地已用最大值（P0 补充，§6.4 未列） | **ARC-08.AC2、EX-AD-03（P0）** | P0（待编写） |
