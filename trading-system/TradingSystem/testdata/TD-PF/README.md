# TD-PF-01..nn —— 组合样本与手工预期计划（JSON）

- 编号 / 版本：TD-PF v1（16 个样本；TD-PF-07 为 v2，v1 骨架保留不改，TST-07"只增加新版本"）
- 来源：手工编写（§6.3）。**Agent4 已手算（2026-11-29）**，每个样本的 `calculation` 字段写出计算过程摘要，`reviewed_by = "Agent4"`；
  **仍需第二人复核**（§6.3"手工编写 + 第二人复核"）：复核人请在 `second_review` 填 `{"by": "<姓名>", "date": "YYYY-MM-DD"}`。
  复核前这些样本可以驱动开发（测试红 → 绿），但 P0 退出前必须完成复核。
  Agent4 另用一个一次性的精确分数计算器（不在仓库中、与被测代码无关）核对了全部手算结果的算术。
- 算法依据：规格书 PF-10 ①–⑧ + 06-p0-clarifications Q-03/04/05/07/10/16/17/27（比较规则 Q-27 **已确认**：金额 / 价格 / 股数比 10⁻⁴，比例比 10⁻⁶）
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
| TD-PF-15 | 计划阶段现金不足（Q-17 算例） | PF-10⑧ CASH_INSUFFICIENT、PF-05.AC3（CASH 0 → 500） |
| TD-PF-16 | CASH 低于缓冲，从同类按权重扣（Q-04 算例 2） | PF-05.AC3 |

### 现有文件

| 文件 | 场景要点 | 关键结论 |
|---|---|---|
| `td-pf-01-regular.json` | 6 个成员轻度偏离 | 卖 SPY 5、买 QQQ 3 / TSLA 5 / TLT 10；NVDA 差 1 股 = 150 < 200 → BELOW_MIN_TRADE |
| `td-pf-02-one-share.json` | SPY 只有 1 股 | 买 79 股 |
| `td-pf-03-high-price-brka.json` | BRK.A @700,000、NAV 2,000,000 | 买 1 股；A、C 偏离 5pp → INTEGER_SHARES（Q-27⑥ 兜底）；最小交易额 4,000、缓冲 10,000 |
| `td-pf-04-zero-cash-with-fees.json` | 现金 0、手续费每单 1.00 | 先卖 TSLA、TLT，再买 SPY；CASH 计划后 14,997 |
| `td-pf-05-empty-class.json` | B 类两个标的都无持仓 | 买 TSLA 40、NVDA 120 |
| `td-pf-06-core-insufficient.json` | Core 20.5 股、Core 目标 0 | 卖 20（ceil 21 > 20）→ CORE_INSUFFICIENT |
| `td-pf-07-core-target-negative.v2.json` | EX-PF-06 | TSLA 不下单（LAYER_OVERWEIGHT）、NVDA core_target_final 15,000 |
| `td-pf-08-all-classes-up.json` | 三类同涨后各在目标 | 计划为空 |
| `td-pf-09-target-0-0-100.json` | Target 0/0/100（Q-03） | 卖 SPY 50、TSLA 10（小数 0.5 留 Core）；B unreachable |
| `td-pf-10-fractional-shares.json` | 10.5432 股（EX-PF-15） | 卖 10，剩 0.5432 |
| `td-pf-11-frozen-symbol.json` | TSLA 止损冻结、现金占位 | 有效目标 40/18/42（input.effective_target）；TSLA FROZEN_SYMBOL |
| `td-pf-12-swing-sold-layer-cash.json` | EX-PF-01 | B 仍 30,000，计划为空；含 expected.valuation |
| `td-pf-13-intraday-quota-sold.json` | EX-PF-02 | 需 IR-03（未结算日内现金字段），测试暂 SKIP |
| `td-pf-14-net-liq-deviation.json` | 本地 100,600 vs 券商 100,000 | NET_LIQ_DEVIATION |
| `td-pf-15-cash-insufficient.json` | Q-17 算例 | 买 SPY 1 股不缩减，CASH_INSUFFICIENT |
| `td-pf-16-cash-buffer-raise.json` | Q-04 算例 2 | TLT 17,878.7879、GOVT 11,621.2121、CASH 500 |
| `td-pf-07-core-target-negative.json` | v1 骨架（Agent3） | 保留不改；测试使用 v2 |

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

### v1 新增字段（Agent4）

| 位置 | 字段 | 说明 |
|---|---|---|
| 顶层 | `calculation` | 手算过程摘要（字符串数组） |
| 顶层 | `second_review` | 第二人复核记录，复核前为 null |
| 顶层 | `needs_interface_change` | 该样本依赖的接口变更请求（如 TD-PF-13 → IR-03），测试据此 SKIP |
| `input` | `effective_target` | 可选：手算的有效目标 `{class_share: {A: "0.4", …}, weights: {A: [{member, weight: "1"}], …}}`；缺省 = Target 整数 / 100 |
| `input.positions[]` | `intraday_unsettled_cash` | 可选：盘中日内买卖产生、收盘前未结算的现金差额（IR-03） |
| `expected` | `valuation` | 可选：`ValuePortfolio` 的预期（class_value、class_total、free_cash、actual） |
| `expected.plan.members[]` | `note_nonempty` | 只比较说明是否非空（说明文字不比较，§9 "不断言消息文本"） |
| `expected.plan.items[]` | `class` | 条目所属类别 |

CASH 成员只比较 `member_target`、`planned_shares`、`reasons`、`note_nonempty`（core_target_* 对 CASH 无定义，不写即不比较）。

### 读取规则（`tests/support/TdPf.cpp`，不调用被测函数构造输入）

- 价格：`market_open` 且未过期 → `last`（LastTrade）；`stale` → `last_valid`，`usableForTriggers/Orders = false`；休市 → `last_close`，两者 false。
- 有效目标：有 `input.effective_target` 用它，否则 = Target 整数百分比 / 100（无冻结）。
- 手续费：`FakeFeeEstimator(per_order, per_share)`。

### 比较规则（PF-10.AC1"完全相等"）——**已确认（06-p0-clarifications Q-27）**

- 金额、价格、股数比较**全部 10⁻⁴ 精度**（raw 相等），比例比到 10⁻⁶。
- `items`、`members` 的顺序参与比较（先卖后买，同向按 A → B → C 成员顺序）；`reasons` 按 `PlanReason` 枚举声明顺序比较。
- 计划后预计市值、预计偏离、成员与类别原因代码的算法见 Q-27 ③–⑥。
- 字段缺失 = 不比较该字段；PF-10.AC1 的正式样本写全 `items`、`classes` 与 `members`。
