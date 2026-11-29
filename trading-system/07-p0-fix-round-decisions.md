# P0 修复轮裁决（Agent1 裁决 / 必要处 Agent2 分析）

> 日期：2026-11-29
> 依据：规格书 v1.2.3 → 本轮改为 **v1.2.4**（`03-requirements-spec-v1.2.md`）、`06-p0-clarifications.md`、Agent5 验收报告 `TradingSystem/docs/p0-acceptance-report.md`（下称"验收报告"）、Agent3 实现说明 `TradingSystem/docs/p0-implementation-notes.md`（下称"实现说明"）。
> 效力：**本文与规格书、06 文件同等效力**。写明"需求变更"的条目已改入规格书 v1.2.4（§10 已加一行）；其余为补充细节、推迟或签字记录。
> 范围：D-01 已由协调人修复并复验通过（commit 85d99e7），本文不再讨论。
> 编号说明：验收报告中的变异编号有两个和需求编号同名（变异 "OMS-01"、"CON-04"）。本文写变异时一律加前缀 **M:**（如 M:OMS-01、M:CON-04、M:PF10-07），需求编号不加前缀。
> 本文只做裁决，没有改代码、测试或样本，没有 git commit。

---

## 0. 结论一览

| 事项 | 结论 |
|---|---|
| 遗留 #1–#3（真实 IBKR 的状态推送、Filled 先到、第 8 行复查计时） | P0 不改，**推迟到 P3a**（OMS 实现前裁决）；#3 现在就定下方向（P3a 追加动作枚举） |
| 遗留 #4（PF-10③ 多轮负值扣减） | **定唯一规则：先确定"承担集合"，精确计算，最后一次取整**；Agent3 改实现，Agent4 补 TD-PF-17 和 1 个单元算例 |
| 遗留 #5–#8 | 全部认可为 P0 行为；#5 另立待议项 AQ-01（P3b 前复议 CASH 是否参与吸收）；#7 在 P1a 前改为数据驱动 |
| 遗留 #9、#12 | 关闭 |
| 遗留 #10（可移植 128 位） | **认可**；规格书 ARC-05 措辞改为 v1.2.4；MSVC 上的正确性仍以 Windows 跑全部测试为准 |
| 遗留 #11（2 条文件级覆盖率排除） | **签字批准**（带失效条件）；已登记到 `docs/manual-results.md` |
| 遗留 #13（Windows 全部未验证） | 保留为 P0 完全退出的条件（W1–W4，见 §4） |
| TST-04 阶段 | 规格书 §7.2 中 TST-04 在 **P3a（状态机、风控）/ P3b（再平衡）**，**不是 P0 退出条件** |
| 17 个非等价存活变异 | **必须杀死 17 个**（其中 M:PF10-10 同时伴随 #4 的实现修改）；接受 0 个；改代码删除不可达分支 0 个。另 2 个等价变异（M:PF06-12、M:PF08-04）确认等价、接受 |
| D-02..D-13 | 阻塞 P0 退出的：D-02、D-03、D-04、D-06、D-08、D-11；其余不阻塞（但 D-05、D-09、D-10①、D-12、D-13 本轮一并做） |
| P0 退出标准③ | Agent3 本轮交付最小连接程序源码 + Windows 构建运行说明（标"本环境未编译"）；P0 在本环境按 §4 的 L1–L7 判"有条件通过（Linux 范围）" |
| 规格书 | 改为 **v1.2.4**：只改 ARC-05 一句话（#10）与版本号、§10 一行 |
| 任务清单 | Agent4 **23 条**（§7），Agent3 **9 条**（§8），互不重叠，可并行 |

---

## 1. Agent3 遗留问题逐条裁决

### 1.1 #1 工作状态收到相同的重复 orderStatus；PendingCancel 收到 Submitted

- **问题**：现按 06 Q-19#5 严格处理（表外 → `legal = false` + 告警，状态不变）。真实 IBKR 常重复推送同一状态，撤单途中也会再推 Submitted，P3a 接 Paper 后告警会泛滥。
- **裁决**：**P0 不改，推迟到 P3a**。P3a 第 1 周（OMS-01..07 实现前），Agent2 依据 P3a 首次 Paper 契约测试（TST-03②）录制的真实回调序列提出方案，Agent1 裁决，写入 §4.4 并记变更。
- **Agent1 的倾向（非约束，供 P3a 提案参考，以减少返工）**：工作状态收到与当前相同的状态 → 按第 26 行思路"幂等忽略、只记日志、不告警"；PendingCancel / PreCancelled 收到 Submitted → 状态不变、只记日志、不告警（撤单结果以后续 Cancelled / 撤单被拒为准）。
- **理由**：OMS-02 在 P3a 验收；真实推送规律属"需实测"，现在改等于猜；现行实现符合 Q-19#5，测试也按此写，P0 不丢钱、不错账，只是 P3a 才会出现多余告警。
- **负责人 / 截止**：Agent2 提案、Agent1 裁决，**P3a 开始前**；裁决后 Agent4 改 OMS_02 测试，Agent3 改状态机。

### 1.2 #2 orderStatus = Filled 先于 execDetails 到达

- **问题**：状态已是 Filled 后的成交照记（Q-19#1）并告警（row 0）。这是 IBKR 的正常顺序。
- **裁决**：**推迟到 P3a**，与 #1 一起裁决。倾向（非约束）："累计成交量 ≤ 订单量时只记账不告警；超量才告警"。
- **理由**：同 #1；现状成交照记，不丢钱，只多告警。
- **负责人 / 截止**：同 #1。

### 1.3 #3 第 8 行第 1 次查询未找到，没有"t₀ + 10 秒再查"的计时动作

- **裁决**：**现在定方向、P3a 实现**：P3a 实现 OMS 时在 `OrderAction` 末尾**追加**一个动作 `ScheduleUnknownRequery`（Unknown 第 1 次查询未找到时返回，表示"在 t₀ + 10 秒发第 2 次查询"，追加位置规则同 IR-04），由 OMS 定时器执行。P0 状态机保持"返回第 8 行、不带动作"，P0 测试不改。
- **理由**：动作枚举是状态机与 OMS 的契约，显式动作便于 P3a 断言"第 1 次未找到 → 安排第 2 次查询"；P0 没有 OMS，现在加只会多出一个没有调用方的分支。
- **负责人 / 截止**：Agent3 实现 + Agent4 测试，**P3a**。

### 1.4 #4 ★ PF-10③ 多个负值 / 多轮扣减的读法（补充细节，定唯一规则）

**Agent2 分析**：
- 规格书："某标的结果 < 0 时取 0，超出部分从同类其他标的的目标中按其类内权重扣减，重复直到无负值"。没写清楚两点：多个负值同时出现时合计还是逐个；每一轮扣减要不要取整。
- 在**精确算术**下，"每轮合计后按剩余成员权重扣减"与"逐个扣减"的最终结果相同，而且都等于一个闭式结果：最终承担集合 S 中每个成员扣 D × wᵢ ÷ W_S（D = 被取 0 的成员 raw 值之和的相反数）。证明要点：第 2 轮把第 1 轮多扣给 m 的部分按 W₂ = W₁ − w_m 再分，survivor i 的累计扣减 = wᵢ·(E₁ − raw_m) ÷ W₂，与闭式相同。
- 差异只来自**每轮取整**：现行实现每一轮都把扣减额四舍五入到 10⁻⁴，多轮时会累积残差、成员合计不再守恒，也违反 06"通用约定 2：一个公式只在最后取整一次"。算例 A（下）中现行实现得 8,249.9999、买 99 股；一次取整得 8,250.0000、买 100 股。
- 只有一轮扣减时，两种做法逐位相同（扣减额都是 round(D × wᵢ ÷ W)），所以**现有 16 个 TD-PF 样本（含 TD-PF-07 v2）结果不变**。

**Agent1 裁决：采用"先定承担集合、精确计算、最后一次取整"**。对每一类单独计算（CASH 不参与，见 #5）：

1. N = 该类全部非 CASH 成员；rawᵢ = 成员目标 − 非 Core 部分（`core_target_raw`，不取整，本来就是 10⁻⁴ 定点）。
2. Z₀ = { i ∈ N : rawᵢ < 0 }。Z₀ 为空 → 不扣减，finalᵢ = rawᵢ，结束。
3. 第 k 轮（k = 0, 1, 2, …），全部用精确有理数：
   - 承担集合 A_k = { i ∈ N \ Z_k : wᵢ > 0 }；W_k = Σ_{A_k} wᵢ。
   - A_k 为空（W_k = 0）→ 该类 `unreachable = true`（"该类因 Swing/Intraday 过大无法达标"，§4.3 第 7 条），Z_k 成员 final = 0，其余成员 final = raw，结束。
   - D_k = − Σ_{j ∈ Z_k} raw_j（注意：后几轮被取 0 的成员，raw 可能为正，按其 raw 原值计入）。
   - 对 i ∈ A_k 求精确值 xᵢ = rawᵢ − D_k × wᵢ ÷ W_k。
   - 若全部 xᵢ ≥ 0 → 承担集合 S = A_k，D = D_k，W = W_k，进入第 4 步；否则 Z_{k+1} = Z_k ∪ { i ∈ A_k : xᵢ < 0 }，继续下一轮。
4. 取整（只此一次）：i ∈ S：扣减额 = round(D × wᵢ ÷ W)（四舍五入远离零到 10⁻⁴，128 位一次计算，`MulDiv`），finalᵢ = rawᵢ − 扣减额；i ∈ Z：finalᵢ = 0；其余（权重 0 且 raw ≥ 0）finalᵢ = rawᵢ。**不分配取整残差**（同 Q-04 / Q-05）。
   - 可以证明 finalᵢ ≥ 0（xᵢ ≥ 0 且 rawᵢ 是整数 raw，四舍五入后的扣减额不超过 rawᵢ），不会因取整再出现负值。
5. 结果与成员顺序、"合计还是逐个"无关。
6. 原因代码保持 06 Q-27 不变：LAYER_OVERWEIGHT 只看 `core_target_raw < 0`；后几轮才被取 0 的成员（raw ≥ 0）**不**标 LAYER_OVERWEIGHT（它的 final 为 0、无订单，类别原因取并集，仍含 LAYER_OVERWEIGHT）。

**算例 A（多轮，作为 TD-PF-17 的依据）**：净值 100,000；Target 40/30/30；缓冲 500；手续费 0（FakeFeeEstimator 默认）；最小交易额 200。
- A 类：SPY Core 80 股 @500 = 40,000（达标）。
- B 类目标 30,000，类内 X 10 / Y 30 / Z 30 / W 30：X Swing 50 股 @100（非 Core 5,000，Core 0）；Y Swing 85 股 @100（非 Core 8,500，Core 0）；Z、W 无持仓，价格 82.5000。B 当前 13,500。
- C 类：TLT 50 / CASH 50；TLT Core 150 股 @100 = 15,000；自由现金 31,500。C 当前 46,500。
- 成员目标：X 3,000、Y 9,000、Z 9,000、W 9,000；raw：X −2,000、Y +500、Z 9,000、W 9,000。
- 第 0 轮：Z₀ = {X}，A₀ = {Y, Z, W}，W₀ = 0.9，D₀ = 2,000 → x_Y = 500 − 2,000 × 0.3 ÷ 0.9 = −166.666… < 0 → Z₁ = {X, Y}。
- 第 1 轮：A₁ = {Z, W}，W₁ = 0.6，D₁ = 2,000 − 500 = 1,500 → x_Z = x_W = 9,000 − 750 = 8,250 ≥ 0 → 结束。
- 取整：Z、W 扣减额 round(1,500 × 0.3 ÷ 0.6) = 750.0000 → **final：X 0、Y 0、Z 8,250.0000、W 8,250.0000**。
- 股数：d_Z = 8,250 ÷ 82.5 − 0 = 100 → **买 Z 100 股、W 100 股**（各 8,250）；X、Y d = 0 无订单；A、TLT d = 0。
- 现金：可用 = 31,500 − 500 = 31,000 ≥ 16,500 → 无缺口。
- 计划后：A 40,000；B = 5,000 + 8,500 + 8,250 + 8,250 = 30,000；C = 15,000 + (31,500 − 16,500) = 30,000；三类偏离 0。
- 原因：X {LAYER_OVERWEIGHT}；Y、Z、W 无；B 类 {LAYER_OVERWEIGHT}；A、C 无。
- 对照（现行每轮取整的实现）：第 0 轮扣 666.6667 → Y −166.6667、Z 8,333.3333；第 1 轮扣 83.3334 → Z = W = **8,249.9999** → d = 99.99999 → **买 99 股** → B 计划后 29,835、偏离 0.165 个百分点。本样本能区分两种算法。

**算例 B（一轮、两个负值同时出现，作为单元测试依据，即验收报告 M:PF10-10 的反例）**：B 类目标 30,000，X 20 / Y 40 / Z 40；非 Core：X 15,000、Y 13,000、Z 0 → raw：X −9,000、Y −1,000、Z 12,000 → Z₀ = {X, Y}，A₀ = {Z}，D = 10,000 → **Z final 2,000.0000，X、Y 为 0**；若被取 0 的成员仍参与承担（变异），得 2,000.0003（验收报告 §5.3）。

- **类型**：补充细节（不改 PF-10③ 原文："重复直到无负值"在精确算术下即上述承担集合的迭代；取整规则来自 06 通用约定 2）。
- **影响**：PF-10③、PF-10.AC1；`domain/rebalance/RebalancePlanner.cpp`（及头文件注释）；TD-PF-17（新）；Agent5 的复核器 `scripts/verification/tdpf_recalc.py` 与变异清单须按本规则更新（Agent5 复验时做）。
- **负责人 / 截止**：Agent3 改实现（A3-01）、Agent4 补样本与测试（A4-01、A4-02），**P0 退出前**。

### 1.5 #5 PF-10③ 由谁吸收超出部分：CASH 与权重为 0 的成员不参与

- **裁决**：**认可为 P0 规则**。CASH 不参与 PF-10③ 的承担（CASH 没有 Core 层，PF-10③ 原文是"同类其他**标的**"）；权重为 0 的成员（止损冻结后有效权重为 0）不承担。写入 #4 第 3 步（A_k 只含 wᵢ > 0 的非 CASH 成员）。
- **已知后果（须知悉）**：C 类若只有 "TLT + CASH"，TLT 的 Swing / Intraday 大于 TLT 目标时，承担集合为空 → C 类被标"无法达标"并暂停 C 类触发器（§4.3 第 7 条）。但实际上 A、B 两类达标后，C 类会经由自由现金自动接近目标，这一"暂停"可能是误报。
- **待议项 AQ-01**：由 Agent2 在 **P3b 开始前**（PF-20 第 7 条在自动再平衡中实际生效之前）分析"CASH 以'不低于现金缓冲'为下限参与承担"是否更合理，并说明对 TD-PF 样本的影响；若改，按变更流程走。P0 不改。
- **负责人 / 截止**：本条 Agent1 已确认（关闭）；AQ-01 Agent2，P3b 前。

### 1.6 #6 Q-16 类内重分配模式下 C 类含 CASH：CASH 按权重参与分配

- **裁决**：**认可**。Q-16"按同类其他未冻结标的的权重比例分配"中，CASH 作为 C 类显式成员（PF-05、§1"它和 TLT 等标的一样有类内权重"）参与比例分配。算例：C 类 TLT 50 / GOVT 30 / CASH 20，TLT 冻结、选"自动分给同类" → GOVT 0.600000、CASH 0.400000、TLT 0。
- **理由**：效果相当于部分现金占位，不会多买别的类，没有资金风险。RSK-12 的计划联动在 P3b，届时与 AQ-01 一并复核。
- **负责人 / 截止**：关闭（P3b 前随 AQ-01 复核一次）。

### 1.7 #7 `ValidateInstrument` 对 VIX、SPX 写成 STK 时拒绝

- **裁决**：**认可代码中硬编码 {VIX, SPX} 作为 P0 行为**。**P1a 前**（DAT-11 订阅清单、ARC-07① 真实实现前）改为数据驱动：已知指数代码清单随合约主数据 / 配置维护（例如配置键 `instruments.known_index_symbols`，默认含 VIX、SPX、NDX、RUT），由 Agent2 提案键名与默认值、Agent1 裁决、Agent3 实现。
- **理由**：Q-31 只给出 VIX 的例子，扩到 SPX 不改变规则方向；以后加 NDX、RUT 不应改代码。
- **负责人 / 截止**：Agent2 / Agent3，**P1a 前**。本轮不动。

### 1.8 #8 Replay 模式的"启动后自动交易"开关取 Paper 的值

- **裁决**：**认可**：Replay 使用 `startup.auto_trading_paper`（补充细节，补入 06 Q-21 的含义：Replay 在单实例锁、非正常退出识别、自动交易开关上与 Paper 相同，只跳过 CON-04 与 Live 确认、不连接券商）。
- **理由**：Replay 不连券商、不下真实单；回放应复现 Paper 行为。
- **负责人 / 截止**：关闭；P2（回放 / 回测）开工时 Agent2 复核一次。

### 1.9 #9 162 不含 "pacing" 时的分类

- **裁决**：**关闭**。06 Q-20 已裁决（含 pacing → 限速退避；否则历史数据错误），实现一致。

### 1.10 #10 ★ 用可移植 128 位实现代替规格书写的 MSVC 内建函数（需求变更）

- **问题**：规格书 ARC-05 原文"乘除的中间结果用 128 位运算（MSVC 下封装 `_mul128`/`_umul128`）"（实现说明写成 `_div128`，以规格书原文为准）。Agent3 改用纯 C++ 可移植实现 `Int128Portable.h`。
- **裁决**：**认可**。规格书 ARC-05 该句改为：乘除的中间结果用 128 位运算（GCC / Clang 用 `__int128`；MSVC 用纯 C++ 可移植 128 位实现，结果须与 `__int128` 逐值一致并有比对测试；以后可在同一接口下换成编译器内建函数，语义不变）。规格书升为 **v1.2.4**，§10 已加一行。
- **理由**：① 语义比措辞重要：Agent5 用 `-DTS_INT128_FORCE_PORTABLE` 重建，411 个测试全过，T95 / T96 与 `__int128` 逐值比对；② MSVC 没有现成的有符号 128 ÷ 64 的完整封装，`_div128` 只在较新的 MSVC 可用且溢出时触发硬件异常，不如纯 C++ 可控；③ 同一份代码可以在 Linux 上验证，降低"只能在 Windows 上发现"的风险。
- **条件**：MSVC 下的正确性**仍以孟军在 Windows 上跑全部测试为准**（验收报告 §10.2 第 5 步）——这是 P0 完全退出的 W1 条件。
- **关联测试"需复核"**（§9 第 6 条）：ARC-05 的 Unit_ARC_05.T95、T96（Agent4 复核并按需补边界值，A4-21）；Unit_TST_02.T01（版本号 1.2.4，A4-22）。复核前 ARC-05 状态记"未完成"。
- **负责人 / 截止**：Agent1 已改规格书；Agent4 复核测试、Agent3 同步版本号与注释，**P0 退出前**。

### 1.11 #11 ★ 覆盖率文件级排除 2 条——签字批准

| 文件 | 内容（Agent1 已逐行查看） | 裁决 | 失效条件 |
|---|---|---|---|
| `src/core/domain/throttle/GlobalRateLimiter.cpp` | 13 行；`Submit` 返回 0、`Drain` / `DiscardQueued` 返回空、`SetInFlightOrders` 只存值；app 层与其他 domain 代码均未调用 | **批准** | OMS-05 在 P3a 实现时删除该行排除；P3a 前任何代码不得调用 `Submit`（只读阶段本来不下单，CON-08） |
| `src/core/domain/marketdata/MarketDataLineAllocator.cpp` | 12 行；`Allocate` 返回空、`ReduceBudget` 返回 NotImplemented（06 Q-25 推迟）；app 层未调用 | **批准** | DAT-12 在 P1b 实现时删除该行排除 |

- **理由**：两条都是接口占位、无业务逻辑，不会让行覆盖 100% 虚高；行级 `TS_COV_EXCL` 0 处；Agent5 已独立评审并建议批准（验收报告 §4.2）。
- **签字**：Agent1，2026-11-29。已登记到 `TradingSystem/docs/manual-results.md`（TST-01.AC1 拆为两行：Linux 报告 + 排除清单评审 = PASS；Windows `coverage.ps1`（VS 行覆盖 + clang-cl 分支覆盖，RT-17）= 待执行），同时把分支覆盖改为实测 91.63%（D-12②）。TST-01 需求仍为"未完成"，直到 Windows 一行为 PASS。
- **附带要求**：`coverage-exclusions.txt` 中"待 Agent1 评审"改为"已批准（Agent1，2026-11-29，07 §1.11）"；`coverage.sh` 注释写明只跑 Unit + Int、不含 Fault（A3-04）。

### 1.12 #12 TD-PF 样本第二人复核

- **裁决**：**关闭**。Agent5 已复核 16 个正式样本、全部一致（验收报告 §6）。复核记录方式见 D-12④（本文 §3）：另建 `testdata/TD-PF/REVIEW.md`，样本文件不原地修改。

### 1.13 #13 Windows 侧全部未验证

- **裁决**：保留为 **P0 完全退出条件**（§4 的 W1、W2、W4），由孟军按验收报告 §10.2 在 Windows 上执行，Agent3 / Agent5 处理结果。本环境无法替代。

---

## 2. 变异测试：TST-04 的阶段与 17 个存活变异的处理

### 2.1 TST-04 是否属于 P0（核对 §7.2）

- §7.2 P0 行包含的测试需求是"TST-01/02/05/07/08/09 框架"，**没有 TST-04**；P3a 行含"TST-04（状态机、风控）"、退出标准③"变异清单全部被杀死"；P3b 行含"TST-04（再平衡）"。TST-04 本身的"阶段"列也是"P3a（状态机、风控）/ P3b（再平衡）"。
- 结论：**TST-04 的 < 5% 目标不是 P0 退出条件**，验收报告的判断正确。
- 另注：TST-04 基线要求"每个模块人工设计 ≥ 30 个变异点、全部杀死"。本次 PF-10 21 个、OMS-02 22 个，P3a / P3b 验收时须补足到每模块 ≥ 30（风控链届时另设），由 Agent5 / Agent4 在对应阶段做。

### 2.2 本轮的处理原则

17 个存活变异中有 12 个是"测试缺口 / 边界缺口"、5 个是"防御性冗余（正常调用顺序走不到）"。**本轮全部要求杀死**，理由：
1. 它们对应的是 **P0 需求**（PF-10、PF-20、PF-08、PF-07、CON-04）或规格书原文明写的条款（§4.2 第 13 行、CON-04②"且前缀与模式一致"、§4.4 第 11、18、22 行），不是 TST-04 才要求的；
2. 5 个"防御性冗余"所在的函数都是**公共纯函数**（`RebalancePlanner::Plan`、`ValuePortfolio`、`OrderStateMachine`、`CheckManagedAccounts`、`CheckPreConnect`），P1a 以后会有新的调用方（界面、OMS、真实券商适配），不能依赖"现在的调用顺序"；直接调用的测试每条只要几行；
3. 删除这些分支反而会让函数在新调用方下给出错误结果（例如 `CheckPreConnect(Replay)` 会报"前缀不符"），所以**不采用"删除不可达分支"**。

### 2.3 逐条决定

| 变异 | 归类（验收报告） | 决定 | 测试要点（预期值）| 任务 |
|---|---|---|---|---|
| M:PF10-07 缺口 `>` → `≥` | 边界缺口 | 杀死 | 缺口恰好 0 → **不**标 CASH_INSUFFICIENT（TD-PF-19） | A4-04 |
| M:PF10-09 买入需求不含手续费 | 测试缺口 | 杀死 | 不计手续费缺口 0、计手续费缺口 1 → 标 CASH_INSUFFICIENT（TD-PF-18） | A4-03 |
| M:PF10-10 已取 0 的成员仍承担 | 测试缺口（#4） | 杀死 + **Agent3 按 #4 改实现** | 算例 A（TD-PF-17）、算例 B（单元测试） | A4-01、A4-02、A3-01 |
| M:PF10-12 原因兜底 `≥1pp` → `>1pp` | 边界缺口 | 杀死 | C 类偏离恰好 1.000000 个百分点且成员无原因 → 取其他类原因（TD-PF-20） | A4-05 |
| M:PF10-14 冻结标的仍生成买单 | 防御性冗余 | 杀死 | 冻结标的有效权重 > 0 且低于目标 → 无该标的买单、原因含 FROZEN_SYMBOL | A4-06 |
| M:PF10-19 Q-04 扣减不封底 | 测试缺口 | 杀死 | 提升额 > C 类其他成员目标 → 该成员目标 0（不为负），说明中写出扣不完的金额 | A4-07 |
| M:PF20-03 开盘时刻仍冷却 | 边界缺口（低风险） | 杀死 | `Decide` 在下一交易日开盘时刻 = Emit | A4-09 |
| M:PF20-10 新事件不清除旧冷却 | 测试缺口 | 杀死 | 否决 → 扩大 → 新事件 → 同意 → 再命中（扩大不足 2pp）= Emit | A4-10 |
| M:PF20-14 冷却结束按日历日 | 测试缺口 | 杀死 | 事件在 01:00 ET 结束 → 当天开盘解除 | A4-11 |
| M:PF07-06 休市不使类别不可评估 | 防御性冗余 | 杀死 | 休市：只含 CASH 的 C 类 `classEvaluable = false`（A、B 也为 false） | A4-14 |
| M:PF08-01 锚点不含 Swing 股数 | 测试缺口 | 杀死 | Core 60 + Swing 40 时的锚点（§2.4 算例） | A4-13 |
| M:OMS-01 第 22 行不排除 PendingCancel | 防御性冗余 | 杀死 | PendingCancel + Cancelled + `atSessionClose = true` → 第 13 行、卖单含 RestoreProtectiveQty | A4-17 |
| M:OMS-15 PendingSubmit 也允许撤单 | 测试缺口 | 杀死 | PendingSubmit / ApiPending + 本系统撤单 → `legal = false`、row 0、状态不变 | A4-15 |
| M:OMS-18 第 18 行不标计划条目失败 | 测试缺口 | 杀死 | orderStatus = Inactive 路径 → 动作含 MarkPlanItemFailed（及 Alert） | A4-16 |
| M:CON-04 managedAccounts 不查前缀 | 防御性冗余 | 杀死 | Live 配置 "DU1234567" 且已列出 → 拒绝（账户与模式不符）；Paper 配置 "U1234567" 且已列出 → 拒绝 | A4-18 |
| M:CON-08 Replay 也做 CON-04① | 防御性冗余 | 杀死 | `CheckPreConnect({Replay, 账户空, 7496})` → OK | A4-19 |
| M:CON-09 "DU" 放宽为 "D" | 测试缺口 | 杀死 | Paper + "D1234567" → 拒绝；Live + "D1234567"（非 DU 开头）→ 通过前缀检查 | A4-20 |
| M:PF06-12、M:PF08-04 | **等价** | **接受**（Agent1 复核同意等价：前者 C 类内部 ±x 净流入不变；后者恰好 1.0000 时两种价位向上取整结果相同） | — | — |

**合计**：必须杀死 **17**；接受 **0**（另 2 个等价变异接受）；改代码删除不可达分支 **0**（M:PF10-10 有实现修改，但那是 #4 的算法修正，不是删分支）。

**验证**：Agent4、Agent3 两张清单都完成并合并后，由 **Agent5** 在新构建上重跑验收报告的 115 个变异（M:PF10-10 按 #4 的新实现重新定义："Z_k 成员仍留在 A_k 中"），要求 17 个全部被杀死，记入验收报告补充页。这是 §4 的 L4 条件。

### 2.4 Agent2 给出的 PF-08② 锚点算例（D-04，按 06 Q-08 公式）

公式：新锚点 = (旧锚点 × 旧 (Core + Swing) 股数 + 成交价 × 成交股数) ÷ 新 (Core + Swing) 股数，一次计算、四舍五入到 10⁻⁴。

| 情形 | 计算 | 预期锚点 | 变异 M:PF08-01（只用 Core 股数）会得到 | 止损价（Z = 5%，向上取到 0.01） |
|---|---|---|---|---|
| ① Core 60 + Swing 40，锚点 200.0000；**再平衡买入** 50 股 @300 | (200 × 100 + 300 × 50) ÷ 150 | **233.3333** | 245.4545 | 221.67 |
| ② Core 60 + Swing 40，锚点 200.0000；**波段（SwingStrategy）买入** 20 股 @250 | (200 × 100 + 250 × 20) ÷ 120 | **208.3333** | 212.5000 | — |
| ③ Core 60.5（含小数股）+ Swing 40，锚点 200.0000；再平衡买入 50 股 @300 | (200 × 100.5 + 300 × 50) ÷ 150.5 = 233.22259… | **233.2226** | 245.2489 | 233.2226 × 0.95 = 221.56147 → **221.57** |

（股数含 Core 的小数部分，Q-08 第 3 条。）

---

## 3. 缺陷 D-02..D-13 逐条确认

严重程度定义沿用验收报告 §8。"阻塞"= P0 退出（含"有条件通过"）前必须完成。

| 编号 | 严重程度（确认 / 调整） | 负责人 | 阻塞 P0 | 本轮任务 | 说明 |
|---|---|---|---|---|---|
| D-02 PF-10 6 个存活变异 | 主要（确认） | Agent4（测试 / 样本）；Agent3（#4 实现修改） | **是** | A4-01..A4-07、A3-01 | PF-10 是 P0 核心计算 |
| D-03 PF-20 3 个存活变异 | 主要（确认） | Agent4 | **是** | A4-09..A4-11 | |
| D-04 锚点 Core + Swing 未区分 | 主要（确认） | Agent4（预期值由本文 §2.4 给出） | **是** | A4-13 | 止损价在 P3a 直接下到券商 |
| D-05 OMS-02 / PF-07 测试缺口 | 一般（确认） | Agent4 | 否（截止 P3a 开始前） | A4-14..A4-17（**本轮一并做**） | 每条几行；本轮做完则提前关闭 |
| D-06 CON-04 测试缺口 | **主要（由一般上调）** | Agent4 | **是** | A4-18..A4-20 | CON-04② 原文"且前缀与模式一致"没有测试，属"会让错误逻辑漏过测试"；CON-04 逻辑是 P0 需求 |
| D-07 内置交易日历未交付 | 一般（确认） | Agent2 整理、Agent3 评审并按 IR-07 复制到 testdata | 否（截止 **P1a 开始前**） | 不在本轮清单 | 真实运行前必须有 |
| D-08 TWS 最小连接程序不存在 | 主要（确认） | Agent3 | **是**（本环境：交付源码与说明即满足 L6；完全退出：孟军实跑通过，W3） | A3-05 | 见 §4 |
| D-09 gcc Release `-Werror` 失败 | 轻微（确认） | Agent3 | 否（截止 P1a 前） | A3-06（本轮一并做） | |
| D-10 EX 断言偏弱 | 轻微（确认） | Agent4 | 否 | ① T03 方向反转：A4-12（本轮）；② EX-PF-15 保护单取 10 股：P3a（RSK-02）补 | |
| D-11 TD-PF 样本集不全 | 一般（确认），**按本裁决列为阻塞** | Agent4 编写；Agent5 第二人复核 | **是** | A4-01、A4-03、A4-04、A4-05、A4-08 | 与 D-02 同一批样本；§6.3 要求"三类同涨同跌" |
| D-12 文档 / 记录不一致 | 轻微（确认） | ①③ Agent3；② **Agent1（本轮已改）**；④ Agent4 | 否 | ① A3-02、③ A3-08、④ A4-23 | ④ 的裁决：复核记录另建 `testdata/TD-PF/REVIEW.md`（不列入 MANIFEST，与 README 相同）；样本文件不原地修改；TD-PF README 中"在 `second_review` 填姓名与日期"改为"在 REVIEW.md 登记"；`td-pf-07-core-target-negative`（v1）在 README 标"作废，不得作为依据" |
| D-13 trace.py 退出码不反映"未完成" | 轻微（确认） | Agent3 | 否（截止 P1a 前） | A3-07（本轮一并做） | 阶段退出判定一律以 `--strict` 或 summary.md 为准 |

---

## 4. P0 退出标准③与"有条件通过"的定义

### 4.1 Agent3 本轮对退出标准③（D-08）应交付的内容

本环境没有 TWS API 源码和 IB Gateway，Agent3 交付**可在 Windows 上编译运行的最小连接程序源码 + 构建运行说明**，并明确标注"**本环境未编译、未运行**"。具体要求（A3-05）：

1. **位置**：`src/infra/tools/ib_connect_smoke/`。拆成两部分：
   - `SmokeChecklist.h/.cpp`：**只用 C++ 标准库 + TradingCore**（不 include TWS 头文件），负责：参数解析与校验、调用 `ts::CheckPreConnect`（CON-04①，连接前）与 `ts::CheckManagedAccounts`（CON-04②，收到 managedAccounts 后、发出任何请求前）、回调顺序检查、错误码白名单（只允许 2104、2106、2158）、账户号脱敏（`ts::MaskAccountId`，只留后 4 位，TST-07）、退出码。这部分在 Linux 默认构建中**编译**（`-Werror`），证明至少语法与依赖正确。
   - `IbConnectSmoke.cpp`：TWS 相关部分，基于 TWS API 官方 C++ 接口（`EClientSocket`、`EReaderOSSignal`、`EReader`，EWrapper 用官方的 `DefaultEWrapper` 只重写需要的回调：`connectAck`、`managedAccounts`、`nextValidId`、`accountSummary`、`accountSummaryEnd`、`position`、`positionEnd`、`error`、`connectionClosed`）。只在 CMake 选项 `TS_BUILD_IB_SMOKE=ON`（默认 OFF）且给出 `TS_TWSAPI_DIR` 时构建；默认 Linux / Windows 构建不受影响，不改 `TS_BUILD_INFRA` 现状。
2. **流程**（= 退出标准③ + §8 第 4 项）：CON-04① → `eConnect` → 等待 managedAccounts 与 nextValidId（超时可配，默认 30 秒）→ CON-04②（不符：立即断开、日志、退出码非 0，断开前请求数 = 0）→ `reqAccountSummary`（NetLiquidation、TotalCashValue、AvailableFunds）→ `accountSummaryEnd` → `reqPositions` → `positionEnd` → 取消订阅 → `eDisconnect`。
3. **只读**：程序中不得出现 `placeOrder`、`cancelOrder`、`reqGlobalCancel`、`exerciseOptions` 等调用；Agent3 把该目录纳入 `static_checks.py forbidden-calls` 的扫描范围。
4. **输出**：日志文件（UTC 时间戳、TWS API 客户端版本、`serverVersion()`、`TwsConnectionTime()`、每个回调一行、账户号脱敏）；退出码：0 成功；2 配置 / CON-04① 拒绝；3 连接失败；4 CON-04② 不符；5 超时；6 出现白名单外的错误码。
5. **说明文档** `docs/ib-connect-smoke.md`（实现说明类）：TWS API ≥ 10.35.01 Stable 的获取与放置（`third_party/twsapi/` 原样放置，README 记版本、日期、SHA-256）、Intel 十进制库与 Protobuf 版本匹配（§8 第 3、4 项）、CMake 命令、运行参数（Gateway Paper 端口 4002 / TWS Paper 7497，`--mode paper`、账户号、clientId 7）、期望日志、反向检查（账户号改错 1 位 → 退出码 4）、交回给 Agent5 的内容。与验收报告 §10.3 一致，不重复的部分以该文档为准。

### 4.2 P0"有条件通过（Linux 范围）"的定义

**判定人**：Agent5 复验后在验收报告补充页给出，Agent1 确认。同时满足 L1–L7 时，P0 记为"**有条件通过（Linux 范围）**"：

| # | 条件 |
|---|---|
| L1 | `git clone` 干净检出后，`linux-gcc-debug` 与 `linux-clang-coverage` 两套预设构建 0 警告（`-Werror`）；全部测试（含本轮新增）通过；`--gtest_shuffle` + `--gtest_repeat` 稳定 |
| L2 | `scripts/coverage.sh` 门槛 PASS：domain / app 行覆盖 100%、分支 ≥ 90% / 85%，`TS_COV_EXCL` ≤ 30 处；文件级排除清单已签字（§1.11，已完成） |
| L3 | 19 个 P0 EX 场景全部通过；`trace.py --phase P0`：没有测试的验收点 0、没有需求编号的测试 0、失败 0 |
| L4 | Agent5 重跑变异：§2.3 的 17 个全部被杀死（M:PF10-10 按新实现重新定义） |
| L5 | TD-PF-17..21 由 Agent5 第二人复核一致（复核器按 #4 规则更新），记入 `testdata/TD-PF/REVIEW.md` 的复核结论由 Agent5 提供 |
| L6 | D-08 交付物齐全：程序源码、`docs/ib-connect-smoke.md`；`SmokeChecklist` 在 Linux 编译通过；forbidden-calls 检查覆盖该目录并 PASS |
| L7 | 阻塞缺陷 D-02、D-03、D-04、D-06、D-11 关闭（D-08 在本环境内按 L6 视为"交付待实测"） |

**有条件通过 ≠ P0 退出**。P0 正式退出还须满足以下 W 条件（全部在孟军的 Windows 电脑上 / 人工完成）：

| # | 条件 | 对应 |
|---|---|---|
| W1 | 验收报告 §10.2：Windows 干净检出构建（`msbuild … Release x64` 退出码 0）、全部测试 3 轮 shuffle 通过（同时验证 #10 的 MSVC 可移植 128 位） | 退出标准①、ARC-01.AC1、#10、#13 |
| W2 | RT-17 Windows 一半：`coverage.ps1`（VS 行覆盖 + clang-cl 分支覆盖）结论记录；不可行则按 TST-01④ 降级并记变更 | 退出标准②、TST-01.AC1 第 2 行 |
| W3 | 验收报告 §10.3：真实 IB Gateway（Paper）运行最小连接程序，退出码 0，日志中除 2104/2106/2158 外无错误码 | 退出标准③、D-08 关闭 |
| W4 | NFR-01.AC1 / AC2（冒烟、依赖清单）、NFR-08.AC2（参考机信息 + 统计值）、TST-05.AC1（本轮修复的代码评审：Agent1 / Agent5） | 追溯中 5 条"未完成"需求 |

**在有条件通过到正式退出之间**：不宣布 P0 退出，不开始依赖 TWS 的 P1a 开发；可以做不依赖 Windows 结果的准备工作（D-07 日历整理、P1a 测试设计、AQ-01 等）。任一 W 条件失败 → 回到修复轮，按缺陷流程处理。

---

## 5. 规格书变更（v1.2.3 → v1.2.4）

| 位置 | 原文 | 新文 | 来源 |
|---|---|---|---|
| 标题 | v1.2.3（冻结版 v1.2.1 + P0 澄清变更，2026-11-29） | v1.2.4（冻结版 v1.2.1 + P0 澄清与修复轮变更，2026-11-29） | — |
| ARC-05 需求列 | 乘除的中间结果用 128 位运算（MSVC 下封装 `_mul128`/`_umul128`） | 乘除的中间结果用 128 位运算（GCC / Clang 用 `__int128`；MSVC 用纯 C++ 可移植 128 位实现，结果须与 `__int128` 逐值一致并有比对测试；以后可在同一接口下换成编译器内建函数，语义不变） | #10 |
| §10 | — | 新增 v1.2.4 一行 | — |

关联测试"需复核"：Unit_ARC_05.T95、T96（A4-21）；Unit_TST_02.T01（版本号，A4-22）。按 06 C-07 的规则，`SpecVersion()` 同步为 "1.2.4"——本轮因文件分工，`BuildInfo` 由 Agent3 改（A3-02）、`Unit_TST_02.T01` 由 Agent4 改（A4-22），两者须在同一次合并中落地。

---

## 6. 其他记录

- **AQ-01**（新增待议项）：PF-10③ 中 CASH 是否以"不低于现金缓冲"为下限参与承担（§1.5）。Agent2，P3b 前。
- **#7 后续**：已知指数代码清单改为数据驱动。Agent2 / Agent3，P1a 前。
- **#1–#3 后续**：P3a 第 1 周裁决（§1.1–1.3）。
- **D-07**：日历数据文件，Agent2 / Agent3，P1a 前。
- **Agent5 复验**（不在两张清单中）：两张清单完成并合并后，按 §4.2 做 L1–L5 复验、更新复核器与变异清单、TD-PF-17..21 第二人复核、更新 `docs/manual-results.md` 与验收报告补充页。
- **Agent5 工具存档**：验收报告提到的复核器与变异清单已在 `scripts/verification/` 入库（commit 85d99e7），作为 TST-04"结果存档"的一部分保留。

---

## 7. Agent4 本轮任务清单（只改 `tests/` 与 `testdata/`；23 条）

通用要求：每个新测试带需求编号标注（`Trace` / `RecordProperty("req", …)`）；TD-PF 新样本按 TST-07 新增文件（不改旧文件），`expected` 逐字段写全（Q-27 第 7 条），`reviewed_by = "Agent4"`，更新 `testdata/MANIFEST.sha256`；新样本由 `RunTdPf` 驱动。预期值必须按本文与 06 手算，不得用被测代码的输出反填。本轮**没有接口变更**，所有测试都只用现有公共接口。

| # | 内容 | 对应 |
|---|---|---|
| A4-01 | 新增 **TD-PF-17**（多轮负值扣减）= §1.4 算例 A，全字段；新增 `Unit_PF_10` 测试运行它（注：在 A3-01 合并前，按现行实现会失败，属预期） | #4、M:PF10-10、D-02、D-11 |
| A4-02 | `Unit_PF_10` 新增单元测试：§1.4 算例 B（X 20 / Y 40 / Z 40）→ Z `core_target_final` = 2,000.0000、X / Y = 0 | M:PF10-10、D-02 |
| A4-03 | 新增 **TD-PF-18**（手续费造成缺口）：Target 50/50/0；SPY 100 股 @495、NVDA 100 股 @500、自由现金 995、缓冲 500；FakeFeeEstimator 每单 1.00、每股 0。预期：净值 100,495；SPY 买 1 股 495、费 1.00；NVDA d = 0.495 → INTEGER_SHARES；CASH 目标 0 → 提升到 500；缺口 = 496 − 495 = **1 > 0** → SPY 与 A 类原因 {CASH_INSUFFICIENT}；计划后 CASH 499 | M:PF10-09、Q-17、D-02、D-11 |
| A4-04 | 新增 **TD-PF-19**（缺口恰好为 0）：同 A4-03 但手续费 0 → 缺口 = 495 − 495 = **0** → **不**标 CASH_INSUFFICIENT；计划后 CASH 500 | M:PF10-07、D-02、D-11 |
| A4-05 | 新增 **TD-PF-20**（偏离恰好 1 个百分点）：净值 100,000；Target 40/30/30；A：高价股 Core 19.5 股 @2,000 = 39,000（d = 0.5 → INTEGER_SHARES）；B：1 个标的 Core 300 股 @100 = 30,000；C：只有 CASH（权重 100），自由现金 31,000。预期：空计划；A 偏离 1.000000pp、原因 {INTEGER_SHARES}；**C 偏离 1.000000pp、成员无原因 → 类别原因取其他类并集 = {INTEGER_SHARES}** | M:PF10-12、Q-27⑥、D-02、D-11 |
| A4-06 | `Unit_PF_10` 新增：直接构造 `EffectiveTarget`，冻结标的仍有权重 > 0 且低于目标 → 计划中无该标的买单、原因含 FROZEN_SYMBOL | M:PF10-14、§4.2 第 13 行 |
| A4-07 | `Unit_PF_05` 新增：`AllocateClassTarget(C, 400.0000, {TLT 50%, CASH 50%}, 缓冲 500)` → TLT 0.0000（不为负）、CASH 500.0000、`raisedToCashBuffer = true`、说明中含扣不完的 100.0000 | M:PF10-19、Q-04③ |
| A4-08 | 新增 **TD-PF-21**（三类同跌）：TD-PF-08 的同跌版本（持仓相同、价格统一下跌，各类仍在目标）→ 空计划；预期值手算 | D-11、§6.3 |
| A4-09 | `Unit_PF_20` 新增：2026-03-09 10:00 ET 生成、10:05 否决；`Decide` 在 2026-03-10 09:30:00 ET（13:30:00 UTC）、同一 magnitude → **Emit**；09:29:59 ET → SuppressedCooldown | M:PF20-03、Q-14③ |
| A4-10 | `Unit_PF_20` 新增：e1 5.2pp 生成 → 否决（冷却）→ 7.3pp → Emit → `OnEventRaised(e2, 7.3pp)` → e2 **同意** → 之后 5.5pp 命中（< 5.2 + 2 且 < 7.3 + 2）→ **Emit**（旧冷却已在 e2 生成时清除，同意不产生新冷却） | M:PF20-10、Q-14② |
| A4-11 | `Unit_PF_20` 新增：事件在 2026-03-11 01:00 ET（05:00 UTC）被否决 → 所属交易日 2026-03-10（04:00 为界）→ 冷却在 **2026-03-11 09:30 ET（13:30 UTC）** 解除：13:30:00 UTC → Emit、13:29:59 UTC → SuppressedCooldown（变异会延到 03-12） | M:PF20-14、Q-14③、ARC-03 |
| A4-12 | 改 `Unit_PF_20.T03` 的"方向反转"一行：用带符号偏离 −7.2pp 的组合经触发器计算出命中（magnitude = 72,000），再经 `Decide` 断言 Emit；不再与前一行输入相同 | D-10① |
| A4-13 | `Unit_PF_08` 新增：§2.4 的三个锚点算例（233.3333、208.3333、233.2226）与止损价 221.67 / 221.57 | M:PF08-01、D-04、Q-08 |
| A4-14 | `Unit_PF_07` 新增：休市快照 → `ValuePortfolio` 的 `classEvaluable` 三类均为 false，其中 C 类只含 CASH | M:PF07-06、PF-08④、D-05 |
| A4-15 | `Unit_OMS_02` 新增：PendingSubmit、ApiPending 收到"本系统发出撤单" → `legal = false`、`tableRow = 0`、状态不变（第 11 行反例，Q-19#5） | M:OMS-15、D-05 |
| A4-16 | `Unit_OMS_02` 新增 / 加断言：工作状态收到 orderStatus = Inactive → 第 18 行，动作含 MarkPlanItemFailed 与 Alert（卖单另含恢复保护单） | M:OMS-18、D-05 |
| A4-17 | `Unit_OMS_02` 新增：PendingCancel 收到 Cancelled 且 `atSessionClose = true`（卖单）→ 第 13 行、动作含 RestoreProtectiveQty、不按第 22 行处理 | M:OMS-01、D-05 |
| A4-18 | `Unit_CON_04` 新增：`CheckManagedAccounts`：Live + "DU1234567" 且 managedAccounts 列出该号 → 拒绝；Paper + "U1234567" 且已列出 → 拒绝 | M:CON-04、CON-04②、D-06 |
| A4-19 | `Unit_CON_04` 新增：`CheckPreConnect({Replay, 账户空, 端口 7496})` → OK | M:CON-08、Q-21、D-06 |
| A4-20 | `Unit_CON_04` 新增：`CheckPreConnect({Paper, "D1234567", 7497})` → 拒绝；`{Live, "D1234567", 7496}` → 通过前缀检查 | M:CON-09、CON-04①、D-06 |
| A4-21 | ARC-05"需复核"：复核 `Unit_ARC_05.T95/T96` 是否覆盖 `MulDiv`、`MulAddDiv`、`CompareProducts`、`DivRound` 全部取整模式在以下取值的逐值比对：int64 最大 / 最小值附近、负除数、商溢出 int64（须抛异常）、0.5 边界；缺的补上。复核结论写在测试文件注释中 | #10、ARC-05 |
| A4-22 | `Unit_TST_02.T01`：`SpecVersion() == "1.2.4"` | #10、C-07 |
| A4-23 | `testdata/`：新建 `TD-PF/REVIEW.md`（登记 Agent5 对 16 个样本的复核结论，引用验收报告 §6；TD-PF-17..21 记"待第二人复核"）；改 `TD-PF/README.md`（复核记录写 REVIEW.md、不原地改样本；v1 草稿 TD-PF-07 标"作废，不得作为依据"）；`MANIFEST.sha256` 加入 TD-PF-17..21（REVIEW.md 与 README 一样不列入） | D-12④、TST-07 |

---

## 8. Agent3 本轮任务清单（只改 `src/`、`scripts/`、CMake 文件、`docs/` 中的实现说明；另经本裁决授权改根目录 `README.md` 与 `coverage-exclusions.txt`；9 条）

| # | 内容 | 对应 |
|---|---|---|
| A3-01 | 按 §1.4 规则重写 `RebalancePlanner.cpp` 的 PF-10③：先用精确有理数（128 位比较，不取整）迭代确定承担集合 S，再对 S 每个成员一次 `MulDiv` 取整扣减；更新头文件 / 函数注释（引用 07 §1.4）。不改接口。要求：现有全部测试与 16 个 TD-PF 样本仍通过；合并 Agent4 的 A4-01、A4-02 后两者通过 | #4、M:PF10-10、D-02 |
| A3-02 | 版本同步 v1.2.4：`common/BuildInfo.h/.cpp` 的 `SpecVersion()` = "1.2.4"；`CMakeLists.txt` 的 DESCRIPTION；`TradingSystem/README.md` 更新（规格书版本、当前阶段 = P0 修复轮、删掉"`.cpp` 为空实现"等过时说法） | #10、C-07、D-12① |
| A3-03 | `Int128.h` / `Int128Portable.h` 注释改为引用 ARC-05（v1.2.4）的新措辞；不改逻辑 | #10 |
| A3-04 | `coverage-exclusions.txt` 两行的"待 Agent1 评审"改为"已批准（Agent1，2026-11-29，07 §1.11）"并写明失效条件；`scripts/coverage.sh`（及 `coverage.ps1`）注释写明只运行 Unit + Int、不含 Fault 的原因 | #11 |
| A3-05 | 最小连接程序（§4.1 全部要求）：`src/infra/tools/ib_connect_smoke/`（`SmokeChecklist.*` 进 Linux 默认构建并 `-Werror` 通过；`IbConnectSmoke.cpp` 仅在 `TS_BUILD_IB_SMOKE=ON` 时构建）、CMake 选项与 `TS_TWSAPI_DIR`、`static_checks.py forbidden-calls` 覆盖该目录、`docs/ib-connect-smoke.md`；文件头与文档标注"本环境未编译、未运行（无 TWS API / IB Gateway）" | D-08、退出标准③ |
| A3-06 | gcc Release `-Werror`：对 GCC ≥ 12 的 Release / RelWithDebInfo 局部关闭 `-Warray-bounds`（写明是 GCC 已知误报），新增 `linux-gcc-release` 预设并实际构建 + 跑全部测试 | D-09 |
| A3-07 | `scripts/trace.py` 新增 `--strict`：存在跳过 / 待执行 / 待评审项或未完成需求时退出码非 0；`trace.ps1` / `ci.ps1` 增加阶段退出用的 `-Strict` 开关；平时流水线行为不变 | D-13 |
| A3-08 | `docs/p0-implementation-notes.md` 增加"修复轮"一节：#4 算法修改、本轮全部改动；把"干净构建通过"改为写明是哪种构建，以后一律以 `git clone` 后的目录验证 | D-12③ |
| A3-09 | 收尾验证（在 Agent4 的 23 条合并之后做）：`git clone` 干净检出，gcc / clang 两套预设构建 0 警告、全部测试通过（含 shuffle / repeat）、`coverage.sh` 门槛、`static_checks.py all`、`trace.py --phase P0`（另跑一次 `--strict`，预期因 Windows / 人工项非 0），结果写入实现说明；交 Agent5 复验 | §4.2 L1–L3、L6 |

**两张清单的边界**：Agent4 只动 `tests/**`、`testdata/**`；Agent3 只动 `src/**`、`scripts/**`、`CMakeLists.txt` / `CMakePresets.json` / `cmake/**`、`coverage-exclusions.txt`、`README.md`、`docs/p0-implementation-notes.md`、`docs/ib-connect-smoke.md`。没有同一个文件出现在两张清单中。唯一的时间耦合：A4-01 / A4-02 依赖 A3-01 才能通过，A4-22 与 A3-02 须同时合并——两者都可以并行编写，最后由 A3-09 统一验证。`docs/manual-results.md` 与验收报告由 Agent5（及 Agent1 签字项）维护，两张清单都不改。

签名：Agent1，2026-11-29
