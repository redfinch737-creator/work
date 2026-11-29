# TD-PF 样本第二人复核记录（§6.3"手工编写 + 第二人复核"）

- 依据：07-p0-fix-round-decisions §1.12、§3 D-12④（复核记录另建本文件；样本文件不原地修改；本文件与 README 一样**不列入** `MANIFEST.sha256`）。
- 登记方式：每次复核追加一节（不改旧节），写明复核人、日期、方法、对象（文件名 + 当时的 SHA-256 前 12 位，可从 `MANIFEST.sha256` 查到全值）、结论。
  样本要改只能新增版本文件（如 `.v2.json`），旧版本的复核结论保留。
- 建立：Agent4，2026-11-29（只登记 Agent5 已给出的结论；TD-PF-17..21 的复核结论由 Agent5 填写，07 §4.2 L5）。

## 1. 2026-11-29 · Agent5 · TD-PF-01..16（16 个正式样本）

- 方法与命令：见验收报告 `docs/p0-acceptance-report.md` §6.1（Python `fractions` 独立复核器，不读被测代码，逐字段比较；
  复核器自检 214 次扰动全部检出）。复核器存档：`scripts/verification/tdpf_recalc.py`；结果：`scripts/verification/tdpf-result.txt`。
- 结论：**一致 16，不一致 0**（验收报告 §6.2）。16 个正式样本可以作为 PF-10.AC1 的依据。

| 样本文件 | SHA-256（前 12 位，复核时） | 结论 |
|---|---|---|
| td-pf-01-regular.json | 126fd37ffe36 | 已复核，一致 |
| td-pf-02-one-share.json | 29c32b8ea188 | 已复核，一致 |
| td-pf-03-high-price-brka.json | 1d39aea5421f | 已复核，一致 |
| td-pf-04-zero-cash-with-fees.json | 1540cd3ab5db | 已复核，一致 |
| td-pf-05-empty-class.json | d529a6805fc9 | 已复核，一致 |
| td-pf-06-core-insufficient.json | 67ac70097685 | 已复核，一致 |
| td-pf-07-core-target-negative.v2.json | b385faba60e8 | 已复核，一致 |
| td-pf-08-all-classes-up.json | e10fb473bcf8 | 已复核，一致 |
| td-pf-09-target-0-0-100.json | 129bc9b61dd6 | 已复核，一致 |
| td-pf-10-fractional-shares.json | d448377210b4 | 已复核，一致 |
| td-pf-11-frozen-symbol.json | fdd07b26b895 | 已复核，一致（含有效目标 40/18/42，Q-16 独立核算） |
| td-pf-12-swing-sold-layer-cash.json | 6db2aac1aa33 | 已复核，一致 |
| td-pf-13-intraday-quota-sold.json | dc827a6959ce | 已复核，一致 |
| td-pf-14-net-liq-deviation.json | 5eb9ae84539f | 已复核，一致 |
| td-pf-15-cash-insufficient.json | ef9112025e01 | 已复核，一致 |
| td-pf-16-cash-buffer-raise.json | e684b6672c17 | 已复核，一致 |
| td-pf-07-core-target-negative.json（v1） | — | 不复核：草稿骨架，**作废，不得作为依据**（README 已标注） |

对象指纹：上表 SHA-256 取自本轮修改前的 `MANIFEST.sha256`（验收报告构建号 9adcf5a 之后 TD-PF-01..16 未修改；本轮只新增文件），Agent4 已核对与文件内容一致。

补充（07 §1.4）：#4 的新规则（承担集合 + 一次取整）在只有一轮扣减时与旧实现逐位相同，所以上述 16 个样本的结论不受影响。

## 2. TD-PF-17..21（P0 修复轮新增）· **待第二人复核**

- 编写与手算：Agent4，2026-11-29（`reviewed_by = "Agent4"`；计算过程写在各文件 `calculation` 中）。
- 复核人：Agent5（07 §4.2 L5；复核器须先按 07 §1.4 的 #4 规则更新）。

| 样本文件 | 场景 | 状态 |
|---|---|---|
| td-pf-17-multi-round-negative-deduction.json | 07 §1.4 算例 A（多轮负值扣减） | 已复核，一致（Agent5，2026-11-29，SHA-256 前 12 位 b632f989f0ab；见 docs/p0-reverification-report.md §6） |
| td-pf-18-fee-causes-cash-gap.json | 手续费造成缺口 1 | 已复核，一致（Agent5，2026-11-29，SHA-256 前 12 位 d33b24487ce0；见 docs/p0-reverification-report.md §6） |
| td-pf-19-cash-gap-exactly-zero.json | 缺口恰好 0 | 已复核，一致（Agent5，2026-11-29，SHA-256 前 12 位 fcf2612b2e1c；见 docs/p0-reverification-report.md §6） |
| td-pf-20-deviation-exactly-1pp.json | 偏离恰好 1 个百分点 | 已复核，一致（Agent5，2026-11-29，SHA-256 前 12 位 51aae896bdbe；见 docs/p0-reverification-report.md §6） |
| td-pf-21-all-classes-down.json | 三类同跌 | 已复核，一致（Agent5，2026-11-29，SHA-256 前 12 位 290b6a295f5c；见 docs/p0-reverification-report.md §6） |

Agent4 给复核人的说明：

1. TD-PF-17：现存复核器 `tdpf_recalc.py` 按旧的"每轮取整"规则计算，会报 Z、W 为 8,249.9999 / 99 股——这正是 07 §1.4 预言的旧算法结果，
   不是样本错误；按 #4 规则更新复核器后应为 8,250.0000 / 100 股。TD-PF-18..21 用现存复核器核对一致（Agent4 自查，不代替第二人复核）。
2. TD-PF-18 / 19 的 NVDA 价格为 495.05（07 原文为 500），原因见两个文件 `calculation` 第 2 条与 README，待 Agent1 确认。
