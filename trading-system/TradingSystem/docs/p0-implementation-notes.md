# P0 实现说明（Agent3，P0 第 3 步：业务逻辑实现）

> 依据：`03-requirements-spec-v1.2.md`（v1.2.3）、`06-p0-clarifications.md`（第一轮 Q-01..Q-31、第二轮 C-01..C-08、IR-01..IR-07）、头文件 Doxygen 注释。
> 规格书与 06 文件未改动；未 git commit。日期：2026-11-29。
> 本文配合 `docs/p0-worklist.md`（需求索引、本环境无法完成的项）阅读；工作清单 §9 的 Q-xx 已全部由 06 裁决，实现按裁决落地，不再重复。

---

## 1. 完成情况一览

| 项 | 结果 |
|---|---|
| Sha256（TST-07 MANIFEST 校验） | `domain/common/Sha256.cpp`，FIPS 180-4；`Unit_NFR_04.T01` 的 FIPS 180 向量通过 |
| 接口变更 IR-01..IR-04、IR-06 | 按 06 的签名、字段名、配置键与枚举追加位置实现（见 §3） |
| IR-05 `VerifyManifestText` | `tests/support/TestData.h/.cpp`；`VerifyTestDataManifest` 改为调用它 |
| IR-07 | `static_checks.py calendar-copy`：内置日历未交付时输出"未交付、跳过"并 PASS（见 §6） |
| TradingCore P0 全部逻辑 + tests/fakes 全部 Fake | 已实现；无 `Stub.h`、无 `TS_NOT_IMPLEMENTED` |
| 30 个清单测试 + 解除 5 个 SKIP + TdPf.cpp 读 `intraday_unsettled_cash` | 已完成，见 §4 |
| `scripts/trace.py` | 认按验收点推迟的阶段写法（Q-29）；并入脚本 / 人工结果（`--results`） |
| 覆盖率 | domain / app 行覆盖 100%，分支 91.63% / 87.00%（≥ 90% / 85%）；`TS_COV_EXCL` 0 处；文件级排除 2 条 |
| 告警 | gcc 13.3 与 clang 18.1 两个预设干净构建 0 警告（`-Werror`） |
| 静态检查 / 头文件自包含 | `static_checks.py all` 全部 PASS；`scripts/check_headers.sh` 150 次编译 PASS |

---

## 2. 关键算法位置

| 功能 | 位置 | 说明 |
|---|---|---|
| 128 位乘除、一次取整 | `domain/numeric/Int128.cpp` | `MulDiv`、`MulAddDiv`（a·b + c·d 一次取整，Q-08/Q-09 加权平均）、`CompareProducts`（不先算比值的精确比较，Q-10/C-01）、`DivRound`。GCC/Clang 用 `__int128` |
| 可移植 128 位（MSVC 分支） | `domain/numeric/Int128Portable.h` | 符号 + 128 位绝对值；`TS_INT128_FORCE_PORTABLE` 可在 Linux 上强制启用。`Unit_ARC_05.T95/T96` 与 `__int128` 逐值比对；强制可移植构建跑全部 411 个测试通过（§7） |
| 定点数解析 / 格式化 | `domain/numeric/FixedPoint.cpp` | `ParseDecimal`（Parse 与 FromDouble 共用；FromDouble 走 `to_chars` 最短表示）、`ToString` 固定小数位、跨类型运算 |
| 美东时间 / DST | `domain/time/Time.cpp` | 内置美国 DST 规则（2007 前后两套）；`ToUtc` 的 Earlier/Later 策略同时用于重叠时刻与不存在时刻；`TradingDayKeyOf`（04:00 ET 分界） |
| 日历 CSV / 交易时段 | `domain/calendar/TradingCalendar.cpp`、`EtSchedule.cpp` | `ParseCalendarCsv`、`DataTradingCalendar`、`CompareWithContractHours`；`EtDailyTimer` 先重排下一次再回调 |
| 配置编解码 | `domain/config/ConfigCodec.cpp` | `kFields`（98 个键，`fees.*` 3 个插在 `frozen_allocation` 之后）+ `kBindings`（`TS_BIND` 宏，`static_assert` 与 `consteval` 检查键名与顺序一致）；判定顺序：禁用键 → 未知键 → 重复键（ParseError）；`mode` 同时写 `mode` 与 `connection.mode`（C-04） |
| 账户 / 模式校验 | `domain/account/AccountMode.cpp` | 先查前缀再查端口；Replay 通过 `CheckPreConnect` |
| IB 错误码表 | `domain/broker/IbErrorCodes.cpp` | 26 个码；IR-04 新枚举值追加在末尾 |
| 层账本 | `domain/portfolio/Position.cpp` | IR-03 未结算日内现金；Q-08 锚点按层更新（Core/Swing 买入更新，Intraday 不更新）；IR-06 止损价向上取整到最小价位 |
| 估值 / 自由现金 / 净值偏差 | `domain/portfolio/Valuation.cpp` | 自由现金扣全部层现金（含未结算）；`CheckNetLiquidationDeviation` 精确比较 |
| 日内额度 | `domain/portfolio/IntradayQuota.cpp` | C-06 判定顺序 |
| 类内分配 / 现金缓冲 | `domain/portfolio/IntraClassAllocation.cpp`、`LargestRemainder.cpp` | Q-04 扣减（带上限、缺口与说明）、Q-05 最大余数 |
| 有效目标（止损冻结） | `domain/rebalance/EffectiveTarget.cpp` | Q-16：现金占位 / 类内重分配（无可分对象时退回现金占位），最大余数归一 |
| 触发器 | `domain/rebalance/Triggers.cpp` | 权重偏离；类别盈亏（C-01：|pnl| × 10⁶ ≥ Y × 当前类别市值，精确比较）；定期（Q-12，期键 "YYYY-Qn" / "YYYY-MM"） |
| 触发抑制 | `domain/rebalance/TriggerSuppressor.cpp` | 规则顺序 8 → 7 → 6 → 1 → 2 → 3；Q-14 冷却；IR-02 `OnEmptyPlan`（Q-16b）；C-05 收盘前窗口 [close − 30min, close) |
| 再平衡计划 | `domain/rebalance/RebalancePlanner.cpp` | PF-10 全流程：①类目标 → ②类内（含 Q-04 缓冲）→ ③Core 目标（负值超出部分按权重扣减、重复至无负值）→ ④d = 精确有理数后 floor/ceil（Q-07，`MulAddDiv`）→ ⑤最小交易额（Q-17）→ 原因码（Q-27）；IR-01 `FixedFeeEstimator` |
| 订单状态机 | `domain/order/OrderStateMachine.cpp` | §4.4 第 1–29 行 + C-02；`Builder` 收集动作与行号，`Commit` 统一写回状态（先取 from 再改） |
| orderRef / 来源名 | `domain/order/OrderTypes.cpp` | `FormatOrderRef` / `ParseOrderRef`（OMS-04）、`ToString(OrderSource)`（C-03） |
| 规范化账本导出 | `domain/ledger/Ledger.cpp` | `intraday_unsettled_cash` 列在 `intraday_cash` 之后（IR-03） |
| 应用层 | `src/core/app/*.cpp` | `CalculationGuard`（NumericError 是唯一异常，在此捕获）、`StartupSequence`（失败时释放单实例锁；C-04 按 `config.mode` 分支）、`RebalanceMonitor`（全部在 guard 内；空计划 → `ResetBaseline` + `OnEmptyPlan`；类别不可达 → `PauseClass`）、`BrokerGuards`（`AccountVerifiedBroker` 构造时 `inner.SetListener(this)`；`OrderEntryGuardBroker` 下单接口在 `TS_ORDER_ENTRY_ENABLED=0` 时返回 ORDER_DISABLED） |
| Fake | `tests/fakes/*` | FakeBroker 行为约定写在头文件（11 + 4 条约定）；FaultRegistry 故障点 |

内部新增（不在 06 接口清单中，属实现细节，请评审时知悉）：`Int128.h` 的 `MulAddDiv`、`CompareProducts`；`Int128Portable.h`；
`TriggerSuppressor` 私有成员改为 `std::map<EventId, std::vector<Pending>>`；FakeBroker 私有部分重写；`FakeMarketData` / `FakeHistoricalData` 删除未使用的私有字段；
`tests/support/EnumNames.h`（测试辅助）；`RebalanceMonitor::clock_` 标 `[[maybe_unused]]`（构造参数按接口保留，P0 逻辑一律用事件时刻，见 ARC-04 回放一致性）。

---

## 3. 接口变更落实（IR）

| IR | 落实 |
|---|---|
| IR-01 | `RebalancePlanner.h` 新增 `FixedFeeEstimator`；`TradingConfig::Fees{perShare 0.005, minPerOrder 1.00, maxPctOfValue 1%}`；配置键 `fees.per_share`、`fees.min_per_order`、`fees.max_pct_of_value` |
| IR-02 | `TriggerSuppressor::OnEmptyPlan(...)`：空计划后按 Q-16b 进入冷却 |
| IR-03 | `InstrumentPosition::intradayUnsettledCash`；`ApplySellFill/ApplyBuyFill` 规则；`SettleIntradayCash`；估值、账本列 |
| IR-04 | `IbErrorCategory::{CancelReject, OrderWarning}`、`IbErrorAction::{OrderInactiveAndAlert, UseLatestBrokerStatusLogOnly, WarnFlagAndAlert}` 追加在末尾；码表按 06 |
| IR-05 | `ts::testing::VerifyManifestText(text, reader)` |
| IR-06 | `StopPriceFromAnchor(p, Z, std::optional<Price> minTick = std::nullopt)`；缺省按精确值与 1 美元比较推断价位；补 InvalidArgument |
| IR-07 | 只做检查骨架（§6）；内置日历尚未交付 |

推迟到后续阶段、保留 NotImplemented 的接口（注释写明阶段）：`MarketDataLineAllocator::ReduceBudget`（DAT-12，P1b，06 Q-25）。
`GlobalRateLimiter`（OMS-05，P3a）只有空骨架（ARC-07⑤ 在 P0 只要求接口），不返回 NotImplemented。`static_checks.py stubs` 只允许清单中的文件返回 NotImplemented。

---

## 4. 测试修改清单（共 36 条：06 清单 30 条 + 测试写错 1 条 + 06 列为"可选"的 5 条）

"测试写错" = 测试与规格书 / 06 矛盾、按 06 改正。06 清单中的 5 个 SKIP（PF_07.T04、PF_10.T13、PF_10.T31、PF_20.T14、PF_20.T15）都包含在 30 条之内。

### 4.1 06 清单（30 条，依据列为 06 条目）

| # | 测试 | 原断言 | 新断言 | 依据 |
|---|---|---|---|---|
| 1 | `Unit_PF_20.T15` → 改名 `T15_ExPf07TenPercentRiseDoesNotTrigger` | `GTEST_SKIP`（原"三类同涨 10% 触发"的精确数字） | 反例：TD-PF-08（+10%）+ 基准 40,000/30,000/30,000 → `resetCount == 0`、`EmptyPlanBaselineReset` 0 条、`ProposalsPublished() == 0`；ex 仍为 EX-PF-07 | C-01 |
| 2 | `Unit_PF_20.T16` | 注释"EX-PF-07 变体"；无冷却断言 | 注释改"EX-PF-07（v1.2.3）"；补 `InCooldown({"pnl", A/B/C}, t + 1 分钟)` 为真 | C-01、IR-02 |
| 3 | `Unit_PF_20.T14` | `GTEST_SKIP`（代码在注释中） | 启用：空计划后进入冷却 | IR-02、Q-16b |
| 4 | `Unit_PF_20.T07` | 无这两个边界点 | 补 `Utc(2026,3,9,19,30)` 与 `Utc(2026,11,27,17,30)` → `DeferredToNextOpen` | C-05 |
| 5 | `Unit_PF_10.T31` | `GTEST_SKIP` | 启用 Q-18 算例表、加 include；补 0 股 → 手续费 0 | IR-01 |
| 6 | `Unit_PF_10.T13` | `GTEST_SKIP` | 启用（TD-PF-13 计划为空） | IR-03 |
| 7 | `Unit_PF_07.T04` | `GTEST_SKIP` | 启用（未结算日内现金不计入任何类别） | IR-03 |
| 8 | `Unit_ARC_07.T49` | `fees.*` 三行断言被注释 | 启用 `TradingConfig{}.fees.*` 三行 | IR-01 |
| 9–18 | `Unit_ARC_07.T18`..`T27` | category / action 精确断言在注释中、未启用（T22、T23、T25–T27 没有） | 每个码断言精确的 `IbErrorCategory` / `IbErrorAction`（`ExpectCode` 辅助函数）；T22、T23、T25–T27 按 IR-04 码表补写 | IR-04 |
| 19 | `Unit_ARC_05.T23` | positions 列表无 `intraday_unsettled_cash` | `intraday_cash` 后加 `intraday_unsettled_cash` | IR-03 |
| 20 | `Unit_NFR_04.T02` | positions 表头无新列 | 表头加 `intraday_unsettled_cash` | IR-03 |
| 21 | `Unit_NFR_04.T03` | source 列为 `<source>` 占位；positions 行无新列 | 期望 `Rebalance`；两行在 intraday_cash 后加 `0.0000` | C-03、IR-03 |
| 22 | `Unit_NFR_04.T06` | 空账本 positions 表头无新列 | 加新列 | IR-03 |
| 23 | `Unit_OMS_02.T17` | 只测工作状态 → row 17；注释"待澄清 C-02" | 加：Unknown → row 17 且含 `UnblockSymbolAutoOrders`；Created → row 0、`legal == false`、状态不变；删注释 | C-02 |
| 24 | `Unit_OMS_02.T18` | 只测工作状态 + 201 → row 18 | 加：Unknown + 201 → row 18 且含 Unblock；Created + 201 → row 0、`legal == false` | C-02 |
| 25 | `Unit_OMS_02.T30` | 无行号断言 | `tableRow == 0` | C-02 |
| 26 | `Unit_OMS_02.T31` | 无行号断言 | `tableRow == 10`，含 `MarkPlanItemDone`、`UnblockSymbolAutoOrders`、`Alert` | C-02 |
| 27 | `Unit_OMS_02.T32` | 无行号断言 | `tableRow == 0`、`legal == true` | C-02 |
| 28 | `Unit_OMS_02.T33` | 无行号断言 | `tableRow == 13` | C-02 |
| 29 | `Unit_TST_02.T01` | `SpecVersion() == "1.2.1"` | `== "1.2.3"` | C-07 |
| 30 | `Unit_TST_07.T04` | 未使用 IR-05 接口（无法在不改 testdata 的前提下构造篡改场景） | 用 `VerifyManifestText` + 篡改 reader，断言 InvalidArgument 且消息含路径；加 `using ts::testing::VerifyManifestText` | IR-05 |

支撑代码（不计入测试数）：`tests/support/TdPf.cpp` 读取 `positions[].intraday_unsettled_cash`（缺省 0）。

### 4.2 测试写错（1 条）

| 测试 | 原断言 | 新断言 | 依据 |
|---|---|---|---|
| `Unit_PF_08.T03_IntradayRebuyDoesNotChangeAnchor` | Intraday 回补 20 股 @260 后 `p.intradayCash == Usd(0)`（从 intradayCash 扣） | `p.intradayCash == Usd(5'200)`（结算前不变）且 `p.intradayUnsettledCash == Usd(-5'200)` | IR-03 第 3 条：Intraday 买入从 `intradayUnsettledCash` 扣（可为负）。06 的"影响测试"未列出本测试，属遗漏 |

### 4.3 06 列为"可选"的补充（5 条，均为新增断言 / 新增测试，不改原有断言）

| 测试 | 内容 | 依据 |
|---|---|---|
| `Int_ARC_08.T08_ModeConflictUsesTradingConfigMode`（新增） | `mode = Live`、`connection.mode = Paper` → 按 Live（要求确认、通过）；反方向按 Paper | C-04 算例 |
| `Unit_PF_07.T90/T91`（新增） | C-06 三个算例 + 开盘前启动忽略成交 + 缺券商持仓 → Unavailable | C-06 |
| `Unit_PF_08.T91`（新增） | IR-06 两个算例：1.0526 × 95% → 1.0000；233.3333、minTick 0.05 → 221.70 | IR-06 |
| `Fault_TST_09.T01`（加断言） | 加 `counter.executions == 0` | 06 Fake 约定 #6 |
| `Unit_ARC_05.T24`（加断言） | `positions.intraday_unsettled_cash` 类型为 `FixedMoney` | IR-03 |

### 4.4 为行覆盖 / 分支覆盖新增的测试（不改原有测试）

13 个文件 `tests/unit/*_SupplementTest.cpp`，共 43 个测试（其中 3 个即 4.3 中的 PF_07.T90/T91、PF_08.T91），编号统一从 T90 起，
都有 `Trace` 标注：枚举英文名与越界兜底、日历 / ISO 8601 / 配置值的格式错误分支、§4.4 状态机中逐行测试未走到的组合
（Unknown → Inactive / Cancelled、表外非法组合兜底、重复更正、越界输入类别）、orderRef 解析、AccountVerifiedBroker 全部转发路径、
有效目标与计划器的输入校验、可移植 128 位与 `__int128` 逐值比对（T95/T96）。

---

## 5. 遗留问题（需 Agent2 / Agent1 澄清或评审；未自行决定的业务规则）

本轮没有因规格书 / 06 歧义而保留 `GTEST_SKIP` 或失败的测试：下列 1–3 是严格按现有裁决实现、但预计在 P3a 接真实券商时会有问题的点；
4–9 是 06 未写明、实现中做了最小解读的点（现有测试不依赖另一种读法），请确认。

| # | 问题 | 现在的实现 | 建议 |
|---|---|---|---|
| 1 | 工作状态收到**相同**状态的重复 orderStatus（如 Submitted → Submitted），或 PendingCancel 收到 Submitted | 按 Q-19#5 严格处理：表外 → `legal = false` + 告警，状态不变 | 真实 IBKR 经常重复推送相同状态、撤单途中也会再推 Submitted；P3a 前请裁决是否按第 26 行"重复忽略"处理，否则告警会泛滥 |
| 2 | orderStatus = Filled 先于 execDetails 到达（第 10 行"或 orderStatus = Filled"），之后的成交回报 | 状态已是 Filled → 成交照记（Q-19#1）+ 告警"fill received in state Filled"（row 0） | 这是 IBKR 的正常顺序，建议裁决为"累计未超量时只记账不告警" |
| 3 | QueryResult 第 1 次未找到（第 8 行） | 保持 Unknown、返回 row 8、不带动作 | `OrderAction` 没有"t₀ + 10 秒再查"的计时动作，第 2 次查询由 OMS 定时（P3a）发起；请确认是否需要新增动作枚举 |
| 4 | PF-10③ 负值超出部分的扣减 | 每一轮把本轮全部负值的超出部分合计，再按其余成员类内权重一次扣减，重复直到无负值 | 规格书写"按其类内权重扣减，重复直到无负值"，未说明多个负值同时出现时逐个还是合计；现有 TD-PF 样本按此读法全部通过，未验证另一种读法是否给出不同结果 |
| 5 | PF-10③ 由谁吸收超出部分 | CASH 与权重为 0 的成员不参与吸收 | CASH 没有 Core 层，吸收无意义；请确认 |
| 6 | Q-16 类内重分配模式下 C 类含 CASH | CASH 按其类内权重参与比例分配 | 请确认 |
| 7 | `ValidateInstrument`：已知 CBOE 指数代码（VIX、SPX）写成 STK 时拒绝 | Q-31 只给出 VIX 的例子；实现对 {VIX, SPX} 两个代码都拒绝 STK | 清单是否扩展、放在配置还是代码里 |
| 8 | Replay 模式的"启动后自动交易"开关 | 取 Paper 的 `startup.auto_trading_paper` | Q-21 只说 Replay 跳过 CON-04 与 Live 确认，未说自动交易开关 |
| 9 | IbErrorCodes：162 不含 "pacing" 时 | 归为 {MarketData, HistoricalDataError} | 06 码表只列了含 pacing 的情形 |
| 10 | ARC-05 原文"MSVC 用 `_mul128` / `_div128` 封装" | 改为纯 C++ 可移植实现（`Int128Portable.h`），语义与 `__int128` 逐值一致；Windows 构建不再被 `#error` 阻断 | 属于实现方式与规格书措辞不同，请 Agent1 认可；如坚持用内建函数，可在同一接口下替换 |
| 11 | 覆盖率文件级排除 2 条（§6） | `GlobalRateLimiter.cpp`（P3a）、`MarketDataLineAllocator.cpp`（P1b） | TST-01 验收点要求"排除清单有 Agent1 评审记录" |
| 12 | TD-PF 样本的第二人复核 | 未做（Agent3 只按样本实现） | Agent4 / Agent5 |
| 13 | Windows 侧全部未验证 | `coverage.ps1`（已补文件级排除与门槛调用）、`coverage_gate.py` 的 Windows 路径归一化、MSVC 构建 | 见 p0-worklist §8 |

---

## 6. 覆盖率

命令：`scripts/coverage.sh`（clang 18 + llvm-cov 18；运行 `Unit_*` 与 `Int_*`；只统计 `src/core/domain/**` 与 `src/core/app/**`；
最后调用 `scripts/coverage_gate.py build/linux-clang-coverage/coverage/lcov.info`）。

| 层 | 文件 | 行 | 分支 | 函数 | 区域 |
|---|---|---|---|---|---|
| domain | 61 | 2691/2691 = **100.00%** | 1796/1960 = **91.63%**（门槛 90%） | 407/407 = 100.00% | 2455/2539 = 96.69% |
| app | 11 | 418/418 = **100.00%** | 174/200 = **87.00%**（门槛 85%） | 70/70 = 100.00% | 339/353 = 96.03% |

（上表取自 `llvm-cov export -summary-only`；`coverage_gate.py` 按 lcov 的 DA 行统计为 domain 2662/2662、app 328/328，同为 100%。）

### 6.1 `coverage_gate.py`（06 Q-30）

- 标记 `// TS_COV_EXCL(<理由>)`：写在被排除行的行尾，或单独写在上一行；一个标记只排除一行；理由为空 → 失败；全项目 > 30 处 → 失败；
  输出标记清单（文件、行号、理由）；带标记但已覆盖 / 不是可执行行 → 列为"多余标记"（不失败）。
- 门槛：扣除标记行后行覆盖 100%。分支覆盖只报告（加 `--strict-branches` 则低于 TST-01 门槛也失败）。
- 已接入 `scripts/coverage.sh`（Linux，已验证）与 `scripts/coverage.ps1`（Windows，未验证）。

### 6.2 排除清单

| 类别 | 条目 | 理由 |
|---|---|---|
| 行级 `TS_COV_EXCL` | **0 处** | 不可达的行都通过改写消除（例：`Int128.cpp` 取整分支去掉多余的花括号作用域；`ConfigCodec.cpp` 的编译期一致性检查改为 `consteval`） |
| 文件级（`coverage-exclusions.txt`） | `src/core/domain/throttle/GlobalRateLimiter.cpp` | OMS-05 推迟到 P3a，P0 只有空骨架、无测试；P3a 实现时删除 |
| 文件级 | `src/core/domain/marketdata/MarketDataLineAllocator.cpp` | DAT-12 推迟到 P1b（06 Q-25），P0 只有空骨架、无测试；P1b 实现时删除 |

原清单中的 `Stub.h`（骨架专用）已随文件一起删除。

---

## 7. 脚本与检查

| 脚本 | 变化 |
|---|---|
| `scripts/static_checks.py` | `stubs` 改为失败型检查（`Stub.h` 存在 / 使用 `TS_NOT_IMPLEMENTED` / `src/` 中不在推迟清单的 `NotImplementedError` → 失败）；新增 `calendar-copy`（IR-07）；`includes` 增加 nlohmann/json 不得被 TradingCore 包含（Q-24）；新增 `--results <tsv>` 输出供追溯表并入 |
| `dependencies.json` | nlohmann/json 状态改为"已确认（06 Q-24）；只能被 TradingTests 使用" |
| `scripts/trace.py` | ① 阶段列"P0（③ 在 P3a）"等写法：被点名的验收点归括号内阶段，`--phase P0` 时不计入 P0 验收点数、不算缺口（ARC-03 ④、ARC-04 ③、NFR-04 ②）；② `--results` 并入 `.md` 表格（`docs/manual-results.md`）与 `.tsv`（静态检查结果），层级记为 Script / Manual；PASS 之外的结果都不算通过；③ 汇总增加"推迟的验收点"列与"跳过 / 待执行 / 待评审"清单 |
| `scripts/trace.ps1` | 先跑 `static_checks.py all --results`，再把它与 `docs/manual-results.md` 传给 `trace.py` |
| `scripts/coverage_gate.py`（新增） | 见 §6.1 |
| `scripts/check_headers.sh`（新增） | 头文件自包含检查：`src/core`、`tests/support`、`tests/fakes` 下每个 `.h` 单独编译，g++ 与 clang++ 各一次，`-Werror` |
| `docs/manual-results.md`（新增） | 脚本 / 人工验收结果登记表；只登记实际执行过的结果，其余为"待执行 / 待评审" |
| `cmake/CompilerOptions.cmake` | 删除骨架期的 `-Wno-unused-private-field` |

可移植 128 位验证命令（Linux）：
`cmake --preset linux-gcc-debug -B build/gcc-portable-int128 -DCMAKE_CXX_FLAGS=-DTS_INT128_FORCE_PORTABLE && cmake --build build/gcc-portable-int128 && build/gcc-portable-int128/tests/TradingTests` → 411 个测试全部通过（2026-11-29）。

---

## 8. 本次运行结果（2026-11-29，Linux 容器，服务器重启后在 wip/p0-impl 分支上重新构建与重跑）

| 项 | 结果 |
|---|---|
| gcc 13.3（linux-gcc-debug） | 构建 rc=0，0 警告 |
| clang 18.1（linux-clang-coverage） | 构建 rc=0，0 警告 |
| ctest（两套预设相同） | unit 391/391 通过；int 16/16；fault 4/4；stress 0 个；sys 预设禁用；失败 0、SKIP 0 |
| 覆盖率 | 见 §6；coverage_gate PASS |
| `static_checks.py all` | 9 项全部 PASS（includes 的 TradingApp 部分与 calendar-copy 因无源码 / 未交付而跳过） |
| `check_headers.sh` | 150 次编译 PASS |
| `trace.py --phase P0`（unit + int + fault XML + 静态检查 + manual-results） | 缺口 0、未标需求的测试 0、失败 0、跳过 / 待执行 9；30 条 P0 需求中 25 条完成，5 条未完成（ARC-01、NFR-01、NFR-08、TST-01、TST-05：都在等 Windows / 人工 / Agent1 评审）；19 个 P0 EX 场景全部完成 |

原始输出：`build/trace/summary.md`、`build/linux-clang-coverage/coverage/{summary.txt,gate.txt}`。
