# 系统测试报告：P0 / 构建号 9adcf5a（git HEAD，main）/ 2026-11-29

> 报告人：Agent5（系统测试与验收负责人，未参与开发）
> 格式：规格书 TST-09②（阶段、构建号、环境、执行的 EX 场景编号、通过 / 失败、缺陷编号、对账结果、未覆盖项及原因），版式按 `docs/p0-worklist.md` §7。
> 依据：规格书 v1.2.3（`03-requirements-spec-v1.2.md`）、`06-p0-clarifications.md`（第一轮 Q-01..Q-33、第二轮 C-01..C-08、IR-01..IR-07）、`05-freeze-record.md`。
> 做法：不采信任何人的报告，所有数字都是本人在临时副本中重新执行得到的。没有修改仓库中的产品代码、测试、样本或其他文档，没有 git commit。

---

## 0. 结论（一句话）

**P0 在本环境范围内暂不能判定通过**：版本库的干净检出无法构建（缺陷 D-01：`.gitignore` 的 `config/` 规则把 `src/core/domain/config/` 下 4 个源文件挡在了版本库外，违反 P0 退出标准①）。
把这 4 个文件补上后（即用 Agent3 的工作目录构建），gcc / clang 两套预设构建 0 警告、411 个测试全部通过且稳定、行覆盖 100%、追溯无缺口、19 个 P0 极端场景都有按"预期结果"断言的测试、16 个 TD-PF 样本复核全部一致——
因此 **D-01 修复并按本报告 §2 复验通过后，本环境内的各项可以判定通过**；其余退出项（Windows 构建、Windows 分支覆盖、真实 IB Gateway 连接、Agent1 评审）须在孟军的 Windows 电脑上 / 由人工完成。

另外，手工变异测试的非等价存活率为 **15.0%（17 / 113）**，高于 TST-04 的 5% 目标（TST-04 本身在 P3a / P3b 验收，不是 P0 退出条件，但说明 PF-10、PF-20、PF-08 等模块有一批边界没有测试，见 D-02..D-06）。

### 一页摘要

| 项 | 实际结果 |
|---|---|
| 干净检出（`git clone` 后按 README 构建） | **失败**：gcc、clang 两套预设都报 `domain/config/TradingConfig.h: No such file`（D-01） |
| 工作目录副本（= HEAD + 被忽略的 4 个文件）从零构建 | gcc 13.3 Debug、clang 18.1 覆盖率预设：退出码 0，**0 警告**（`-Werror`） |
| 测试 | 411 个：unit 391 / int 16 / fault 4 / stress 0 / sys 0（预设禁用）；**通过 411、失败 0、跳过 0**；gcc、clang 各连续 3 次全过；`--gtest_shuffle` 3 个种子 + 20 轮随机重复全过 |
| 额外构建 | 可移植 128 位（`-DTS_INT128_FORCE_PORTABLE`）411 全过；ASan + UBSan 411 全过、无报错；clang Release 411 全过；gcc Release 在 `-Werror` 下**编译失败**（GCC 13 `-Warray-bounds` 误报，D-09），关掉 `-Werror` 后 411 全过 |
| 覆盖率（`scripts/coverage.sh`） | domain 行 2662/2662 = **100%**、分支 1796/1960 = **91.63%**；app 行 328/328 = **100%**、分支 174/200 = **87.00%**；`TS_COV_EXCL` 0 处；门槛 PASS（与 Agent3 报告一致） |
| `static_checks.py all` | 9 项全部 PASS（其中 includes 的 TradingApp 部分、calendar-copy 因无源码 / 未交付而跳过） |
| `trace.py --phase P0` | 缺口 0、未标需求的测试 0、失败 0；跳过 / 待执行 9 项；30 条 P0 需求中 25 条完成，5 条未完成（ARC-01、NFR-01、NFR-08、TST-01、TST-05，都在等 Windows / 人工） |
| 手工变异测试 | 115 个变异：杀死 96、存活 19（其中 2 个确认等价）→ 非等价存活 17 / 113 = **15.0%**（目标 < 5%，**未达标**） |
| TD-PF 第二人复核 | 16 个正式样本**全部一致（16 / 16）**，共比较 960 个字段；TD-PF-07 v1 为草稿（不被测试使用），不作复核对象 |
| P0 EX 场景 | 19 / 19 有测试、断言对应"预期结果"列、全部通过（2 处断言偏弱，见 §7） |
| 缺陷 | 共 13 个：严重 1（D-01）、主要 4（D-02、D-03、D-04、D-08）、一般 4（D-05、D-06、D-07、D-11）、轻微 4（D-09、D-10、D-12、D-13） |

---

## 1. 执行环境

| 项 | 值 |
|---|---|
| 系统 | 云端 Linux 容器（Ubuntu 24.04），2 核；**无** Windows、MSVC、Qt、IB Gateway（05 冻结记录第 3 节） |
| 编译器 / 工具 | g++ 13.3.0、clang 18.1.3、CMake 3.28.3、Ninja、llvm-cov / llvm-profdata 18、Python 3 |
| 依赖 | GoogleTest v1.15.2、nlohmann/json v3.11.3（FetchContent 从 GitHub 拉取；需要网络） |
| 被测版本 | `/home/claude/work` 的 main 分支 HEAD `9adcf5a`（工作区 clean） |
| 临时副本 | `/tmp/a5-verify`（`git clone` 干净检出）、`/tmp/a5-ws/TS`（工作目录副本，已删 build / profraw / `__pycache__`）、`/tmp/a5-mut`（变异测试专用）、`/tmp/a5-tools`（本人的复核脚本，不在仓库中） |
| 范围 | 只验 TradingCore（domain + app）、Fake、测试与脚本；TradingInfra / TradingApp 在 P0 是占位 |

---

## 2. 干净构建（验收内容 1）

### 2.1 从版本库干净检出（按 README）

```bash
git clone /home/claude/work /tmp/a5-verify && cd /tmp/a5-verify/trading-system/TradingSystem   # 没有 build 目录
cmake --preset linux-gcc-debug && cmake --build --preset linux-gcc-debug --parallel
cmake --preset linux-clang-coverage && cmake --build --preset linux-clang-coverage --parallel
```

结果：两套预设配置成功、**编译失败**（退出码 1）：

```
src/core/app/RebalanceMonitor.h:26:10: fatal error: domain/config/TradingConfig.h: No such file or directory   (gcc)
src/core/app/RebalanceMonitor.h:26:10: fatal error: 'domain/config/TradingConfig.h' file not found           (clang)
```

原因：`git status --ignored` 显示 `trading-system/TradingSystem/src/core/domain/config/` 被忽略；`git check-ignore -v` 指向
`TradingSystem/.gitignore:36: config/`（本意是忽略含账户号的运行时配置目录，但这条规则没有锚定到仓库根，连源码目录 `domain/config/` 也一起忽略了）。
`ConfigCodec.h/.cpp`、`TradingConfig.h/.cpp` 4 个文件从未进入版本库。对比工作目录与干净检出：除 build 产物外，**只差这 4 个文件**。→ 缺陷 **D-01**。

Agent3 报告中的"干净构建通过"是在工作目录（有这 4 个文件）上做的，不是干净检出。

### 2.2 工作目录副本从零构建（用于继续验收）

```bash
cp -r /home/claude/work/trading-system/TradingSystem /tmp/a5-ws/TS && cd /tmp/a5-ws/TS && rm -rf build default.profraw scripts/__pycache__
cmake --preset linux-gcc-debug && cmake --build --preset linux-gcc-debug --parallel          # 2 分 22 秒
cmake --preset linux-clang-coverage && cmake --build --preset linux-clang-coverage --parallel
```

| 预设 | 退出码 | 警告数（`-Werror`） |
|---|---|---|
| linux-gcc-debug（g++ 13.3） | 0 | 0 |
| linux-clang-coverage（clang 18.1） | 0 | 0 |

### 2.3 补充构建（Agent5 额外做的，规格书未强制）

| 构建 | 命令要点 | 结果 |
|---|---|---|
| 可移植 128 位（模拟 MSVC 分支） | `-DCMAKE_CXX_FLAGS=-DTS_INT128_FORCE_PORTABLE` | 构建 0 错误；411 全过（证实 Agent3 的说法） |
| ASan + UBSan | `-fsanitize=address,undefined -fno-sanitize-recover=undefined`，RelWithDebInfo | 411 全过，无越界 / 未定义行为报告（需关 `-Werror`，原因同下） |
| clang Release | `-DCMAKE_BUILD_TYPE=Release` | 0 警告；411 全过 |
| gcc Release | `-DCMAKE_BUILD_TYPE=Release` | **`-Werror` 下编译失败**：`OrderStateMachine.cpp` 等处 GCC 13 `-Warray-bounds` 误报（`__builtin_memmove ... out of the bounds`）；关 `-Werror` 后 5 条警告、411 全过 → D-09 |

---

## 3. 测试（验收内容 2）

| 命令 | 结果 |
|---|---|
| `ctest --test-dir build/linux-gcc-debug -L unit` / `-L int` / `-L stress` / `-L fault` | 每层 1 个 ctest 入口，全部通过；`-L sys` 为 "Not Run (Disabled)"（预设禁用，符合 TST-02：系统层用 Paper） |
| `TradingTests --gtest_filter=Unit_*` / `Int_*` / `Fault_*` / `Stress_*` | 391 / 16 / 4 / 0 个，全部 PASSED |
| gcc 与 clang 各运行 3 次 `TradingTests` | 6 次均为 `411 tests ... PASSED 411`，每次约 0.9–1.0 秒；失败 0、跳过 0、DISABLED 0 |
| `--gtest_shuffle --gtest_random_seed=12345 / 777 / 20261129` | 3 次全部 411 通过 |
| `--gtest_repeat=20 --gtest_shuffle` | 20 轮全部 411 通过 |

结论：没有偶发失败，没有测试间顺序依赖；单元层远小于 2 分钟（TST-02①）。仓库中没有 `GTEST_SKIP` / `DISABLED_`（5 个 SKIP 已按 06 解除）。

---

## 4. 覆盖率与追溯（验收内容 3）

### 4.1 覆盖率

```bash
scripts/coverage.sh --no-build      # 已用 linux-clang-coverage 构建；运行 Unit_* 与 Int_*，llvm-cov 只统计 src/core/domain 与 src/core/app
```

| 层 | 行 | 分支（门槛） | 函数 |
|---|---|---|---|
| domain | 2662/2662 = **100.00%** | 1796/1960 = **91.63%**（≥ 90%） | 407/407 = 100% |
| app | 328/328 = **100.00%** | 174/200 = **87.00%**（≥ 85%） | 70/70 = 100% |
| llvm-cov TOTAL | 3109 行，未覆盖 0 | 2160 个分支，未覆盖 190（91.20%） | 477/477 |

`coverage_gate.py`：`TS_COV_EXCL` 0 处（上限 30），门槛 PASS，退出码 0。**与 Agent3 报告（p0-implementation-notes §6）一致**。
小出入：`docs/manual-results.md` 的 TST-01 行写"分支 91.51%"，实测与实现说明均为 91.63%（D-12）。

### 4.2 覆盖率排除清单评审（2 条文件级排除）

| 文件 | 内容 | 意见 |
|---|---|---|
| `domain/throttle/GlobalRateLimiter.cpp` | 13 行，Submit / Drain / DiscardQueued 均为空操作 | **合理**。OMS-05 在 P3a 验收；ARC-07⑤ 在 P0 只要求接口；ARC-07 的 P0 验收点（错误码表、合约区分、配置迁移）不涉及它。P3a 实现时必须删除这条排除 |
| `domain/marketdata/MarketDataLineAllocator.cpp` | 12 行，Allocate 返回空、ReduceBudget 返回 NotImplemented | **合理**。06 Q-25 已推迟到 P1b；`static_checks.py stubs` 也只允许它保留 NotImplemented |

两条都带理由、都是"接口占位、无业务逻辑"，不会让 100% 虚高；行级排除 0 处。TST-01 验收点还要求"排除清单有 Agent1 评审记录"——Agent5 的意见是**可以批准**，仍需 Agent1 签字（manual-results.md 中 TST-01.AC1 现为"待评审"）。
另：`coverage.sh` 只跑 Unit + Int，不含 Fault；这不影响门槛（Fault 测的是 Fake 与启动序列），建议在脚本注释中写明。

### 4.3 静态检查与追溯

```bash
python3 scripts/static_checks.py all --results build/trace/static-checks.tsv          # 退出码 0
ctest --test-dir build/linux-gcc-debug -L "unit|int|fault"                              # 生成 test-results/*.xml
python3 scripts/trace.py --spec ../03-requirements-spec-v1.2.md --phase P0 --out build/trace \
  --results build/trace/static-checks.tsv --results docs/manual-results.md \
  build/linux-gcc-debug/test-results/{unit,int,fault}.xml                              # 退出码 0
```

| 检查 | 结果 |
|---|---|
| static_checks：includes / keywords / no-sleep / forbidden-calls / licenses / accounts / stubs / calendar-copy | 全部 PASS；includes 的 TradingApp 部分（ARC-01.AC2 第二部分、AC3）因 `src/app` 无源码跳过；calendar-copy 因内置日历未交付跳过（D-07） |
| TD 数据清单（TST-07） | 本人用 `sha256sum -c testdata/MANIFEST.sha256` 独立核对：54 个文件全部 OK；README 不在清单内（合理） |
| trace：没有测试的验收点 | 无 |
| trace：没有需求编号的测试 | 无 |
| trace：失败 | 无 |
| trace：跳过 / 待执行 / 待评审 | 9 项：ARC-01.AC1（Windows msbuild）、ARC-01.AC2 / AC3 的 TradingApp 部分、calendar-copy、NFR-01.AC1 / AC2、NFR-08.AC2、TST-01.AC1（待 Agent1 评审）、TST-05.AC1（代码评审） |
| 需求完成情况 | 30 条 P0 需求 25 条"完成"；ARC-01、NFR-01、NFR-08、TST-01、TST-05 "未完成"——**与 Agent3 报告一致**；19 个 P0 EX 场景全部"完成" |
| 推迟的验收点（Q-29） | ARC-03.AC4 → P1a、ARC-04.AC3 → P3a、NFR-04.AC2 → P2，均未计入 P0（正确） |

注意：`trace.py` 在有 9 项"跳过 / 待执行"、5 条需求未完成时退出码仍为 0（按其设计，0 只表示"无缺口"），`ci.ps1` 因此会显示成功（D-13）。

---

## 5. 测试质量抽查与手工变异测试（验收内容 4）

### 5.1 断言核对（对照规格书与 06 裁决）

| 模块 | 抽查结论 |
|---|---|
| PF-10 再平衡计划 | **强**。`RunTdPf` 对每个 TD-PF 样本逐字段比较（条目、类别、成员，金额 10⁻⁴、比例 10⁻⁶，符合 Q-27），另有 Q-07 精确 floor / ceil（4.999996 → 4 股；−5.000004 → 6 股）、最小交易额"严格小于"、Q-18 手续费表等算例。弱点：没有"多轮负值扣减""手续费恰好造成现金缺口""缺口恰好为 0""偏离恰好 1 个百分点"的样本（见 5.3） |
| PF-06 触发器 | **强**。4.99 / 5.00 / 5.01、9.99% / 10.00% 边界、C-01 精确整数比较（4,999.9999 vs 5,000 不命中）、Q-11、Q-13、季度 / 月度顺延与补评估、休市 1 小时 0 事件且带对照组（T20）——都是值断言，不是"不报错" |
| PF-20 抑制与冷却 | **较强**。规则 1–8 各有测试，EX-PF-05、C-05 两个边界（15:30:00、提前收盘日 12:30:00）、Q-16b 空计划冷却都有精确断言。弱点：冷却在"开盘那一刻"的边界只用 `InCooldown` 测了、没用 `Decide` 测；"新事件生成时清除旧冷却"与"以美东 04:00 为界的冷却结束日"没有能区分的用例 |
| PF-07 市值与层现金 | **强**。EX-PF-01、EX-PF-02（含 IR-03 未结算现金）用 TD-PF-12 / 13 的预期估值逐字段比较，另有反例断言"不触发" |
| PF-08 价格与锚点 | **较强**。EX-PF-08 233.3333 / 221.67、Q-08 全部算例、IR-06 的 1.0526 → 1.0000、minTick 0.05、Q-10 净值偏差 0.5% 边界都是精确值。弱点：所有锚点用例的 Swing 股数都是 0，"锚点按 Core + Swing 加权"没有被区分 |
| OMS-02 订单状态机 | **较强**。§4.4 第 1–29 行逐行测试，断言下一状态、行号、动作列表、`legal`；C-02 表外例外逐条测试。弱点：第 11 行"只允许 PreSubmitted / Submitted 撤单"缺反例；第 18 行经 `orderStatus = Inactive` 进入时未断言 `MarkPlanItemFailed` |
| ARC-05 定点数与溢出 | **强**。0.00005 / −0.00005 / 0.1 + 0.2、Q-33 最短十进制表（2.00005 → 2.0001 等）、接近 int64 上限抛异常、CalculationGuard 发事件 + 通知 + 暂停 + 只能手动解除（Q-32），11 个变异全部被杀死 |
| CON-04 账户模式 | **较强**。TD-CFG-01 错配样本不连接、managedAccounts 不符时断开前请求数 = 0、Live 后 4 位（Q-22）。弱点：`CheckManagedAccounts` 的"前缀与模式一致"、`CheckPreConnect` 的 Replay 分支、"DU"前缀精确匹配没有能区分的用例 |

### 5.2 变异测试方法

- 在 `/tmp/a5-mut`（工作目录副本）中，用脚本 `/tmp/a5-tools/run_mutants.py` 逐个应用 `/tmp/a5-tools/mutants.py` 中的 115 个手工变异：每次只改一处 → 增量构建（gcc Debug，关 `-Werror` 以免"未使用变量"之类的警告挡住编译）→ 跑全部 411 个测试 → 记录失败的测试 → 还原。原仓库未动。
- 判定：任一测试失败或崩溃 = 杀死；全部通过 = 存活。存活的变异逐个人工分析是否"等价"（行为与原代码在所有输入下相同）。
- 覆盖模块：PF-10（21 个，含 IntraClassAllocation 的 Q-04 缓冲扣减）、PF-06（14，含 Baseline 盈亏公式、RebalanceMonitor 休市判定）、PF-20（14，含默认冷却阈值 2pp → 1pp、Monitor 空计划 / 暂停）、PF-07（9）、PF-08（13，含 PriceResolver、净值）、OMS-02（22，含"交换两行处理"）、ARC-05（11，含 CalculationGuard）、CON-04（11，含 BrokerGuards）。

### 5.3 变异测试结果表

| 模块 | 变异数 | 杀死 | 存活 | 其中等价 | 非等价存活率 |
|---|---|---|---|---|---|
| PF-10 再平衡计划 | 21 | 15 | 6 | 0 | 28.6% |
| PF-06 触发器 | 14 | 13 | 1 | 1 | 0% |
| PF-20 抑制与冷却 | 14 | 11 | 3 | 0 | 21.4% |
| PF-07 市值与层现金 | 9 | 8 | 1 | 0 | 11.1% |
| PF-08 价格与锚点 | 13 | 11 | 2 | 1 | 8.3% |
| OMS-02 订单状态机 | 22 | 19 | 3 | 0 | 13.6% |
| ARC-05 定点数与溢出 | 11 | 11 | 0 | 0 | 0% |
| CON-04 账户模式 | 11 | 8 | 3 | 0 | 27.3% |
| **合计** | **115** | **96** | **19** | **2** | **17 / 113 = 15.0%** |

即使把下面标"防御性冗余"的 5 个（正常调用顺序下走不到）也当作等价，仍是 12 / 108 = 11.1%，**高于 TST-04 的 5% 目标**。

**存活变异逐个分析**

| 编号 | 变异 | 分析 | 归类 | 建议补的测试 |
|---|---|---|---|---|
| PF10-07 | 现金缺口判定 `>` 改 `≥` | 没有"买入需求恰好等于可用现金"的样本 | 边界缺口 | 缺口 = 0 时不标 CASH_INSUFFICIENT（D-02） |
| PF10-09 | 买入现金需求不含手续费 | 唯一带手续费的样本 TD-PF-04 现金充足；没有"不计手续费够、计手续费不够"的样本（Q-17 算例最后一行正是此情形） | 测试缺口 | Q-17 算例 + 手续费：买 1 股 @495、费 1.00 → 缺口 496（D-02） |
| PF10-10 | 已取 0 的成员仍参与吸收超出额 | 没有"多轮负值扣减"样本。本人用精确分数模拟（B 类目标 30,000：X 20% 非 Core 15,000、Y 40% 非 Core 13,000、Z 40% 非 Core 0）：原实现 2 轮得 Z = 2,000.0000，变异 38 轮得 2,000.0003——行为不同 | 测试缺口（与 Agent3 遗留 #4 同源） | 新增多轮扣减 TD-PF 样本（D-02、D-11） |
| PF10-12 | 类别原因兜底阈值 `≥ 1pp` 改 `> 1pp` | 没有预计偏离恰好 1.000000 个百分点且成员无原因的样本 | 边界缺口 | 偏离 = 1pp 时 C 类取其他类原因（D-02） |
| PF10-14 | 冻结标的仍生成买单 | 冻结标的在有效目标中权重为 0，正常输入下 d ≤ 0，买入分支走不到；但 Planner 是公共接口，§4.2 第 13 行"冻结标的不出现在任何买入计划中"没有被直接验证 | 防御性冗余 | 构造冻结标的权重 > 0 的输入，断言无买单（D-02） |
| PF10-19 | Q-04 缓冲扣减不封底（成员目标可为负） | 没有"提升额大于 C 类其他成员目标"的样本（Q-04"扣到 0 为止"） | 测试缺口 | 例：C 类 TLT 1 / CASH 99、C 类目标很小（D-02） |
| PF06-12 | C 类内部买卖也计入净流入 | 对 C 类同时 +x 与 −x，净流入不变 | **等价** | — |
| PF20-03 | 冷却在开盘时刻仍有效（`<` 改 `≤`） | T04 只用 `InCooldown` 测了 13:30:00，`Decide` 只测 13:31；实际评估在 1 分钟 bar 收盘（最早 09:31），运行中难以触发，但 `Decide` 是公共接口 | 边界缺口（低风险） | `Decide` 在开盘时刻 = Emit（D-03） |
| PF20-10 | 新事件生成时不清除旧冷却 | 场景：否决 → 冷却 → 偏离扩大 ≥ 2pp 生成新事件 → 新事件被**同意**（不产生新冷却）→ 旧冷却残留，之后扩大不足 2pp 的命中被错误抑制到次日。无此用例 | 测试缺口 | 否决 → 扩大 → 新事件 → 同意 → 再命中应 Emit（D-03） |
| PF20-14 | 冷却结束按美东日历日而不是 04:00 交易日边界 | T04 只测了 23:00 EDT 结束（两种算法结果相同）；00:00–04:00 ET 结束的事件会差一天 | 测试缺口 | 事件在 01:00 ET 结束 → 当天开盘解除（D-03） |
| PF07-06 | 休市时不把全部类别标为不可评估 | 休市时每个持仓的价格本来就不可用于触发，只有"只含 CASH 的类"受影响；且 Monitor 先按 RTH 拦截 | 防御性冗余 | `ValuePortfolio` 休市时只含 CASH 的 C 类 `classEvaluable = false`（D-05） |
| PF08-01 | 锚点加权不含 Swing 股数 | 所有锚点用例 Swing = 0；Q-08"Core + Swing 的加权平均" 没被区分。影响 P3a 止损价 | 测试缺口 | Core 60 + Swing 40 时 Core 买入的锚点（D-04） |
| PF08-04 | 价位推断：恰好 1 美元按 < 1 处理 | 精确值恰好 1.0000 时，按 0.01 或 0.0001 向上取整结果都是 1.0000 | **等价** | — |
| OMS-01 | 第 22 行条件不排除 PendingCancel | `atSessionClose` 由 OMS 按 Q-19#6 判定，PendingCancel 时恒为 false；状态机里的 `IsWorking` 是第二道保险 | 防御性冗余 | PendingCancel + Cancelled + `atSessionClose=true` → 第 13 行、带 RestoreProtectiveQty（D-05） |
| OMS-15 | PendingSubmit 也允许本系统撤单 | 第 11 行只列 PreSubmitted / Submitted，缺反例 | 测试缺口 | PendingSubmit / ApiPending 收到 CancelRequested → 非法（D-05） |
| OMS-18 | 第 18 行（orderStatus = Inactive）不标计划条目失败 | 券商拒单错误码路径断言了动作，`orderStatus = Inactive` 路径只断言了状态 | 测试缺口 | 断言动作含 MarkPlanItemFailed（D-05） |
| CON-04 | `CheckManagedAccounts` 只查"是否列出"，不查前缀 | 正常启动顺序中 CON-04① 已查过同一个账户号的前缀，所以运行时冗余；但 CON-04② 原文要求"且前缀与模式一致" | 防御性冗余 | 直接调用：Live 配置 DU 账户且已列出 → ManagedAccountMismatch（D-06） |
| CON-08 | Replay 也做 CON-04①（去掉 Replay 分支） | `StartupSequence` 在 Replay 下本来不调用 `CheckPreConnect`（Q-21），纯函数的 Replay 分支没有能区分的断言 | 防御性冗余 | `CheckPreConnect({Replay, 账户空, 7496})` → OK（D-06） |
| CON-09 | "DU"前缀放宽为"D" | 没有以 D 开头但不是 DU 的账户样本 | 测试缺口 | Paper + "D1234567" → 拒绝（D-06） |

**全部 115 个变异的明细**（"示例"列为发现该变异的第一个测试）：

| 编号 | 模块 | 文件 | 改动 | 结果 | 失败测试数 | 示例（发现它的测试 / 存活说明） |
|---|---|---|---|---|---|---|
| PF10-01 | PF-10 | `RebalancePlanner.cpp` | d 的 floor 改为四舍五入（买卖都受影响） | 杀死 | 5 | Unit_PF_10.T16_TdPf16CashBufferRaiseDeductedInClass |
| PF10-02 | PF-10 | `RebalancePlanner.cpp` | 买入 floor 改为 ceil | 杀死 | 8 | Unit_PF_10.T01_TdPf01RegularPlanMatchesExpected |
| PF10-03 | PF-10 | `RebalancePlanner.cpp` | 卖出 ceil(｜d｜) 改为 floor(｜d｜) | 杀死 | 4 | Unit_PF_10.T06_TdPf06CoreInsufficientSellCappedAtWholeShares |
| PF10-04 | PF-10 | `RebalancePlanner.cpp` | 卖出封顶判定 > 改为 ≥（恰好等于整数股时误报 CORE_INSUFFICIENT） | 杀死 | 1 | Unit_PF_10.T09_TdPf09Target0_0_100SellsCoreOnly |
| PF10-05 | PF-10 | `RebalancePlanner.cpp` | 最小交易额 < 改为 ≤ | 杀死 | 1 | Unit_PF_10.T21_MinTradeStrictlyLessSkipsEqualPlaces |
| PF10-06 | PF-10 | `RebalancePlanner.cpp` | 先卖后买改为先买后卖 | 杀死 | 4 | Unit_PF_10.T01_TdPf01RegularPlanMatchesExpected |
| PF10-07 | PF-10 | `RebalancePlanner.cpp` | 现金缺口 > 改为 ≥ | **存活** | 0 | 见 §5.3 |
| PF10-08 | PF-10 | `RebalancePlanner.cpp` | 可用现金不扣现金缓冲 | 杀死 | 1 | Unit_PF_10.T15_TdPf15CashInsufficientBuyNotScaled |
| PF10-09 | PF-10 | `RebalancePlanner.cpp` | 买入现金需求不含手续费（PF-10⑥） | **存活** | 0 | 见 §5.3 |
| PF10-10 | PF-10 | `RebalancePlanner.cpp` | 已取 0 的成员仍参与吸收超出额 | **存活** | 0 | 见 §5.3 |
| PF10-11 | PF-10 | `RebalancePlanner.cpp` | 计划后 CASH 不扣手续费 | 杀死 | 1 | Unit_PF_10.T04_TdPf04ZeroCashFundedBySellsWithFees |
| PF10-12 | PF-10 | `RebalancePlanner.cpp` | 原因兜底阈值 ≥1pp 改为 >1pp | **存活** | 0 | 见 §5.3 |
| PF10-13 | PF-10 | `RebalancePlanner.cpp` | 不标 LAYER_OVERWEIGHT | 杀死 | 2 | Unit_PF_10.T07_TdPf07CoreTargetNegativeRedistributed |
| PF10-14 | PF-10 | `RebalancePlanner.cpp` | 冻结标的仍生成买单 | **存活**（防御性冗余） | 0 | 见 §5.3 |
| PF10-15 | PF-10 | `RebalancePlanner.cpp` | 不标该类无法达标 | 杀死 | 2 | Unit_PF_10.T09_TdPf09Target0_0_100SellsCoreOnly |
| PF10-16 | PF-10 | `RebalancePlanner.cpp` | 去掉 INTEGER_SHARES 兜底 | 杀死 | 2 | Unit_PF_10.T03_TdPf03HighPriceBrkaIntegerSharesResidual |
| PF10-17 | PF-10 | `RebalancePlanner.cpp` | 扣减不按剩余成员权重归一 | 杀死 | 2 | Unit_PF_10.T07_TdPf07CoreTargetNegativeRedistributed |
| PF10-18 | PF-10 | `RebalancePlanner.cpp` | 不标 FROZEN_SYMBOL | 杀死 | 1 | Unit_PF_10.T11_TdPf11FrozenSymbolNotBought |
| PF10-19 | PF-10 | `IntraClassAllocation.cpp` | Q-04 缓冲扣减不封底（成员目标可为负） | **存活** | 0 | 见 §5.3 |
| PF10-20 | PF-10 | `IntraClassAllocation.cpp` | CASH 目标不提升到现金缓冲 | 杀死 | 5 | Unit_PF_05.T03_CashBelowBufferRaisedAndDeductedFromSingleMember |
| PF10-21 | PF-10 | `RebalancePlanner.cpp` | 缺券商净值不报错（解引用前去掉检查——预期崩溃或被杀） | 杀死 | 1 | Unit_PF_10.T24_MissingBrokerNetLiqIsInvalidArgument |
| PF06-01 | PF-06 | `Triggers.cpp` | 偏离 ≥ 改为 > | 杀死 | 1 | Unit_PF_06.T02_Deviation5_00ppTriggers |
| PF06-02 | PF-06 | `Triggers.cpp` | 盈亏 ≥ 改为 > | 杀死 | 2 | Unit_PF_06.T05_PnL10_00PercentTriggersEitherSign |
| PF06-03 | PF-06 | `Triggers.cpp` | Q-11 市值 ≤0 改为 <0 | 杀死 | 9 | Unit_PF_06.T07_CostBasisCounterExample_ExPf04 |
| PF06-04 | PF-06 | `Triggers.cpp` | 权重偏离不看 classEvaluable | 杀死 | 1 | Unit_PF_06.T15_NonEvaluableClassIsSkippedOthersStillEvaluated |
| PF06-05 | PF-06 | `Triggers.cpp` | 定期触发 10:00 整点不命中 | 杀死 | 3 | Unit_PF_06.T09_QuarterFirstDayHolidayPostponed |
| PF06-06 | PF-06 | `Triggers.cpp` | 定期触发同一期重复命中 | 杀死 | 3 | Unit_PF_06.T09_QuarterFirstDayHolidayPostponed |
| PF06-07 | PF-06 | `Triggers.cpp` | 季度首日按月计算 | 杀死 | 1 | Unit_PF_06.T09_QuarterFirstDayHolidayPostponed |
| PF06-08 | PF-06 | `Triggers.cpp` | 定期触发日休市不顺延 | 杀死 | 2 | Unit_PF_06.T09_QuarterFirstDayHolidayPostponed |
| PF06-09 | PF-06 | `Triggers.cpp` | 盈亏不取绝对值（亏损不触发） | 杀死 | 1 | Unit_PF_06.T05_PnL10_00PercentTriggersEitherSign |
| PF06-10 | PF-06 | `Baseline.cpp` | 分红加回改为扣减 | 杀死 | 1 | Unit_PF_06.T08_FlowAccumulatorRules |
| PF06-11 | PF-06 | `Baseline.cpp` | 期间净流入符号反 | 杀死 | 2 | Unit_PF_06.T06_ManualBuyIsNotPnL_ExPf03 |
| PF06-12 | PF-06 | `Baseline.cpp` | C 类内部买卖也计流入 | 存活（等价） | 0 | 见 §5.3 |
| PF06-13 | PF-06 | `RebalanceMonitor.cpp` | 休市也评估 | 杀死 | 3 | Unit_PF_06.T17_WeekendHourProducesNoEvents |
| PF06-14 | PF-06 | `Baseline.cpp` | 层现金买卖也计流入 | 杀死 | 1 | Unit_PF_06.T08_FlowAccumulatorRules |
| PF20-01 | PF-20 | `TriggerSuppressor.h` | 冷却阈值 2pp 改为 1pp（默认值） | 杀死 | 1 | Unit_PF_20.T03_CooldownIncreaseThresholdIsInclusiveAndUsesAbsoluteValue |
| PF20-02 | PF-20 | `TriggerSuppressor.cpp` | 冷却解除 ≥ 改为 > | 杀死 | 3 | Unit_PF_20.T03_CooldownIncreaseThresholdIsInclusiveAndUsesAbsoluteValue |
| PF20-03 | PF-20 | `TriggerSuppressor.cpp` | 开盘时刻仍在冷却 | **存活** | 0 | 见 §5.3 |
| PF20-04 | PF-20 | `TriggerSuppressor.cpp` | 收盘前 30 分钟起点不含 | 杀死 | 1 | Unit_PF_20.T07_TriggerWithinLast30MinutesDeferredToNextOpen |
| PF20-05 | PF-20 | `TriggerSuppressor.cpp` | 交换规则 7 与 6 的判定顺序 | 杀死 | 1 | Unit_PF_20.T11_DecisionOrder8_7_6_1_2_3 |
| PF20-06 | PF-20 | `TriggerSuppressor.cpp` | 去掉规则 1 | 杀死 | 4 | Unit_PF_20.T01_AtMostOnePendingEventPerTriggerAndClass |
| PF20-07 | PF-20 | `TriggerSuppressor.cpp` | 同意后也进冷却 | 杀死 | 1 | Unit_PF_20.T05_ApprovedEventDoesNotCoolDown |
| PF20-08 | PF-20 | `TriggerSuppressor.cpp` | 空计划不进冷却（Q-16b） | 杀死 | 3 | Unit_PF_20.T14_EmptyPlanEntersCooldownPerQ16b |
| PF20-09 | PF-20 | `TriggerSuppressor.cpp` | 盈亏触发器冷却用 2pp 而非 Y/2 | 杀死 | 1 | Unit_PF_20.T06_PnLCooldownNeedsHalfOfY |
| PF20-10 | PF-20 | `TriggerSuppressor.cpp` | 新事件生成时不清除旧冷却 | **存活** | 0 | 见 §5.3 |
| PF20-11 | PF-20 | `TriggerSuppressor.cpp` | 去掉规则 8 | 杀死 | 3 | Unit_PF_20.T10_ReadOnlySuppressesEverything |
| PF20-12 | PF-20 | `RebalanceMonitor.cpp` | 空计划不重置基准 | 杀死 | 2 | Unit_PF_20.T16_EmptyPlanAfterPnLTriggerResetsBaselineAndEmitsNoEvent |
| PF20-13 | PF-20 | `RebalanceMonitor.cpp` | 无法达标不暂停该类 | 杀死 | 1 | Unit_PF_20.T22_UnreachableClassPausesItsTriggers |
| PF20-14 | PF-20 | `TriggerSuppressor.cpp` | 冷却结束不按美东 04:00 交易日边界 | **存活** | 0 | 见 §5.3 |
| PF07-01 | PF-07 | `Valuation.cpp` | 日内用实际股数代替额度 | 杀死 | 4 | Unit_PF_07.T03_IntradaySoldStillCountsQuotaTimesPrice |
| PF07-02 | PF-07 | `Valuation.cpp` | 自由现金不扣未结算日内现金 | 杀死 | 2 | Unit_PF_07.T04_IntradayUnsettledCashExcludedFromAllClasses |
| PF07-03 | PF-07 | `Valuation.cpp` | Swing 层现金不计入类别 | 杀死 | 4 | Unit_PF_07.T01_SwingSaleKeepsClassValue_ExPf01Sample |
| PF07-04 | PF-07 | `Valuation.cpp` | 自由现金不扣在途买单 | 杀死 | 1 | Unit_PF_07.T07_FreeCashExcludesLayerCashAndPendingBuys |
| PF07-05 | PF-07 | `Valuation.cpp` | 过期标的不使类别不可评估 | 杀死 | 2 | Unit_PF_06.T21_StalePriceClassIsNotEvaluatedOthersAre |
| PF07-06 | PF-07 | `Valuation.cpp` | 休市不使类别不可评估 | **存活**（防御性冗余） | 0 | 见 §5.3 |
| PF07-07 | PF-07 | `Valuation.cpp` | Intraday 层现金不计入类别 | 杀死 | 1 | Unit_PF_07.T07_FreeCashExcludesLayerCashAndPendingBuys |
| PF07-08 | PF-07 | `Position.cpp` | 日内卖出直接进 Intraday 层现金 | 杀死 | 1 | Unit_PF_07.T92_IntradaySellGoesToUnsettledCashThenSettles |
| PF07-09 | PF-07 | `Valuation.cpp` | 自由现金不计入 C 类 | 杀死 | 26 | Unit_PF_06.T20_SamePortfolioDuringRthProducesOneProposal |
| PF08-01 | PF-08 | `Position.cpp` | 锚点权重不含 Swing 股数 | **存活** | 0 | 见 §5.3 |
| PF08-02 | PF-08 | `Position.cpp` | 任何卖出都清空锚点 | 杀死 | 3 | Unit_PF_07.T92_IntradaySellGoesToUnsettledCashThenSettles |
| PF08-03 | PF-08 | `Position.cpp` | 止损价向上取整改为四舍五入 | 杀死 | 2 | Unit_PF_08.T06_StopPriceRoundsUpToTickOnceFromExactValue |
| PF08-04 | PF-08 | `Position.cpp` | 价位推断：恰好 1 美元按 <1 处理 | 存活（等价） | 0 | 见 §5.3 |
| PF08-05 | PF-08 | `Position.cpp` | Core→Swing 划拨入场价直接覆盖 | 杀死 | 1 | Unit_PF_08.T07_CoreToSwingTransferWeightsSwingEntry |
| PF08-06 | PF-08 | `PriceResolver.cpp` | 过期价仍可下单 | 杀死 | 1 | Unit_PF_08.T12_StaleQuoteUsesLastValidAndBlocksTriggersAndOrders |
| PF08-07 | PF-08 | `PriceResolver.cpp` | 休市优先用最新成交价 | 杀死 | 1 | Unit_PF_08.T11_ClosedMarketUsesLastCloseAndDisablesTriggers |
| PF08-08 | PF-08 | `Valuation.cpp` | 净值不扣借款 | 杀死 | 1 | Unit_PF_07.T10_NetLiquidationUsesActualSharesAndSubtractsBorrowing |
| PF08-09 | PF-08 | `Valuation.cpp` | 净值不含 Intraday 实际持股 | 杀死 | 3 | Unit_PF_07.T10_NetLiquidationUsesActualSharesAndSubtractsBorrowing |
| PF08-10 | PF-08 | `Valuation.cpp` | 净值偏差 > 改为 ≥ | 杀死 | 2 | Unit_PF_08.T14_NetLiqDeviationStrictlyGreaterThanHalfPercentFails |
| PF08-11 | PF-08 | `Position.cpp` | 加权平均向下取整 | 杀死 | 1 | Unit_PF_08.T02_ManualBuyToCoreUpdatesAnchor |
| PF08-12 | PF-08 | `PriceResolver.cpp` | 中间价向下取整 | 杀死 | 1 | Unit_PF_08.T10_PriceDuringRthLastTradeOrMidQuote |
| PF08-13 | PF-08 | `Position.cpp` | Intraday 买入也更新锚点 | 杀死 | 1 | Unit_PF_08.T03_IntradayRebuyDoesNotChangeAnchor |
| OMS-01 | OMS-02 | `OrderStateMachine.cpp` | 第 22 行条件不排除 PendingCancel | **存活**（防御性冗余） | 0 | 见 §5.3 |
| OMS-02 | OMS-02 | `OrderStateMachine.cpp` | 券商主动撤单不告警（Q-19#2） | 杀死 | 1 | Unit_OMS_02.T33_Q19_BrokerInitiatedCancelOutsideCloseAlerts |
| OMS-03 | OMS-02 | `OrderStateMachine.cpp` | 第 4 行不停回报计时 | 杀死 | 1 | Unit_OMS_02.T04_Row4_PreSubmittedStopsAckTimer |
| OMS-04 | OMS-02 | `OrderStateMachine.cpp` | 去掉第 25 行（落到表外非法 row 0） | 杀死 | 1 | Unit_OMS_02.T25_Row25_FilledNeverRegresses |
| OMS-05 | OMS-02 | `OrderStateMachine.cpp` | 去掉第 26 行幂等 | 杀死 | 1 | Unit_OMS_02.T26_Row26_DuplicateTerminalStatusIgnored |
| OMS-06 | OMS-02 | `OrderStateMachine.cpp` | 去掉第 24 行 | 杀死 | 1 | Unit_OMS_02.T24_Row24_InactiveThenWorkingStatus |
| OMS-07 | OMS-02 | `OrderStateMachine.cpp` | 保护单加回条件 卖→买 | 杀死 | 6 | Unit_OMS_02.T13_Row13_CancelConfirmedRestoresProtectionForSell |
| OMS-08 | OMS-02 | `OrderStateMachine.cpp` | 离开 Unknown 不解除禁令（C-02#4） | 杀死 | 4 | Unit_OMS_02.T17_Row17_ApiCancelledFromNonTerminal |
| OMS-09 | OMS-02 | `OrderStateMachine.cpp` | 第 6 行不禁止新自动单 | 杀死 | 1 | Unit_OMS_02.T06_Row6_AckTimeoutToUnknown |
| OMS-10 | OMS-02 | `OrderStateMachine.cpp` | 第 8 行第 2 次未找到仍保持 Unknown | 杀死 | 1 | Unit_OMS_02.T08_Row8_UnknownNotFoundTwice |
| OMS-11 | OMS-02 | `OrderStateMachine.cpp` | 第 23 行撤单后成交不告警 | 杀死 | 1 | Unit_OMS_02.T23_Row23_LateFillAfterCancelIsBookedWithAlert |
| OMS-12 | OMS-02 | `OrderStateMachine.cpp` | 超量成交 > 改为 ≥ | 杀死 | 3 | Unit_OMS_02.T10_Row10_FullFillOrFilledStatus |
| OMS-13 | OMS-02 | `OrderStateMachine.cpp` | 累计成交 = 订单量不转 Filled（第 10 行） | 杀死 | 2 | Unit_OMS_02.T10_Row10_FullFillOrFilledStatus |
| OMS-14 | OMS-02 | `OrderStateMachine.cpp` | 第 9 / 14 行号交换 | 杀死 | 2 | Unit_OMS_02.T09_Row9_PartialFillInWorkingState |
| OMS-15 | OMS-02 | `OrderStateMachine.cpp` | PendingSubmit 也允许撤单（第 11 行） | **存活** | 0 | 见 §5.3 |
| OMS-16 | OMS-02 | `OrderStateMachine.cpp` | 第 29 行判断错状态 | 杀死 | 1 | Unit_OMS_02.T29_Row29_NoNewAutoOrderWhileSymbolHasUnknownOrder |
| OMS-17 | OMS-02 | `OrderStateMachine.cpp` | 成交更正重复计量（第 28 行） | 杀死 | 1 | Unit_OMS_02.T28_Row28_ExecutionCorrectionReplacesAndKeepsOriginal |
| OMS-18 | OMS-02 | `OrderStateMachine.cpp` | 第 18 行不标计划条目失败 | **存活** | 0 | 见 §5.3 |
| OMS-19 | OMS-02 | `OrderStateMachine.cpp` | Inactive 不算终态 | 杀死 | 3 | Unit_OMS_02.T00_WorkingAndTerminalSets |
| OMS-20 | OMS-02 | `OrderStateMachine.cpp` | 第 17 行按第 18 行处理（两行交换） | 杀死 | 1 | Unit_OMS_02.T17_Row17_ApiCancelledFromNonTerminal |
| OMS-21 | OMS-02 | `OrderStateMachine.cpp` | 去掉第 12 行 | 杀死 | 1 | Unit_OMS_02.T12_Row12_PendingCancelToPreCancelled |
| OMS-22 | OMS-02 | `OrderStateMachine.cpp` | 第 16 行撤单超时转 Cancelled | 杀死 | 2 | Fault_TST_09.T02_DroppedCancelAckLeavesPendingCancel |
| NUM-01 | ARC-05 | `Int128.cpp` | 128 位除法 0.5 不远离零 | 杀死 | 5 | Unit_ARC_05.T08_MulDivRoundsOnceWith128BitIntermediate |
| NUM-02 | ARC-05 | `Int128.cpp` | Floor 退化为截断 | 杀死 | 6 | Unit_ARC_05.T08_MulDivRoundsOnceWith128BitIntermediate |
| NUM-03 | ARC-05 | `Int128.cpp` | Ceil 退化为截断 | 杀死 | 6 | Unit_ARC_05.T08_MulDivRoundsOnceWith128BitIntermediate |
| NUM-04 | ARC-05 | `Int128.cpp` | 128→64 位不检查溢出（截断继续） | 杀死 | 7 | Unit_ARC_05.T09_DivRoundModesAndErrors |
| NUM-05 | ARC-05 | `FixedPoint.cpp` | Parse 0.5 不进位 | 杀死 | 2 | Unit_ARC_05.T01_ParseRoundsHalfAwayFromZeroAtBoundary |
| NUM-06 | ARC-05 | `FixedPoint.cpp` | FromDouble 按二进制精确值舍入 | 杀死 | 2 | Unit_ARC_05.T04_FromDoubleUsesShortestDecimalThenHalfAway |
| NUM-07 | ARC-05 | `FixedPoint.cpp` | Parse Floor 对正数也进位 | 杀死 | 1 | Unit_ARC_05.T02_ParseHonoursExplicitRoundingModes |
| NUM-08 | ARC-05 | `CalculationGuard.cpp` | 溢出后不暂停自动交易 | 杀死 | 4 | Unit_ARC_05.T16_OverflowAbortsCalculationPublishesEventAndPauses |
| NUM-09 | ARC-05 | `Int128.cpp` | CheckedMul 不检查溢出 | 杀死 | 2 | Unit_ARC_05.T14_AdditionNegationAbsAndMulIntOverflowThrow |
| NUM-10 | ARC-05 | `FixedPoint.cpp` | FromDouble 不拒绝 NaN/Inf | 杀死 | 1 | Unit_ARC_05.T05_FromDoubleRejectsNanInfinityAndOverflow |
| NUM-11 | ARC-05 | `CalculationGuard.cpp` | 溢出后不发计算错误事件 | 杀死 | 3 | Unit_ARC_05.T16_OverflowAbortsCalculationPublishesEventAndPauses |
| CON-01 | CON-04 | `AccountMode.cpp` | Live 接受 DU 账户 | 杀死 | 2 | Unit_CON_04.T01_MismatchedConfigSamplesAreRejectedBeforeConnect |
| CON-02 | CON-04 | `AccountMode.cpp` | 不检查默认端口与模式 | 杀死 | 3 | Unit_ARC_06.T05_LiveAlsoPassesAllCon04Checks |
| CON-03 | CON-04 | `AccountMode.cpp` | Gateway Paper 端口映射错 | 杀死 | 2 | Unit_CON_04.T03_PreConnectRulesWithoutConfigFiles |
| CON-04 | CON-04 | `AccountMode.cpp` | managedAccounts 只查是否列出、不查前缀 | **存活**（防御性冗余） | 0 | 见 §5.3 |
| CON-05 | CON-04 | `BrokerGuards.cpp` | 校验前放行 RequestPositions | 杀死 | 3 | Int_CON_04.T01_ManagedAccountsMismatchDisconnectsWithZeroRequests |
| CON-06 | CON-04 | `BrokerGuards.cpp` | 账户不符不断开 | 杀死 | 1 | Int_CON_04.T01_ManagedAccountsMismatchDisconnectsWithZeroRequests |
| CON-07 | CON-04 | `AccountMode.cpp` | 后 4 位比较成前 4 位 | 杀死 | 6 | Int_ARC_08.T06_LiveStartupRequiresConfirmation |
| CON-08 | CON-04 | `AccountMode.cpp` | Replay 也做 CON-04① | **存活**（防御性冗余） | 0 | 见 §5.3 |
| CON-09 | CON-04 | `AccountMode.cpp` | DU 前缀判定放宽为 D | **存活** | 0 | 见 §5.3 |
| CON-10 | CON-04 | `BrokerGuards.cpp` | 校验前放行 PlaceOrder | 杀死 | 3 | Int_CON_04.T03_NoRequestsReachBrokerBeforeManagedAccounts |
| CON-11 | CON-04 | `AccountMode.cpp` | 空账户号不拒绝 | 杀死 | 1 | Unit_CON_04.T03_PreConnectRulesWithoutConfigFiles |

---

## 6. TD-PF 样本第二人复核（验收内容 5）

### 6.1 方法

- 本人用 Python `fractions` 独立写了一个复核器 `/tmp/a5-tools/tdpf_recalc.py`（**不读取被测代码**，只按规格书 PF-07、PF-08⑤、PF-10①–⑧ 与 06 Q-03 / Q-04 / Q-05 / Q-07 / Q-10 / Q-17 / Q-27、IR-03 实现）：
  精确有理数计算，只在规格规定的位置取整（金额 10⁻⁴、比例 10⁻⁶，四舍五入 0.5 远离零；d 精确 floor / ceil）。手续费按 TD-PF README 的 FakeFeeEstimator（每单 + 每股 × 股数）。
- 逐个比较样本 `expected` 中写出的每个字段（plan 的汇总字段、每个 item、每个类别、每个成员、valuation；说明文字只比较是否非空）。
- 复核器自检：对每个成员的每个数值字段 +0.0001 扰动，复核器都能报出差异（共 214 次扰动，检出 214 次），证明比较不是空转。
- TD-PF-11 的 `input.effective_target` 是手算的有效目标，本人另按 Q-16（现金占位）独立核算：A 0.400000、B 0.180000、C 0.420000；C 类内 TLT 0.15 ÷ 0.42、CASH 0.27 ÷ 0.42，最大余数法到 10⁻⁶ → 0.357143 / 0.642857，与样本一致。

命令：`python3 -I /tmp/a5-tools/tdpf_recalc.py testdata/TD-PF` → `一致 16，不一致 0`。

### 6.2 复核结果表

| 样本 | 场景 | 比较字段数 | 复核结论 |
|---|---|---|---|
| td-pf-01-regular | 常规：卖 SPY 5、买 QQQ 3 / TSLA 5 / TLT 10；NVDA 150 < 200 → BELOW_MIN_TRADE | 99 | **已复核，一致** |
| td-pf-02-one-share | 1 股持仓，买 79 股 | 51 | **已复核，一致** |
| td-pf-03-high-price-brka | BRK.A @700,000、NAV 2,000,000；买 1 股；A、C 偏离 5pp → INTEGER_SHARES 兜底 | 51 | **已复核，一致** |
| td-pf-04-zero-cash-with-fees | 现金 0、每单手续费 1.00；先卖后买，CASH 计划后 14,997 | 75 | **已复核，一致** |
| td-pf-05-empty-class | B 类两个标的都无持仓，买 TSLA 40、NVDA 120 | 67 | **已复核，一致** |
| td-pf-06-core-insufficient | Core 20.5 股、目标 0 → 卖 20、CORE_INSUFFICIENT | 59 | **已复核，一致** |
| td-pf-07-core-target-negative.v2 | EX-PF-06：TSLA LAYER_OVERWEIGHT 不下单，NVDA 15,000 | 59 | **已复核，一致** |
| td-pf-08-all-classes-up | 三类同涨 10% 后各在目标 → 空计划（C-01 反例数据） | 59 | **已复核，一致** |
| td-pf-09-target-0-0-100 | Target 0/0/100（Q-03）：卖 SPY 50、TSLA 10，B unreachable | 75 | **已复核，一致** |
| td-pf-10-fractional-shares | 10.5432 股：卖 10，剩 0.5432 | 59 | **已复核，一致** |
| td-pf-11-frozen-symbol | TSLA 冻结、现金占位：有效目标 40/18/42，FROZEN_SYMBOL | 75 | **已复核，一致**（含有效目标） |
| td-pf-12-swing-sold-layer-cash | EX-PF-01：B 仍 30,000、空计划、含 valuation | 51 | **已复核，一致** |
| td-pf-13-intraday-quota-sold | EX-PF-02：未结算日内现金 15,000 不计入任何类别 | 51 | **已复核，一致** |
| td-pf-14-net-liq-deviation | 本地 100,600 vs 券商 100,000 → NET_LIQ_DEVIATION | 1 | **已复核，一致** |
| td-pf-15-cash-insufficient | Q-17：买 SPY 1 股不缩减，CASH_INSUFFICIENT；CASH 0 → 500 | 52 | **已复核，一致** |
| td-pf-16-cash-buffer-raise | Q-04 算例 2：TLT 17,878.7879、GOVT 11,621.2121、CASH 500 | 76 | **已复核，一致** |
| td-pf-07-core-target-negative（v1） | `expected._status = DRAFT`，只有 2 个成员的骨架；测试不使用（用 v2） | — | 不复核（草稿；建议在 README 中明确标"作废，不得作为依据"） |

**不一致的样本：0 个。** 16 个正式样本可以作为 PF-10.AC1 的依据。

### 6.3 复核中发现的数据集问题（不影响上表结论）

1. §6.3 要求的"三类同涨**同跌**"只有同涨样本（TD-PF-08），没有同跌样本；也没有多轮负值扣减、手续费造成缺口、缺口恰好为 0 的样本（与 5.3 的存活变异对应）→ D-11。
2. 复核记录写在哪里有冲突：TD-PF README 要求复核人"在 `second_review` 填姓名与日期"，但 TST-07 规定数据集"只增加新版本、不原地修改"，原地改会让 MANIFEST 的 SHA-256 失效；测试只断言 `reviewed_by == "Agent4"`。本人按任务要求**没有改样本文件**，复核记录以本报告为准 → D-12④（请 Agent1 / Agent4 决定记录方式）。

---

## 7. P0 极端场景（EX）核对（验收内容 6）

执行的 EX 场景编号（§6.5 中阶段 = P0 的 19 个）：EX-TM-01、EX-TM-03、EX-PF-01..08、EX-PF-13、EX-PF-15、EX-AD-01、EX-AD-03、EX-AD-12、EX-NM-01..04。

| EX 编号 | 层级 | 预期结果（规格书） | 对应测试（节选） | 断言是否按预期结果 | 结果 | 缺陷 |
|---|---|---|---|---|---|---|
| EX-TM-01 | U | 夏令时切换日开收盘 UTC 正确；定时器不丢不重 | Unit_ARC_03.T01/T02/T03、T06（7 个验收日期）、T07（2020–2027 逐日）、T17/T18（跨 3/8、11/1 切换，逐次触发时刻与次数）、T19 | 是：逐日比较 UTC 开收盘；定时器断言完整触发序列与次数 | 通过 | — |
| EX-TM-03 | U | 节假日 / 临时休市（2025-01-09）不评估触发、不发单；定期触发顺延 | Unit_PF_06.T17（周六）、T18（2025-01-09）、T19（收盘后）各跑 1 小时断言 0 事件，T20 为对照组；T09 / T12 顺延 | 是（有对照组，排除"组合本来就不触发"） | 通过 | — |
| EX-PF-01 | U | 波段卖出后 B = Core 12,000 + Swing 层现金 18,000 = 30,000，比例不变，不触发 | Unit_PF_07.T01（TD-PF-12 预期估值）、T02（经 ApplySellFill 前后类别市值逐类相等、B = 30,000、自由现金 30,000、不触发）、Unit_PF_10.T12 | 是 | 通过 | — |
| EX-PF-02 | U | 日内部分仍按 50 × 当前价计入；现金差额不计入；不误触发 | Unit_PF_07.T03（额度市值 15,000、B = 30,000、Actual 30%）、T04（TD-PF-13 未结算现金）、T92、Unit_PF_10.T13 | 是 | 通过 | — |
| EX-PF-03 | U | 盈亏 = 40,000 − 30,000 − 10,000 = 0，不触发 | Unit_PF_06.T06（净流入 B +10,000 / C −10,000、三类盈亏 0、触发器 0 命中） | 是 | 通过 | — |
| EX-PF-04 | U | 以上次再平衡为起点盈亏归零不触发；成本价起点会触发（反例） | Unit_PF_06.T07（两种起点各断言） | 是 | 通过 | — |
| EX-PF-05 | U | 偏离 5.2 保持一天只 1 个事件；扩大到 7.3 再 1 个 | Unit_PF_20.T02（逐分钟到收盘 0 次 Emit、7.3 → Emit）、T03（7.2 含等于 / 7.19 冷却）、T19（Monitor 端到端） | 是。T03 注释称测"方向反转"，实际输入与前一行相同，没有真正测反转（偏弱） | 通过 | D-10 |
| EX-PF-06 | U | TSLA Core 目标 0、不下 TSLA 单；NVDA 目标扣减为 15,000 | Unit_PF_10.T07（TD-PF-07 v2 全字段）、T17（无 TSLA 条目、TSLA core_target_raw −3,000 / final 0、NVDA 15,000） | 是 | 通过 | — |
| EX-PF-07 | U | （v1.2.3）同涨 12% → 三类盈亏触发、计划为空、事件 0、基准重置为 44,800 / 33,600 / 33,600；同涨 10% 不触发、基准不变 | Unit_PF_20.T16（事件 0、日志 1、resetCount 1、基准值、三个 pnl 键冷却、下一分钟不再重置）、T15（10% 反例：resetCount 0、日志 0、事件 0）、Unit_PF_10.T08 | 是 | 通过 | — |
| EX-PF-08 | U | 锚点 233.33、止损价 221.67；之后卖出锚点不变 | Unit_PF_08.T01（raw 2,333,333 / 2,216,700，卖出后不变）、T02、T06 | 是。但用例 Swing 股数都为 0（变异 PF08-01 存活） | 通过 | D-04 |
| EX-PF-13 | U | 1 股、BRK.A、现金 0、某类为空、Target 0/0/100 的计划与 TD-PF 预期一致；不可达标的带原因代码 | Unit_PF_10.T02–T05、T09（0/0/100，标注在 EX-NM-04）全字段比较；T03 原因 INTEGER_SHARES | 是 | 通过 | — |
| EX-PF-15 | U | 小数部分在 Core、不参与卖出；保护单取 10 股 | Unit_PF_08.T08（整数股 10、可卖 10、卖 11 股 / 卖 10.5432 股被拒）、Unit_PF_10.T10（卖 10 剩 0.5432）、Unit_ARC_05.T12 | 基本是。"保护单取 10 股"在 P0 没有保护单模块（RSK-02 在 P3a），用 `SellableShares = 10` 代替（P3a 需补真正的保护单数量断言） | 通过 | D-10 |
| EX-AD-01 | I | 第二个实例提示后退出，不连接券商 | Int_ARC_08.T01（InstanceAlreadyRunning、通知 1 条、Connect 0 次、不写运行标记） | 是（Fake 互斥锁；真实系统级互斥锁在 P1a / Windows） | 通过 | — |
| EX-AD-03 | U | 订单编号 = max(nextValidId, 本地最大 + 1) | Unit_ARC_08.T01（500 vs 1200 → 1201）、T02（1300 → 1300）、T04、T06（TD-IB-28 回放不重号） | 是 | 通过 | — |
| EX-AD-12 | U | 同一时间戳 5 类事件处理顺序固定，账本一致 | Unit_ARC_04.T03（打乱 10 次顺序都为 券商回报 > 行情 > K 线 > 定时器 > 用户操作）、T01、T04；Int_ARC_04.T02（打乱后账本 SHA-256 相同）、T03（反例：内容变则 SHA 变） | 是 | 通过 | — |
| EX-NM-01 | U | 抛异常、计算作废、自动交易暂停 | Unit_ARC_05.T13 / T14 / T15（Overflow）、T16（CalculationAborted、溢出后代码不执行、事件 1、通知 1、自动交易暂停）、T20、Unit_PF_20.T25 | 是 | 通过 | — |
| EX-NM-02 | U | 0.00005、−0.00005 与预期表一致 | Unit_ARC_05.T01（→ 1 / −1 等）、T02、T04（Q-33 表）、T08 | 是 | 通过 | — |
| EX-NM-03 | U | 和为 99 或 101 拒绝保存 | Unit_PF_03.T01（两种都 TargetSumNot100、历史为空） | 是 | 通过 | — |
| EX-NM-04 | U | 某类为 0 或 100 接受；为 0 的类 Core 整数股全部列卖出（Swing / Intraday 见 PF-03） | Unit_PF_03.T02、Unit_PF_10.T09、Unit_PF_20.T22（无法达标暂停触发器） | 是 | 通过 | — |

**通过 19 / 19，失败 0。** 对账结果：P0 不连接真实券商，**无对账**（对账 CON-05 在 P1a 起）。

---

## 8. 缺陷列表

严重程度：严重 = 阻断阶段退出；主要 = 会让错误逻辑漏过测试、影响资金计算，或使退出标准无法执行，须在阶段内处理；一般 = 不阻断本阶段、须在指定阶段前处理；轻微 = 文档 / 工具瑕疵。

| 编号 | 严重程度 | 标题 | 复现步骤 / 证据 | 建议负责人 / 时间 |
|---|---|---|---|---|
| **D-01** | **严重** | 4 个源文件被 `.gitignore` 排除，干净检出无法构建（P0 退出标准①不通过） | `git clone /home/claude/work X && cd X/trading-system/TradingSystem && cmake --preset linux-gcc-debug && cmake --build --preset linux-gcc-debug` → `fatal error: domain/config/TradingConfig.h: No such file`；`git check-ignore -v src/core/domain/config/TradingConfig.h` → `.gitignore:36: config/`。缺 `ConfigCodec.h/.cpp`、`TradingConfig.h/.cpp` | Agent3，**P0 退出前**：把规则改为只匹配仓库根的运行时目录（如 `/config/`），把 4 个文件加入版本库；以后"干净构建"一律用 `git clone` 后的目录验证。修复后 Agent5 复验 §2 |
| **D-02** | **主要** | PF-10 再平衡计划有 6 个非等价变异存活（存活率 28.6%） | 见 §5.3：PF10-07、PF10-09、PF10-10、PF10-12、PF10-14、PF10-19。复现：在副本中应用 `/tmp/a5-tools/mutants.py` 对应条目后 411 个测试仍全过 | Agent4 补测试（多轮负值扣减、手续费造成缺口、缺口 = 0、偏离 = 1pp、冻结标的权重 > 0、Q-04 扣到 0）；**P0 退出前**补齐（PF-10 是 P0 的核心计算） |
| **D-03** | **主要** | PF-20 冷却有 3 个非等价变异存活 | PF20-03（`Decide` 开盘时刻边界）、PF20-10（新事件生成时清除旧冷却）、PF20-14（冷却结束按 04:00 交易日边界）。复现同上 | Agent4，P0 退出前 |
| **D-04** | **主要** | 止损锚点"Core + Swing 加权"未被测试区分 | 变异 PF08-01（锚点权重只用 Core 股数）存活：所有锚点用例 Swing = 0。止损价在 P3a 直接用于券商止损单 | Agent4，P0 退出前补 1 个 Swing > 0 的算例（建议请 Agent2 按 Q-08 公式给出预期值） |
| D-05 | 一般 | OMS-02 / PF-07 测试缺口 | OMS-15（第 11 行缺反例）、OMS-18（第 18 行 orderStatus 路径未断言 MarkPlanItemFailed）、OMS-01（第 22 行第二道保险）、PF07-06（休市时只含 CASH 的类别） | Agent4；OMS-02 在 P3a 验收，**P3a 开始前**补齐 |
| D-06 | 一般 | CON-04 测试缺口 | CON-04（`CheckManagedAccounts` 前缀）、CON-08（`CheckPreConnect` Replay 分支）、CON-09（"DU"前缀精确匹配） | Agent4；CON-04 逻辑属 P0，建议 P0 退出前顺手补（每条 1 行断言） |
| D-07 | 一般 | 内置交易日历文件未交付 | `src/core/domain/calendar/data/nyse-calendar.csv` 不存在；`static_checks.py calendar-copy` 输出"尚未交付、检查跳过"。ARC-03 规定"交易日历 = 内置日历数据文件"，§8 第 9 项要求 P0 前整理；目前 ARC-03.AC1 只验证了日历解析 / 查询逻辑对 TD-CAL-01 正确，产品运行时没有日历数据 | Agent2 整理、Agent3 评审并按 IR-07 复制到 testdata；**P1a 开始前**（真实运行前必须有） |
| **D-08** | **主要** | TWS API 最小连接程序不存在，P0 退出标准③无法执行 | `third_party/twsapi/`、`src/infra/` 只有 README 占位；§8 第 4 项要求 Agent3"P0 第 1 周第一项任务"产出"连接 Paper → managedAccounts → 读持仓 → 断开"的最小验证程序 | Agent3 在 Windows 上编写（TWS API ≥ 10.35.01 + Protobuf 匹配），交孟军运行（§10.3）；**P0 退出前** |
| D-09 | 轻微 | gcc Release 构建在 `-Werror` 下失败 | `cmake -S . -B b -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=g++ && cmake --build b` → `OrderStateMachine.cpp`、`PF_07_SupplementTest.cpp` 等处 `-Werror=array-bounds`（GCC 13 对 `std::vector` 拷贝的已知误报）；只有 Debug 预设被验证过。不影响 MSVC | Agent3，P1a 前：对 GCC Release 局部关闭 `-Warray-bounds`，或加 gcc Release 预设并验证 |
| D-10 | 轻微 | 个别 EX 测试断言偏弱 | Unit_PF_20.T03 的"方向反转"一行与前一行输入相同，没测到反转；EX-PF-15"保护单取 10 股"以 `SellableShares` 代替 | Agent4；T03 随时可改，EX-PF-15 的保护单数量在 P3a（RSK-02）补 |
| D-11 | 一般 | TD-PF 样本集不全 | §6.3 要求"三类同涨同跌"，缺同跌样本；缺多轮负值扣减、手续费造成缺口、缺口恰好为 0、偏离恰好 1pp 的样本 | Agent4 按 TST-07 新增 TD-PF-17 起的新文件，并请第二人复核；与 D-02 一起做 |
| D-12 | 轻微 | 文档 / 记录不一致 | ① `TradingSystem/README.md` 仍写"规格书 v1.2.1""当前阶段：P0 第一步……`.cpp` 为空实现"，`CMakeLists.txt` 的 DESCRIPTION 也是 v1.2.1（`SpecVersion()` 已是 1.2.3）；② `manual-results.md` 分支覆盖写 91.51%，实测 91.63%；③ 实现说明称"干净构建通过"，实为工作目录构建；④ TD-PF README 要求原地填 `second_review`，与 TST-07"不原地修改"冲突 | Agent3（①②③）；④ 请 Agent1 决定复核记录方式（建议另建 `testdata/TD-PF/REVIEW.md`，或以本报告为证据） |
| D-13 | 轻微 | `trace.py` / `ci.ps1` 的退出码不反映"需求未完成" | 有 9 项跳过 / 待执行、5 条 P0 需求未完成时 `trace.py --phase P0` 仍返回 0，`ci.ps1` 会显示成功 | Agent3：增加 `--strict`（有未完成需求即非 0），阶段退出时用它；P1a 前 |

分布：严重 1、主要 4、一般 4、轻微 4，共 13 个。
最严重的 3 个：**D-01**（干净检出无法构建）、**D-08**（TWS 最小连接程序不存在，退出标准③无从执行）、**D-02**（PF-10 再平衡计算 6 个边界无测试）。

---

## 9. Agent3 的 13 条遗留问题：测试 / 验收意见

| # | 问题（摘要） | 是否影响 P0 退出 | Agent5 意见 | 建议谁、何时 |
|---|---|---|---|---|
| 1 | 工作状态收到相同的重复 orderStatus、PendingCancel 收到 Submitted → 现按非法 + 告警 | 否 | 同意 Agent3 的判断：真实 IBKR 会重复推送，P3a 接 Paper 后会告警泛滥。现在的实现符合 Q-19#5，测试也按此写，P0 不需要改 | Agent2 提案、Agent1 裁决，**P3a 开始前**；裁决后 Agent4 改 OMS_02 测试，契约测试（TST-03）用录制序列验证 |
| 2 | orderStatus = Filled 先于 execDetails 到达，之后的成交照记 + 告警 | 否 | 同上，属正常顺序，建议"累计不超量时只记账不告警"；现状不丢钱（成交照记），只是多告警 | 同 #1，P3a 前 |
| 3 | 第 8 行第 1 次查询未找到没有"10 秒后再查"的计时动作 | 否 | 状态机返回行 8、无动作，第 2 次查询由 OMS 定时发起是合理分工；建议裁决时同时决定是否加 `StartQueryRetryTimer` 动作，便于 P3a 测试断言 | Agent1，P3a 前 |
| 4 | PF-10③ 多个负值同时出现时"合计后一次扣减"还是逐个扣减 | **是（建议 P0 退出前定）** | PF-10 在 P0 验收。变异 PF10-10 存活，证明现有样本里没有多轮扣减，读法对不对没有被验证。两种读法在精确算术下通常结果相近，但取整残差和轮数会不同。请 Agent1 书面确认现行读法，并由 Agent4 补 1 个多轮扣减样本（D-02 / D-11） | Agent1 确认 + Agent4 补样本，**P0 退出前** |
| 5 | PF-10③ 由谁吸收超出部分：CASH 与权重为 0 的成员不参与 | 否 | 同意。PF-10③ 原文是"从同类其他**标的**的目标中扣减"，CASH 不是标的、也没有 Core 层；权重 0（冻结）的成员不应被分到目标。建议 Agent1 在 06 中补一句以免以后争议 | Agent1 书面确认，P0 退出时一并处理 |
| 6 | Q-16 类内重分配模式下 C 类含 CASH 时，CASH 按权重参与分配 | 否 | 合理：Q-16 写"按同类其他未冻结标的的权重比例分配"，CASH 是 C 类显式成员（PF-05）。效果上相当于部分现金占位，没有资金风险。RSK-12 计划联动在 P3b | Agent2 确认，P3b 前 |
| 7 | `ValidateInstrument` 对 VIX、SPX 写成 STK 时拒绝，清单是否扩展 | 否 | 代码中硬编码 2 个代码可以接受作为 P0 行为；建议改为合约主数据 / 配置驱动（指数清单随 DAT-11 订阅清单维护），否则以后加 NDX、RUT 要改代码 | Agent2 提案，P1a（DAT-11 / ARC-07① 真实实现）前 |
| 8 | Replay 模式的"启动后自动交易"开关取 Paper 的值 | 否 | Replay 不连券商、不下真实单，风险低；回放应与 Paper 行为一致，取 Paper 值是合理默认。请在 06 中写明 | Agent1，P2（回放 / 回测）前 |
| 9 | 162 不含 "pacing" 时归为 {MarketData, HistoricalDataError} | 否 | **06 Q-20 已裁决**（"162：消息文本含 pacing → 限速退避；否则历史数据错误（采纳 Agent3）"），本条可关闭 | 关闭 |
| 10 | ARC-05 原文"MSVC 用 `_mul128` / `_div128`"，实现改为纯 C++ 可移植 128 位 | 否（需记录） | 本人在 Linux 用 `-DTS_INT128_FORCE_PORTABLE` 重新构建，411 个测试全过，且 Unit_ARC_05.T95 / T96 与 `__int128` 逐值比对，语义可信。这是实现方式与规格书措辞的偏离，按 §9 第 6 条须 Agent1 认可并记入变更记录；MSVC 下的正确性仍要在 Windows 跑一遍全部测试确认 | Agent1 认可 + 孟军在 Windows 跑测试（§10.2 第 5 步），**P0 退出前** |
| 11 | 覆盖率文件级排除 2 条，需 Agent1 评审 | **是**（TST-01 验收点） | 本人已评审，两条都是接口占位、理由充分，建议批准（§4.2）。Agent1 签字后 manual-results.md 中 TST-01.AC1 改为 PASS | Agent1，**P0 退出前** |
| 12 | TD-PF 样本第二人复核未做 | **是**（已由本报告完成） | 16 个正式样本全部一致（§6）。复核记录方式与 TST-07 冲突，见 D-12④ | 本条可关闭；记录方式由 Agent1 决定 |
| 13 | Windows 侧全部未验证（coverage.ps1、coverage_gate.py 路径归一化、MSVC 构建） | **是** | 本环境无法验证，列入 §10 Windows 待办；另需先修 D-01，否则 Windows 上从仓库检出同样构建失败 | 孟军执行 §10，Agent3 / Agent5 处理结果，**P0 退出前** |

---

## 10. P0 退出标准判定（§7.2）与 Windows 端待办

### 10.1 判定表

| # | 退出标准 | 本环境判定 | 依据 / 说明 |
|---|---|---|---|
| ① | 干净检出一次构建通过 | **不通过**（Linux 部分）；Windows 部分 **待 Windows 环境** | 干净检出缺 4 个源文件（D-01）。补上后 gcc / clang 构建 0 警告、411 测试全过——D-01 修复后复验即可改判"通过（Linux）"。ARC-01.AC1 的 `msbuild TradingSystem.sln` 须在 Windows 上做 |
| ② | 领域层行覆盖 100%、分支覆盖工具链结论已记录（RT-17） | **本环境部分通过**；**待 Windows 环境**（RT-17 的 clang-cl + llvm-cov 部分、VS 行覆盖工具）；**待人工**（Agent1 评审排除清单，TST-01） | Linux：domain / app 行 100%，分支 91.63% / 87.00%，结论已记入 p0-worklist §6；Windows 一半未结论 |
| ③ | 真实 IB Gateway（Paper）"连接 → managedAccounts 与 nextValidId → 读账户摘要 → 断开"，无错误码（2104/2106/2158 除外） | **待 Windows 环境**（且先要有程序，D-08） | 本环境无 IB Gateway；最小连接程序尚未编写 |
| ④ | EX 表中 P0 场景全部通过 | **通过** | 19 / 19（§7），均为单元 / 集成层，全部可在本环境执行 |
| 附 | §9 第 5 条：追溯无缺口 | **通过**（有条件） | `trace.py --phase P0` 缺口 0、未标需求的测试 0；5 条需求的"未完成"全部来自 Windows / 人工项 |
| 附 | TD-PF 第二人复核（§6.3） | **通过** | 16 / 16 一致（§6） |
| 附 | TST-04 变异存活率 < 5%（任务目标；规格书在 P3a / P3b 验收） | **未达标** | 非等价存活 15.0%（§5.3），建议 D-02..D-04 在 P0 退出前补齐 |

**P0 可以退出的前提**：D-01 修复并复验；D-02、D-03、D-04 补测试（建议）；遗留 #4、#5、#10、#11 由 Agent1 书面确认；D-08 程序交付；§10.2、§10.3 的 Windows 步骤全部通过并把结果交回 Agent5 补入本报告。

### 10.2 孟军在 Windows 电脑上要做的事（构建与测试）

前提：Agent3 已修复 D-01 并推送到仓库。全部命令在 "Developer PowerShell for VS 2026" 中执行。每一步把**命令、退出码、最后 20 行输出**截图或复制下来，交给 Agent5。

1. **准备环境（只做一次）**
   - 安装 Visual Studio 2026 Community：工作负载"使用 C++ 的桌面开发"，组件勾选 MSVC v145、Windows SDK、C++ Clang 工具（clang-cl）、Test Adapter for Google Test（§8 第 2 项）。
   - 安装支持 "Visual Studio 18 2026" 生成器的 CMake（4.2 或更新；VS 自带的版本不够时单独安装）、Git、Python 3。
   - 构建时电脑要能访问 github.com（CMake 会下载 GoogleTest 与 nlohmann/json）；不能上网时告诉 Agent3，改用 vcpkg（`TS_USE_VCPKG_DEPS=ON`）。
   - 在 `docs/test-env.md` 填 CPU、内存、磁盘类型、Windows 版本、VS / MSVC 版本。
2. **干净检出**：在一个新的空文件夹里 `git clone <仓库地址>`，然后 `cd <仓库>\trading-system\TradingSystem`。确认没有 `build` 文件夹，并确认 `src\core\domain\config\` 下有 4 个文件（D-01 已修复）。
3. **构建 + 单元 / 集成 / 故障层测试**：`scripts\build.ps1 -Clean -Configuration Release -AllLayers`。期望：退出码 0，ctest 显示 unit / int / stress / fault 全部通过。
4. **规格书原文的 msbuild 命令（ARC-01.AC1）**：`msbuild build\windows-msvc\TradingSystem.sln /p:Configuration=Release;Platform=x64`。期望：退出码 0、0 个错误。
5. **稳定性与顺序**：运行 `build\windows-msvc\tests\Release\TradingTests.exe --gtest_repeat=3 --gtest_shuffle`（路径不同时，在 `build\windows-msvc\tests` 下找 `TradingTests.exe`）。期望：3 轮都是 `411 tests ... PASSED`。这一步同时验证遗留 #10（MSVC 下的可移植 128 位实现）。
6. **Debug 配置也跑一次**：`scripts\build.ps1 -Configuration Debug -AllLayers`，期望退出码 0。
7. **覆盖率（RT-17 的 Windows 一半）**：`scripts\coverage.ps1`。期望：生成行 / 分支报告，门槛 PASS（domain / app 行 100%，分支 ≥ 90% / 85%）。如果 clang-cl + llvm-cov 跑不起来，把报错原样交回——按 TST-01④ 要降级为"三个关键模块人工审查分支表"，并由 Agent1 记入变更记录。同时记下 VS 2026 自带行覆盖工具的名称与版本。
8. **静态检查与追溯**：`python scripts\static_checks.py all`（期望退出码 0），然后
   `scripts\trace.ps1 -Phase P0 -Xml build\windows-msvc\test-results\unit.xml,build\windows-msvc\test-results\int.xml,build\windows-msvc\test-results\fault.xml`。把 `build\trace\summary.md` 交回。
9. **一键流水线**：`scripts\ci.ps1`，期望退出码 0（注意 D-13：退出码 0 不代表所有需求都完成，仍以 summary.md 为准）。
10. **冒烟（NFR-01.AC1）**：如有条件，在 Windows 10 22H2 与 Windows 11 上各做一次第 2–3 步；只有一台电脑就注明版本。

### 10.3 孟军在 Windows 电脑上要做的事（TWS / IB Gateway 最小连接验证，退出标准③）

前提：Agent3 已交付最小连接程序（D-08）并写明运行方法；规格书 §8 第 5、6 项已准备好。

1. **IBKR 端准备**：安装 IB Gateway **Stable** 版；用 **Paper 账户**（账户号以 DU 开头）登录；实盘行情已共享给 Paper。不要在手机等设备上同时登录实盘。
2. **API 设置**（Gateway 菜单 Configure → Settings → API → Settings，按 §8 第 6 项 / ACC-09）：启用 socket 客户端；只允许本机连接、受信任 IP 只有 127.0.0.1；勾选 **Read-Only API**（P0–P2 必须勾选）；Master API client ID = 7；勾选"超速时拒绝消息"；Auto restart；"Never lock"。记下 socket 端口（IB Gateway Paper 默认 **4002**；若用 TWS Paper 则为 7497）。
3. **配置**：按 Agent3 的说明填写连接配置：`mode = paper`、账户号 = 你的 DU 账户号、端口 = 第 2 步的端口、clientId = 7。注意本系统默认端口是 7497（TWS Paper）；用 Gateway 时要改成 4002。如果模式和端口不配（例如 Paper 配了 4001 / 7496），程序会按 CON-04① 拒绝连接，这是正确行为。
4. **运行最小连接程序**，保存完整日志，确认依次出现：① 连接成功；② 收到 managedAccounts，且包含你的 DU 账户号；③ 收到 nextValidId；④ 读到账户摘要（NetLiquidation、现金等）；⑤ 程序主动断开。
5. **判定**：日志中除 2104、2106、2158（行情 / 数据连接正常的提示）外**不得出现任何错误码**。若出现 326（clientId 被占用）、502（连不上）、1100（连接中断）等，把日志原样交回 Agent3。
6. **反向检查（可选，但建议）**：把配置中的账户号故意改错 1 位再运行，确认程序在发出任何请求前就断开并提示"账户与模式不符"（CON-04②）。
7. **交回结果**：日志（账户号只保留后 4 位，其余用 * 代替，TST-07）、Gateway 版本号、TWS API 版本号、运行日期。Agent5 据此改判退出标准③并更新本报告。

---

## 11. 未覆盖项及原因

| 项 | 原因 | 何时补 |
|---|---|---|
| ARC-01.AC1（msbuild .sln）、NFR-01.AC1 / AC2、VS 行覆盖、clang-cl 分支覆盖（RT-17 Windows 半） | 本环境无 Windows / MSVC | §10.2，P0 退出前 |
| ARC-01.AC2 第二部分、AC3（TradingApp 的 include 与定点运算检查） | `src/app` 无源码（Qt 界面壳在 P1a） | P1a |
| P0 退出标准③（真实 IB Gateway Paper） | 无 IB Gateway；最小连接程序未写（D-08） | §10.3，P0 退出前 |
| NFR-08.AC2 性能报告 | 须在参考机上用 Release x64 测量 | 有性能类验收的阶段 |
| TST-05.AC1（缺陷修复附复现测试的代码评审） | 人工评审项；P0 尚无修复记录 | D-01..D-04 修复时由 Agent1 / Agent5 评审 |
| 对账结果 | P0 不连接真实券商 | P1a 起 |
| 内置日历与 TD-CAL-01 逐字节核对（IR-07） | 内置日历未交付（D-07） | P1a 前 |
| Mull 自动变异测试 | TST-04 中为可选增强；本次用 115 个手工变异代替 | P3a 前决定 |

---

## 12. 可复现性（本报告用到的命令与文件）

- 干净检出：`/tmp/a5-verify`；工作目录副本：`/tmp/a5-ws/TS`（构建目录 `build/linux-gcc-debug`、`build/linux-clang-coverage`、`build/gcc-portable-int128`、`build/gcc-asan-ubsan`、`build/gcc-release`、`build/clang-release`）。
- 覆盖率原始输出：`/tmp/a5-ws/TS/build/linux-clang-coverage/coverage/{summary.txt,gate.txt}`；追溯：`/tmp/a5-ws/TS/build/trace/summary.md`。
- 变异测试：清单 `/tmp/a5-tools/mutants.py`、执行器 `/tmp/a5-tools/run_mutants.py`、结果 `/tmp/a5-tools/mutation-results.jsonl`（工作副本 `/tmp/a5-mut`）。
- TD-PF 复核：`/tmp/a5-tools/tdpf_recalc.py`、自检 `/tmp/a5-tools/selfcheck.py`、多轮扣减模拟 `/tmp/a5-tools/deduct_sim.py`。
- 以上都在 `/tmp`，不在仓库中，容器重启后会丢失；如需按 TST-04"结果存档"，请 Agent3 / Agent4 决定是否把复核器与变异清单放入 `scripts/`。

签名：Agent5，2026-11-29
