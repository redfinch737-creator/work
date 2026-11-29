# TD-PF-01..nn —— 组合样本与手工预期计划（JSON）

- 来源：手工编写 + **第二人复核**（§6.3）；每个文件的 `reviewed_by` 为空时视为草稿，不得作为通过依据
- 用途：PF-03..12、PF-17..21、RSK-04、RSK-11、RSK-12；**P0 重点：PF-10.AC1（每个样本的计划与预期 JSON 完全相等）**、PF-07、PF-08、EX-PF-01/02/06/07/13/15
- 被测接口：`ts::ValuePortfolio`（Valuation.h）、`ts::ComputeEffectiveTarget`（EffectiveTarget.h）、`ts::RebalancePlanner::Compute`（RebalancePlanner.h）
- 一个样本一个文件：`td-pf-NN-<英文短名>.json`

## 必须覆盖的样本（§6.3，编号建议）

| 编号 | 场景 | 关联 |
|---|---|---|
| TD-PF-01 | 常规（三类都有持仓、轻度偏离） | PF-10.AC1 |
| TD-PF-02 | 1 股持仓 | EX-PF-13 |
| TD-PF-03 | 高价股（BRK.A） | EX-PF-13 |
| TD-PF-04 | 现金为 0 | EX-PF-13 |
| TD-PF-05 | 某类为空 | EX-PF-13 |
| TD-PF-06 | Core 不够卖 | PF-10⑧ CORE_INSUFFICIENT |
| TD-PF-07 | Core 目标为负 | EX-PF-06、PF-10.AC2 |
| TD-PF-08 | 三类同涨同跌 | EX-PF-07（计划为空） |
| TD-PF-09 | Target 0/0/100 | EX-NM-04、PF-03 |
| TD-PF-10 | 含小数股（10.5432 股） | EX-PF-15 |
| TD-PF-11 | 含止损冻结标的 | RSK-12、PF-10⑧ FROZEN_SYMBOL |
| TD-PF-12 | 波段卖出后（层现金） | EX-PF-01 |
| TD-PF-13 | 日内额度与盘中卖出 | EX-PF-02 |
| TD-PF-14 | 净值偏差 0.6% | PF-08.AC4（期望 error = NET_LIQ_DEVIATION） |

## 文件结构

```jsonc
{
  "id": "TD-PF-07",
  "version": 1,
  "title": "Core 目标为负（EX-PF-06）",
  "source": "manual",
  "reviewed_by": null,                       // 第二人复核后填姓名与日期
  "covers": { "req": ["PF-10.AC2"], "ex": ["EX-PF-06"] },

  "input": {
    "as_of_utc": "2026-03-09T15:00:00Z",
    "market_open": true,
    "account_cash": "10000",                 // 账户现金（含未结算、含全部层现金），十进制字符串（美元）
    "pending_buy_reservation": "0",
    "borrowed": "0",
    "broker_net_liquidation": "100000",      // PF-08⑤ 核对用
    "target": {
      "version": 1,
      "abc": { "A": 40, "B": 30, "C": 30 },  // 整数百分比
      "weights": {                            // 类内整数权重，顺序 = 列表顺序（PF-05 余数相同按列表顺序）
        "A": [ { "member": 900000101, "percent": 100 } ],
        "B": [ { "member": 900000102, "percent": 40 }, { "member": 900000103, "percent": 60 } ],
        "C": [ { "member": "CASH", "percent": 100 } ]
      }
    },
    "frozen": [],                             // 止损冻结标的 conId
    "frozen_allocation": "cash_placeholder",  // 或 "redistribute_in_class"
    "positions": [
      { "con_id": 900000102, "symbol": "TSLA*", "class": "B",
        "core": "0", "swing": "30", "intraday": "20", "intraday_quota": "20",
        "swing_cash": "0", "intraday_cash": "0",
        "stop_anchor": null, "swing_entry": "300", "broker_avg_cost": null }
    ],
    "quotes": {                               // 每个持仓标的的行情（→ ts::QuoteState → ResolveCurrentPrice）
      "900000102": { "last": "300", "bid": null, "ask": null, "last_close": "298", "last_valid": "300",
                     "status": "realtime", "stale": false }
    },
    "fees": { "per_order": "0", "per_share": "0" },  // FakeFeeEstimator 参数（真实费率模型待澄清 Q-18）
    "config_overrides": {}                    // 与 ConfigFields() 同名的键，覆盖 §4.6 默认值
  },

  "expected": {
    "result": "ok",                           // 或 { "error": "NET_LIQ_DEVIATION" }（ErrorCode 的 ToString 名）
    "plan": {
      "is_empty": false,
      "min_trade_amount": "200", "cash_buffer": "500", "total_estimated_fee": "0",
      "items": [                              // 先卖后买；sequence 从 1
        { "sequence": 1, "con_id": 900000101, "side": "BUY", "shares": 10,
          "reference_price": "400", "estimated_amount": "4000", "estimated_fee": "0" }
      ],
      "classes": {
        "A": { "target_value": "40000", "current_value": "...", "projected_value": "...",
               "projected_deviation_pp": "0.000000", "reasons": [], "unreachable": false }
      },
      "members": [                            // 与 ts::MemberPlanDetail 逐字段对应
        { "member": 900000102, "class": "B", "member_target": "12000", "non_core_value": "15000",
          "core_target_raw": "-3000", "core_target_final": "0", "current_core": "0",
          "planned_shares": 0, "reasons": [], "note": "" }
      ]
    }
  }
}
```

### 比较规则（PF-10.AC1"完全相等"）

- 金额、价格、股数比较**全部 10⁻⁴ 精度**（不是只比到分），比例比到 10⁻⁶ —— 是否这样要求见待澄清 Q-27。
- `items`、`members` 的顺序参与比较；`reasons` 按 `PlanReason` 枚举声明顺序排序后比较。
- 字段缺失 = 不比较该字段（便于只断言关心的部分）；但 PF-10.AC1 的正式样本必须写全 `items` 与 `classes`。
