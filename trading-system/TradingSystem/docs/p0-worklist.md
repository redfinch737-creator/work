# P0 工作清单与测试索引（Agent3 → Agent4）

> 规格书：`03-requirements-spec-v1.2.md`（冻结 v1.2.1）；冻结记录：`05-freeze-record.md`。
> 本文是 Agent4 写测试的**索引**：每条 P0 需求的验收点（.ACn）、相关 §4 规则与 EX 场景 → 被测头文件与函数 → 预期测试文件与测试编号。
> 头文件中的 Doxygen 注释（`@req` / `@ex` / `@rule`）写明了行为、单位与错误码，测试以头文件 + 规格书为准；二者不一致时以规格书为准并提问（§9 第 6 条）。
> 日期：2026-11-29　作者：Agent3（生产工程）
> **P0 实现阶段（第 3 步）的实现说明、测试修改清单、遗留问题与覆盖率结果见 `docs/p0-implementation-notes.md`**；本文 §9 的 Q-xx 已由 06 裁决。

---

## 0. 使用说明

### 0.1 测试命名与标注（§9 第 2、3 条；层级前缀见待澄清 Q-01）

```cpp
TEST(Unit_PF_10, T02_CoreTargetNegativeRedistributed) {          // ⇔ T-PF-10-02，层级 Unit
  ts::testing::Trace({.req = "PF-10", .ac = "PF-10.AC2", .ex = "EX-PF-06", .dataset = "TD-PF-07", .rule = "", .type = 'U'});
  ...
}
```

- 套件名 = `<层级>_<需求编号，短横线换下划线>`；层级 ∈ `Unit` / `Int` / `Stress` / `Fault` / `Sys`。测试名 = `Tnn_<描述>`。
- 一个测试覆盖多条需求：`.req = "PF-10,RSK-04"`；多个验收点：`.ac = "PF-10.AC1,PF-10.AC3"`。
- 追溯：`TradingTests --gtest_output=xml:x.xml` → `python3 scripts/trace.py x.xml --spec ../03-requirements-spec-v1.2.md --phase P0`。

### 0.2 文件位置

| 层级 | 目录 | CTest 标签 / 命令 |
|---|---|---|
| 单元 U | `tests/unit/<REQ>_<主题>Test.cpp` | `ctest -L unit`（`--gtest_filter=Unit_*`） |
| 集成 I | `tests/int/<REQ>_<主题>Test.cpp` | `ctest -L int` |
| 故障注入 F / 压力 P | `tests/fault/`、`tests/stress/` | `ctest -L fault` / `-L stress` |
| 系统 S（Paper） | `tests/sys/` | 本环境不运行 |
| 脚本 / 人工 | `scripts/*`，结果写进 Agent5 报告（TST-09②） | — |

新 `.cpp` 放进对应目录即被 CMake（`CONFIGURE_DEPENDS` glob）自动收入 TradingTests。

### 0.3 可用的测试设施

| 设施 | 头文件 | 说明 |
|---|---|---|
| 追溯标注 | `tests/support/Trace.h` | `ts::testing::Trace({...})` |
| 测试数据读取 | `tests/support/TestData.h` | `ReadTestDataFile("TD-CAL-01/td-cal-01.csv")`（禁止逃出 testdata/，TST-02③）；启动时 SHA-256 校验（TST-07） |
| Fake 时钟 | `tests/fakes/FakeClock.h` | `ISettableClock`；`AdvanceTo/AdvanceBy`、`FiredLog()` |
| Fake 券商 | `tests/fakes/FakeBroker.h` | 脚本回放 TD-IB、直接注入 `Emit*`、请求记录 `CountRequests` / `OrderEntryRequestCount` / `NonConnectionRequestCount` |
| TD-IB 解析 | `tests/fakes/TdIbScript.h` | `ParseTdIbScript(jsonl, metaJson)` |
| 故障注入 | `tests/fakes/FaultRegistry.h` | 名称开关 `fault::k*`（TST-09①） |
| 其他 Fake | `FakeMarketData.h`、`FakeStorage.h`、`FakeNotifier.h`、`FakeMiscPorts.h` | 每个接口一个 Fake（ARC-02.AC1） |
| JSON | `<nlohmann/json.hpp>` | 仅测试可用（TD-PF、TD-IB）；TradingCore 不可用 |

**注意：Fake 也是空实现**（本步只交付接口与骨架）。Agent4 写测试时按 Fake 头文件注释中的"行为约定"使用；Fake 的实现与业务实现一起在下一步完成。
若 Agent4 认为某个 Fake 的约定不够用，请在测试评审中提出，Agent3 补接口。

### 0.4 统一的错误与数值约定（断言时请据此）

- 失败一律 `Result` / `Status` 带 `ErrorCode`；断言 `r.error().code`，**不要断言 message 文本**。
- 空实现返回 `ErrorCode::NotImplemented`——当前所有业务测试都应失败（红），这是预期的。
- 唯一异常 `ts::NumericError`（溢出 / 除零），用 `EXPECT_THROW(..., ts::NumericError)`；应用层经 `CalculationGuard` 后变成 `ErrorCode::CalculationAborted`。
- 定点：Money / Price / Quantity raw = 值 × 10⁴；Ratio raw = 值 × 10⁶（1 个百分点 = 10'000）。构造期望值建议用 `FromRaw`（不依赖被测的 Parse）。
- 时间：`TimestampUtc` 毫秒；构造期望值建议直接写毫秒常量或用独立计算（不依赖被测的 `MakeUtc` / `eastern::ToUtc`，避免同源错误）。

---

## 1. P0 范围与纳入理由

### 1.1 §7.2 列出的 P0 条目

ARC-01..08；ACC-03；CON-04（逻辑）、CON-08；PF-03/04/05/06/07/08/10/20 的纯逻辑；RSK-06；NFR-04/07/08；TST-01/02/05/07/08/09 框架；
数据集 TD-CAL-01、TD-BAR-01、TD-PF、TD-CFG-01、首批手工 TD-IB。

### 1.2 §7.2 未列出、但按 §7.1 与 v1.0 决策一并纳入的依赖

| 模块 | 头文件 | 纳入理由 | 验收阶段 |
|---|---|---|---|
| 定点数 / 128 位运算 | `domain/numeric/FixedPoint.h`、`Int128.h`、`Rounding.h` | ARC-05（P0）本身；所有金额计算的基础 | P0 |
| 美东时间与交易日历 | `domain/time/Time.h`、`domain/calendar/*.h`、`ports/ITradingCalendar.h` | ARC-03（P0）；PF-06 评估时机、PF-20 冷却 / 推迟都依赖 | P0 |
| 层账本（持仓三层、层现金、锚点） | `domain/portfolio/Position.h` | PF-07、PF-08②③、PF-10③ 的输入；§4.1 小数股（EX-PF-15） | P0 |
| 日内额度确定 | `domain/portfolio/IntradayQuota.h` | PF-07.AC2；§4.5 d | P0（PF-07.AC2）/ P4（EX-AD-11） |
| 价格口径 | `domain/pricing/PriceResolver.h` | PF-08④ / PF-08.AC3 | P0 |
| 有效目标（止损冻结现金占位） | `domain/rebalance/EffectiveTarget.h` | PF-10① 用"有效目标"；TD-PF 要求含"止损冻结标的"样本（§6.3） | P0 计算 / RSK-12 冻结 P3a |
| 订单状态机（§4.4） | `domain/order/OrderStateMachine.h` | v1.0 决策"P0 骨架"含订单状态机；TST-08 回放 TD-IB 的期望最终状态需要它；纯逻辑 | OMS-02 验收 P3a（建议 Agent4 在 P0 就写 §4.4 逐行测试） |
| 订单号分配 | `domain/order/OrderIdAllocator.h` | ARC-08③（P0） | P0 |
| 订单类型、orderRef | `domain/order/OrderTypes.h` | IBroker 接口定义需要；OMS-04 格式 | P3a |
| 业务事件队列与排序 | `domain/events/BusinessEvent.h` | ARC-04（P0） | P0 |
| 回放引擎 | `app/ReplayEngine.h` | v1.0 决策"P0 骨架"含回放引擎；ARC-04.AC1、NFR-04.AC1、TST-02 集成层 = "Fake 券商 + 回放引擎" | P0 |
| 账本与规范化导出 | `domain/ledger/Ledger.h`、`domain/common/Sha256.h` | NFR-04、ARC-05.AC3 | P0 |
| 计算保护 / 自动交易暂停 | `app/CalculationGuard.h`、`app/AutoTradingController.h` | ARC-05.AC2"产生计算错误事件、自动交易暂停" | P0 |
| 启动顺序 | `app/StartupSequence.h`、`ports/ISingleInstanceLock.h` | ARC-06、ARC-08①④、CON-04①③ | P0 |
| 券商装饰器 | `app/BrokerGuards.h` | CON-04②（AccountVerifiedBroker）、CON-08（OrderEntryGuardBroker） | P0 |
| 日历核对 | `app/CalendarCrossCheck.h` | ARC-03.AC3 | P0 |
| 再平衡监控编排 | `app/RebalanceMonitor.h` | PF-06 评估时机（PF-06.AC5）、PF-20 规则 4 | P0 |
| 应用事件接收者 | `app/AppEvents.h` | P0 中"产生事件 / 提醒"的验收点需要可观测的出口（EVT 在 P3b） | P0 |
| 全局限速器（骨架） | `domain/throttle/GlobalRateLimiter.h` | ARC-07⑤ 列为 P0 公共模块；规则 OMS-05 | 接口 P0 / 验收 P3a |
| 行情线分配器（骨架） | `domain/marketdata/MarketDataLineAllocator.h` | ARC-07⑥ 列为 P0 公共模块；规则 DAT-12 | 接口 P0 / 验收 P1b |
| Fake 全家 | `tests/fakes/*` | ARC-02（P0：接口与 Fake）、TST-08、TST-09 | P0 |

---

## 2. 需求逐条索引

列说明：**验收点** = 规格书验收标准中的 ①②③（§9 第 3 条记作 .AC1/.AC2/…）；**被测** = 头文件 → 函数 / 类；
**测试** = 建议的测试文件与编号区间（编号区间取自规格书"测试"列，具体分配由 Agent4 定）。

### 2.1 ARC 架构约束

| 验收点 | 内容 | 规则 / 场景 | 被测 | 测试文件 · 编号 · 类型 |
|---|---|---|---|---|
| ARC-01.AC1 | 干净检出一次构建通过（规格书原文为 msbuild；本环境为 CMake 预设） | — | `CMakeLists.txt`、`CMakePresets.json`、`scripts/build.sh` / `build.ps1` | 脚本 · T-ARC-01-01 · I（Linux 已验证；**msbuild/VS 2026 本环境无法完成**） |
| ARC-01.AC2 | TradingCore 不 include Windows/Qt/TWS/SQLite；TradingApp 只 include `app/` 与 Infra 工厂头 | — | `scripts/static_checks.py includes` | 脚本 · T-ARC-01-02 · I（App 部分待 Qt） |
| ARC-01.AC3 | TradingApp 中无定点金额算术 | — | `scripts/static_checks.py includes`（启发式） | 脚本 · T-ARC-01-03 · I（待 Qt） |
| ARC-02.AC1 | 每个接口两种实现均存在且各有测试 | ARC-02 列表 13 个接口 + ISingleInstanceLock | `domain/ports/*.h`（IBroker、IMarketDataFeed、IHistoricalData、IClock/ISettableClock、IStorage、INotifier、IInstrumentRepository、ITradingCalendar、IConfigStore、IAccountData、ISecretStore、IJournal、IFlexReport、ISingleInstanceLock）；Fake 见 §3 | `tests/unit/ARC_02_FakesTest.cpp` · T-ARC-02-01 · U（Fake 部分；**真实实现 P1a**） |
| ARC-02.AC2 | TradingCore 能用 clang 编译 | RT-17 | 预设 `linux-clang-coverage` | 脚本 · T-ARC-02-02 · I（**已验证**，见 §6） |
| ARC-03.AC1 | TD-CAL-01 中 7 个日期的开收盘 UTC 一致 | EX-TM-01、EX-TM-03；§4.5 h | `calendar/TradingCalendar.h`：`ParseCalendarCsv`、`DataTradingCalendar::SessionOn/IsTradingDay/IsWithinRth/NextTradingSession/PreviousTradingSession/SessionContaining/NextOpenAfter`；`time/Time.h`：`eastern::ToUtc/FromUtc/IsDaylightTime/TradingDayKeyOf`、`MakeUtc`、`ToIso8601`、`ParseIso8601Utc` | `tests/unit/ARC_03_TradingCalendarTest.cpp`、`ARC_03_EasternTimeTest.cpp` · T-ARC-03-01..05 · U · TD-CAL-01 |
| ARC-03.AC2 | Fake 时钟跨越 2026-03-08 02:00 ET 与 2026-11-01 02:00 ET 时定时器不丢、不重 | EX-TM-01；§4.5 j | `calendar/EtSchedule.h`：`NextEtOccurrence`、`EtDailyTimer`；`FakeClock` | `tests/unit/ARC_03_EtScheduleTest.cpp` · T-ARC-03-06..08 · U |
| ARC-03.AC3 | 日历与合约交易时段不一致时产生 1 条提醒 | Q-26 | `calendar/TradingCalendar.h`：`CompareWithContractHours`；`app/CalendarCrossCheck.h`：`Run` | `tests/unit/ARC_03_CalendarCrossCheckTest.cpp` · T-ARC-03-09 · U |
| ARC-03.AC4 | 电脑时区 / TWS 登录时区为美东与美中各跑一次，入库 UTC 一致 | RT-12 类实测 | TradingInfra 历史数据适配 | **P1a**（T-ARC-03-10，契约测试 S）——本环境无法完成 |
| ARC-04.AC1 | 同一输入事件序列运行两次，规范化账本导出 SHA-256 相同 | NFR-04 | `app/ReplayEngine.h`：`Run/Processed`；`ledger/Ledger.h`：`ExportCanonicalLedger`；`common/Sha256.h` | `tests/int/ARC_04_ReplayDeterminismTest.cpp` · T-ARC-04-01 · I |
| ARC-04.AC2 | 同一时间戳的 5 类事件打乱输入顺序运行 10 次，处理顺序相同 | EX-AD-12 | `events/BusinessEvent.h`：`EventOrderLess`、`BusinessEventQueue::Post/PopDue/PopNext`；`ReplayEngine` | `tests/unit/ARC_04_EventOrderingTest.cpp` · T-ARC-04-02 · U |
| ARC-04.AC3 | 回测期间注入实时行情，NFR-02 仍达标 | NFR-02（P3a） | — | **P3a**（T-ARC-04-03，P 类）——依赖 NFR-02 与回测（P2），见 Q-29 |
| ARC-05.AC1 | 舍入边界样本（0.00005、−0.00005、0.1 + 0.2）与预期表一致 | EX-NM-02 | `numeric/FixedPoint.h`：`Fixed::Parse/FromDouble/ToString/FromUnits`、`MulPriceQty`、`MulMoneyRatio`、`RatioOf`、`DivMoneyByPrice`、`DivMoneyByQty`、`MulPriceRatio`、`WholeShares`、`FractionalShares`、`PercentPoints`；`numeric/Int128.h`：`MulDiv`、`DivRound` | `tests/unit/ARC_05_FixedPointTest.cpp` · T-ARC-05-01 · U（预期表由 Agent4 编写） |
| ARC-05.AC2 | 价格 × 股数接近 int64 上限时触发异常、事件，且自动交易进入暂停 | EX-NM-01；RSK-13⑥ | `Int128.h`：`CheckedAdd/Sub/Mul`、`MulDiv` 抛 `NumericError`；`app/CalculationGuard.h`：`Run`；`app/AutoTradingController.h`：`Pause/IsActive/PauseReasons` | `tests/unit/ARC_05_FixedPointTest.cpp`（抛异常）+ `ARC_05_CalculationGuardTest.cpp`（事件 + 暂停） · T-ARC-05-02 · U |
| ARC-05.AC3 | 账本表结构中无 double 字段 | — | `ledger/Ledger.h`：`LedgerColumns()`（P1b SQLite 表结构须一致） | `tests/unit/ARC_05_LedgerSchemaTest.cpp` · T-ARC-05-03 · U |
| ARC-06.AC1 | 未输入或输错后 4 位时不进入 Live | CON-04③；Q-22 | `account/AccountMode.h`：`VerifyLiveConfirmation`；`app/StartupSequence.h`：`Run` | `tests/unit/ARC_06_LiveConfirmationTest.cpp` · T-ARC-06-01 · U |
| ARC-06.AC2 | 见 CON-04 | — | 同 CON-04 | T-ARC-06-02（引用 CON-04 测试，`.req = "ARC-06,CON-04"`） |
| ARC-07.AC1 | 错误码表覆盖本文全部错误码，每个码一个测试 | 码表见 `IbErrorCodes.h` 文件头；Q-20 | `broker/IbErrorCodes.h`：`ClassifyIbError`、`KnownIbErrors` | `tests/unit/ARC_07_IbErrorCodesTest.cpp` · T-ARC-07-01（参数化：100、162(pacing / 非 pacing)、326、354、502、504、1100、1101、1102、1300、2104、2106、2110、2158、10197、表外码） · U |
| ARC-07.AC2 | 同名代码、不同交易所的两个合约不混淆 | Q-15 | `instrument/Instrument.h`：`ValidateInstrument`、`InstrumentCatalog::Upsert/Get/FindBySymbol/ListBySymbol` | `tests/unit/ARC_07_InstrumentCatalogTest.cpp` · T-ARC-07-02 · U |
| ARC-07.AC3 | 旧版本配置样本（TD-CFG-01）自动迁移到新版本且值不变 | Q-28 | `config/ConfigCodec.h`：`MigrateConfigText`、`ReadSchemaVersion`、`ParseConfig`、`SerializeConfig` | `tests/unit/ARC_07_ConfigMigrationTest.cpp` · T-ARC-07-03 · U · TD-CFG-01/schema-v0 |
| （ARC-07② 支撑） | 默认值 = §4.6；运行中可改标记 = §4.6 | §4.6 全表 | `config/TradingConfig.h`：`TradingConfig{}`、`DefaultTradingConfig`；`ConfigFields()`、`CheckRuntimeModifiable` | `tests/unit/ARC_07_ConfigDefaultsTest.cpp`（建议逐项对 §4.6；`.req = "ARC-07"`，不占验收点） |
| ARC-08.AC1 | 第二个实例启动后退出且不连接券商 | EX-AD-01 | `app/StartupSequence.h`：`Run`（`ISingleInstanceLock`）；`FakeSingleInstanceLock::SetHeldByOtherInstance`；`FakeBroker::CountRequests(Connect)` | `tests/int/ARC_08_StartupSequenceTest.cpp` · T-ARC-08-01 · I |
| ARC-08.AC2 | Fake 券商返回较小的 nextValidId 时，新订单编号不与历史重复 | EX-AD-03；TD-IB-28 | `order/OrderIdAllocator.h`：`OnBrokerNextValidId/Allocate/LocalMax/OnDisconnected` | `tests/unit/ARC_08_OrderIdAllocatorTest.cpp` · T-ARC-08-02 · U |
| ARC-08.AC3 | 强杀进程后重启能识别为非正常退出 | CON-01③ | `app/StartupSequence.h`：`Run/MarkCleanShutdown`；`ports/IStorage.h` `kShutdownMarkerKey`；`FakeStorage::SeedMeta` | `tests/int/ARC_08_StartupSequenceTest.cpp` · T-ARC-08-03 · I（真实强杀属 F 类，P3a NFR-03） |

### 2.2 ACC / CON / RSK

| 验收点 | 内容 | 规则 / 场景 | 被测 | 测试文件 · 编号 · 类型 |
|---|---|---|---|---|
| ACC-03.AC1 | 配置 schema 中无 password / pwd / passwd / secret 字段 | — | `config/ConfigCodec.h`：`ConfigFields()`、`IsForbiddenSecretKey`、`ParseConfig`（遇到这类键 → `ConfigForbiddenKey`） | `tests/unit/ACC_03_NoPasswordInConfigTest.cpp` · T-ACC-03（AC1 部分） · U |
| ACC-03.AC2 | 源码搜索上述关键字只出现在排除清单内 | — | `scripts/static_checks.py keywords` + `scripts/acc03-allowlist.txt` | 脚本 · T-ACC-03（AC2 部分） · I（当前 PASS） |
| CON-04.AC1 | 错配的配置样本（TD-CFG-01）不发起连接 | CON-04①；RT-12；Q-21 | `account/AccountMode.h`：`CheckPreConnect`、`ModeOfDefaultPort`、`ParseRunMode`；`app/StartupSequence.h`（失败时 `FakeBroker` 的 Connect 次数 = 0） | `tests/unit/CON_04_AccountModeTest.cpp` · T-CON-04-01 · U · TD-CFG-01 |
| CON-04.AC2 | Fake 券商返回不匹配账户号时，断开前发出的请求数 = 0 | CON-04②；EX-SC-01（P1a 集成） | `account/AccountMode.h`：`CheckManagedAccounts`、`SplitManagedAccounts`；`app/BrokerGuards.h`：`AccountVerifiedBroker`；`FakeBroker::NonConnectionRequestCount` | `tests/int/CON_04_ManagedAccountsGateTest.cpp` · T-CON-04-02 · I · TD-IB-27 + TD-CFG-01/paper-ok |
| （CON-04③） | Live 启动须输入后 4 位 | ARC-06 | `VerifyLiveConfirmation` | `tests/unit/CON_04_AccountModeTest.cpp` · T-CON-04-03 · U |
| CON-08.AC1 | P2 构建中调用下单返回 ORDER_DISABLED | — | `app/BrokerGuards.h`：`OrderEntryGuardBroker::PlaceOrder/ModifyOrder/CancelOrder/OrderEntryEnabled`；`common/BuildInfo.h`：`OrderEntryCompiledIn` | `tests/unit/CON_08_OrderEntryGuardTest.cpp` · T-CON-08 · U（断言 `ErrorCode::OrderDisabled`；本构建 `TS_ORDER_ENTRY_ENABLED=OFF`） |
| CON-08.AC2 | Fake 与真实券商收到的下单请求数 = 0 | — | `FakeBroker::OrderEntryRequestCount` | 同上（Fake 部分）；**真实券商部分在 Windows P0 最小连接 / P1a 验证** |
| RSK-06.AC1 | 配置中无法开启杠杆 | DV-07；Q-23 | `risk/LeveragePolicy.h`：`kLeverageAvailable`、`IsForbiddenLeverageKey`；`ParseConfig`（`leverage.*` → `ConfigForbiddenKey`）；`ConfigFields()` 无 leverage 键 | `tests/unit/RSK_06_LeverageDisabledTest.cpp` · T-RSK-06 · U · TD-CFG-01（forbidden-leverage，待补） |

### 2.3 PF 组合管理（纯逻辑）

| 验收点 | 内容 | 规则 / 场景 | 被测 | 测试文件 · 编号 · 类型 |
|---|---|---|---|---|
| PF-03.AC1 | 40/30/31 被拒绝 | EX-NM-03（99、101） | `portfolio/Target.h`：`ValidateTargetPercent` → `TargetSumNot100`；分量越界 → `TargetComponentOutOfRange` | `tests/unit/PF_03_TargetTest.cpp` · T-PF-03-01 · U |
| PF-03.AC2 | 0/0/100 被接受 | EX-NM-04 | 同上；`ValidateIntraClassWeights`（目标为 0 的类允许空权重列表） | T-PF-03-02 · U |
| PF-03.AC3 | 修改后版本号 +1、旧版本可查 | — | `TargetHistory::AddVersion/Current/Get/EffectiveAt/Restore` | T-PF-03-03 · U |
| （PF-03 "某类为 0 → 现有持仓全部列入卖出计划"） | — | EX-NM-04；**Q-03** | `RebalancePlanner::Compute`（TD-PF-09） | 归入 `PF_10_RebalancePlannerTest.cpp`（`.req = "PF-03,PF-10"`） |
| PF-04.AC1..AC4 | 33.4/33.3/33.3→34/33/33；50.5/49.5/0→51/49/0；33.3333/33.3333/33.3334→33/33/34；33.5/33.5/33.0→34/33/33 | 余数相同 A→B→C | `portfolio/LargestRemainder.h`：`LargestRemainderPercent`（直接喂 Ratio）、`SuggestInitialTarget`（喂类别市值） | `tests/unit/PF_04_LargestRemainderTest.cpp` · T-PF-04-01..04 · U（建议每条同时测两个入口） |
| PF-05.AC1 | 三只等权 → 34/33/33 | 余数相同按列表顺序 | `EqualWeightPercents` | `tests/unit/PF_05_IntraClassWeightsTest.cpp` · T-PF-05-01 · U |
| PF-05.AC2 | C 类 TLT 50 / CASH 50、目标 30,000 → 15,000 / 15,000 | PF-10② | `portfolio/IntraClassAllocation.h`：`AllocateClassTarget`、`ToMemberWeights` | T-PF-05-02 · U |
| PF-05.AC3 | CASH 目标低于缓冲时被提升到缓冲值并说明 | §4.6 现金缓冲；**Q-04** | `AllocateClassTarget`（`MemberTarget::raisedToCashBuffer/note`）、`MaxOfFloorAndNavPct` | T-PF-05-03 · U |
| （PF-05 其他） | 权重校验、CASH 只在 C 类、CASH 建议值 | Q-06 | `ValidateIntraClassWeights`、`SuggestWeightsFromValues` | 同文件，补充测试 |
| PF-06.AC1 | 偏离 4.99 / 5.00 / 5.01 个百分点 → 不触发 / 触发 / 触发 | ≥ 含等于 | `rebalance/Triggers.h`：`WeightDeviationTrigger::Evaluate`、`TriggerSet` | `tests/unit/PF_06_TriggersTest.cpp` · T-PF-06-01..03 · U（用 `PercentPointsE4(49900)` 等构造） |
| PF-06.AC2 | 盈亏 9.99% / 10.00% → 不触发 / 触发 | — | `ClassPnLTrigger::Evaluate`；`rebalance/Baseline.h`：`ComputeClassPnL` | T-PF-06-04..05 · U |
| PF-06.AC3 | EX-PF-03（手动买入不算盈亏）不触发 | EX-PF-03、EX-PF-04（反例：成本价起点会无限触发）；PF-06② 公式 | `ClassFlowAccumulator::RecordTrade/RecordTransferIn/Out/RecordCashDividend/Reset`、`ComputeClassPnL`、`MakeBaselineAtCompletion` | T-PF-06-06..07 · U |
| PF-06.AC4 | 季度首日为节假日时顺延 | EX-TM-03；§4.5 i；**Q-12** | `PeriodicTrigger::Evaluate/PeriodEvaluationTime/FiredPeriods`（+ `DataTradingCalendar` 或 `FakeTradingCalendar`） | T-PF-06-08 · U · TD-CAL-01 |
| PF-06.AC5 | 休市时 Fake 时钟前进 1 小时，事件 0 个 | EX-TM-03 | `app/RebalanceMonitor.h`：`OnMinuteBarClose`（步骤 1 休市直接返回）；`FakeAppEventSink::Count` | `tests/unit/PF_06_RebalanceMonitorTest.cpp` · T-PF-06-09..10 · U |
| （PF-06 "含过期行情标的的类别本次不评估"） | — | PF-08④；**Q-13** | `PortfolioValuation::classEvaluable`、`TriggerContext::classEvaluable` | 同上 |
| PF-07.AC1 | EX-PF-01（波段卖出）与 EX-PF-02（日内卖出）不改变类别比例、不触发 | §4.1 市值口径 | `portfolio/Valuation.h`：`ValuePortfolio`；`portfolio/Position.h`：`ApplySellFill`（层现金）；+ `WeightDeviationTrigger` | `tests/unit/PF_07_ValuationTest.cpp` · T-PF-07-01..02 · U · TD-PF-12/13 |
| PF-07.AC2 | 开盘后启动且无前一日持仓时日内层被禁用 | §4.5 d；AS-01 锁定 | `portfolio/IntradayQuota.h`：`DetermineIntradayQuota` | T-PF-07-03 · U |
| PF-08.AC1 | EX-PF-08：100 股锚点 200，买入 50 股 @300 → 233.33；卖出后不变 | §4.2 第 2、4 行；**Q-08** | `Position.h`：`ApplyBuyFill`（`BuySource::Rebalance`）、`ApplySellFill`、`StopPriceFromAnchor`（止损价 221.67） | `tests/unit/PF_08_PositionAndPriceTest.cpp` · T-PF-08-01 · U |
| PF-08.AC2 | 再平衡完成后基准更新、成本价按券商口径 | PF-06② | `MakeBaselineAtCompletion`；`SetBrokerAverageCost` | T-PF-08-02 · U |
| PF-08.AC3 | 休市与过期时的显示与触发行为正确 | EX-MD-04（零成交用中间价） | `pricing/PriceResolver.h`：`ResolveCurrentPrice`（`ResolvedPrice::basis/usableForTriggers/usableForOrders/displayNote`） | T-PF-08-03..04 · U |
| PF-08.AC4 | 净值偏差 0.6% 时计划不生成 | **Q-10** | `Valuation.h`：`ComputeNetLiquidation`、`CheckNetLiquidationDeviation` → `NetLiqDeviation`；`RebalancePlanner::Compute` 同样返回该错误；`RebalanceMonitor` 发布 `NetLiqDeviationAlert` | T-PF-08-05 · U · TD-PF-14 |
| （PF-08③） | Swing 入场价；Core→Swing 划拨按最新价 | **Q-09** | `ApplyBuyFill(Layer::Swing)`、`TransferCoreToSwing` | 同文件补充 |
| PF-10.AC1 | 每个 TD-PF 样本的计划与手工预期 JSON 完全相等 | ①–⑧；EX-PF-13；EX-PF-15；**Q-05/07/17/18/27** | `rebalance/RebalancePlanner.h`：`RebalancePlanner::Compute`（输入 `PlannerInput`，输出 `RebalancePlan`：`items/classes/members/...`）；`rebalance/EffectiveTarget.h`：`ComputeEffectiveTarget`；`IFeeEstimator`（`FakeFeeEstimator`） | `tests/unit/PF_10_RebalancePlannerTest.cpp` · T-PF-10-01..10（建议参数化：每个 TD-PF 文件一个用例） · U · TD-PF-01..14 |
| PF-10.AC2 | EX-PF-06（Core 目标为负）：不下 TSLA 单，NVDA 目标扣减为 15,000 | PF-10③ | 同上（`MemberPlanDetail::coreTargetRaw/coreTargetFinal`） | T-PF-10-11..12 · U · TD-PF-07 |
| PF-10.AC3 | 计划后偏离 ≥ 1 个百分点的类别都带枚举内原因代码 | PF-10⑧；`PlanReason` 7 个值 | `ClassPlanSummary::projectedDeviationPp/reasons/unreachable` | T-PF-10-13..14 · U |
| PF-20（§4.3 第 1 条） | 偏离持续存在时未处理事件数始终 ≤ 1 | — | `rebalance/TriggerSuppressor.h`：`Decide` → `SuppressedPendingEvent`；`OnEventRaised`；`PendingCount` | `tests/unit/PF_20_TriggerSuppressorTest.cpp` · T-PF-20-01 · U |
| PF-20（第 2 条） | EX-PF-05：偏离 5.2 不变一天只报 1 次；否决后 1 小时偏离扩大到 7.3 → 新事件 1 个 | EX-PF-05；**Q-14** | `OnEventClosed(Rejected/TimeoutCancelled/Voided)`、`Decide` → `SuppressedCooldown`、`InCooldown`；`SuppressionConfig` | T-PF-20-02 · U · TD-CAL-01（"下一个交易日开盘"） |
| PF-20（第 3 条） | 15:35 成立的触发在次日 09:31 后重新评估 | 提前收盘日同样按实际收盘 | `Decide` → `DeferredToNextOpen` | T-PF-20-03 · U |
| PF-20（第 4 条） | EX-PF-07：三类同涨 10% → 盈亏触发器触发、计划为空、事件 0、基准重置 | EX-PF-07；**Q-16b** | `app/RebalanceMonitor.h`：`OnMinuteBarClose`（步骤 5a）；`IPortfolioStateProvider::ResetBaseline`；`AppEventKind::EmptyPlanBaselineReset`；`RebalancePlan::IsEmpty` | `tests/unit/PF_20_RebalanceMonitorTest.cpp` · T-PF-20-04 · U |
| PF-20（第 5 条） | 同一 bar 内条件反复成立只产生 1 个事件 | — | `StrategyBarDeduper::TryFire/PurgeBefore` | `PF_20_TriggerSuppressorTest.cpp` · T-PF-20-05 · U |
| PF-20（第 6 条） | 执行中新事件 0 个 | — | `SuppressionContext::classPlanExecuting` → `SuppressedPlanExecuting` | T-PF-20-06 · U |
| PF-20（第 7 条） | 暂停期间该类事件 0 个 | PF-10③ unreachable | `PauseClass/ResumeClass/IsClassPaused` → `SuppressedClassPaused`；`RebalanceMonitor` 步骤 5b | T-PF-20-07 · U |
| PF-20（第 8 条） | Kill Switch 只读：可执行事件 0 个，日志有"已抑制" | EX-AD-05（P3a） | `SuppressionContext::readOnly` → `SuppressedReadOnly`；`AppEventKind::TriggerSuppressedLog` | T-PF-20-08 · U |

### 2.4 NFR / TST

| 验收点 | 内容 | 被测 / 交付物 | 测试 · 类型 |
|---|---|---|---|
| NFR-04.AC1 | 同一回放运行两次，规范化账本导出 SHA-256 相同 | `ledger/Ledger.h`：`ExportCanonicalLedger`（格式定义在文件头）、`LedgerColumns`；`common/Sha256.h`：`Sha256/Sha256Hex`（建议用 FIPS 180-4 标准向量："" 与 "abc"）；`app/ReplayEngine.h`；编译选项 `-ffp-contract=off` / `/fp:strict`（`cmake/CompilerOptions.cmake`） | `tests/unit/NFR_04_CanonicalLedgerTest.cpp`（格式、排序、Sha256 向量）+ `tests/int/ARC_04_ReplayDeterminismTest.cpp`（`.req = "ARC-04,NFR-04"`） · T-NFR-04-01 · U/I |
| NFR-04.AC2 | 指标导出逐值误差 ≤ 1e-9 | 指标在 STR-05（P2） | **P2**（T-NFR-04-02），见 Q-29 |
| NFR-07.AC1 | 构建脚本输出依赖与许可清单，检查 Qt 模块无 GPL | `dependencies.json`、`scripts/static_checks.py licenses`（`deps-check.ps1`） | 脚本 · T-NFR-07 · I（当前 PASS；nlohmann/json 待登记 Q-24） |
| NFR-08.AC1 | 单元与集成测试中调用真实睡眠的次数 = 0（静态检查） | `scripts/static_checks.py no-sleep`（扫描 src/core、tests/unit、tests/int、tests/fakes、tests/support） | 脚本 · T-NFR-08-01 · I（当前 PASS） |
| NFR-08.AC2 | 性能报告含参考机信息与三个统计值 | `docs/test-env.md`（待 Agent4 填参考机） | T-NFR-08-02 · M（**性能测量在 Windows 参考机**） |
| TST-01 | 覆盖率框架：范围 domain/** + app/**；排除清单；行 100% / 分支 90%/85%；一键报告 | `scripts/coverage.sh`（Linux，已验证）、`scripts/coverage.ps1`（Windows，未验证）、`coverage-exclusions.txt`、预设 `linux-clang-coverage` / `windows-clangcl-coverage`；RT-17 结论见 §6 | T-TST-01 · I |
| TST-02 | 测试分层、每层一条命令、禁止网络 / 真实时钟 / 外部文件、不稳定测试即缺陷 | `tests/CMakeLists.txt`（CTest 标签 unit/int/stress/fault/sys、单元 120 秒 / 集成 600 秒超时）、`tests/support/TestData.h`（文件沙箱）、`static_checks.py no-sleep` | `tests/unit/TST_02_SmokeTest.cpp`（已有 2 个，PASS） · T-TST-02 · I |
| TST-05 | 缺陷修复附复现测试 | 流程（代码评审）；复现测试命名建议 `TEST(Unit_<REQ>, Tnn_Bug<编号>_<描述>)` | T-TST-05 · I（评审检查） |
| TST-07 | 数据集编号 / 版本 / SHA-256 / 来源；启动时校验 | `testdata/*/README.md`、`scripts/make_manifest.py`、`tests/support/TestMain.cpp`（`VerifyTestDataManifest`）、`static_checks.py accounts` | `tests/unit/TST_07_TestDataManifestTest.cpp`（建议：篡改一个副本后校验失败——注意只能在 testdata 内操作，可用内存数据调用内部函数，需要时 Agent3 拆出纯函数） · T-TST-07 · I |
| TST-08 | Fake 券商可按脚本回放，任意两条回调间插入延迟 / 断线 / 错误码 / 重复 / 乱序；JSONL；附来源与期望最终状态 | `tests/fakes/FakeBroker.h`、`TdIbScript.h`、`FaultRegistry.h`；`testdata/TD-IB/` | `tests/unit/TST_08_FakeBrokerScriptTest.cpp` · T-TST-08 · I · TD-IB-01、TD-IB-27 |
| TST-09 | 故障注入点统一注册、名称开关；系统测试报告格式 | `tests/fakes/FaultRegistry.h`（`fault::k*` 名称表）；报告格式见 §7 | `tests/unit/TST_09_FaultRegistryTest.cpp` · T-TST-09 · I |

---

## 3. 接口与 Fake 对照（ARC-02.AC1）

| 接口（`src/core/domain/ports/`） | 真实实现（TradingInfra，P1a 起） | Fake（`tests/fakes/`） | P0 中谁用它 |
|---|---|---|---|
| `IBroker.h`（含 `IBrokerListener`） | TWS 适配 | `FakeBroker.h`（脚本回放 + 注入 + 请求记录） | CON-04②、CON-08、ARC-08、TST-08 |
| `IMarketDataFeed.h` | TWS reqMktData / reqRealTimeBars | `FakeMarketData.h` | （P1a 起） |
| `IHistoricalData.h` | TWS reqHistoricalData | `FakeMiscPorts.h::FakeHistoricalData` | （P1b 起） |
| `IClock.h`（`IClock` + `ISettableClock`） | 系统时钟 + 业务队列定时器 | `FakeClock.h` | ARC-03.AC2、PF-06.AC5、PF-20、回放 |
| `IStorage.h` | SQLite | `FakeStorage.h`（故障注入） | ARC-08.AC3、PF-03 持久化 |
| `INotifier.h` | Windows 通知 | `FakeNotifier.h` | ARC-03.AC3、ARC-05.AC2、ARC-08.AC1、CON-04 |
| `IInstrumentRepository.h` | SQLite + `InstrumentCatalog` | `FakeInstrumentRepository` | ARC-07.AC2 |
| `ITradingCalendar.h` | 读文件 + `DataTradingCalendar`（核心逻辑在 TradingCore） | `FakeTradingCalendar` | 全部时间相关 |
| `IConfigStore.h` | 文件 + DPAPI 签名 | `FakeConfigStore` | （ACC-08，P1a） |
| `IAccountData.h` | reqAccountSummary | `FakeAccountData` | PF-08⑤（券商净值） |
| `ISecretStore.h` | DPAPI | `FakeSecretStore` | （ACC-04，P1a） |
| `IJournal.h` | 日志文件 + CRC32 | `FakeJournal` | （LOG-03，P3a） |
| `IFlexReport.h` | Flex Web Service | `FakeFlexReport` | （DAT-14，P1a） |
| `ISingleInstanceLock.h`（ARC-02 列表外新增） | 命名互斥锁 | `FakeSingleInstanceLock` | ARC-08.AC1 |
| （应用层）`app/AppEvents.h::IAppEventSink` | 事件存储（P3b） | `FakeAppEventSink` | P0 所有"产生事件"验收点 |
| （领域）`rebalance/RebalancePlanner.h::IFeeEstimator` | 费率模型（Q-18） | `FakeFeeEstimator` | PF-10⑥ |

---

## 4. §4 跨模块规则在 P0 中的落点

| 规则 | P0 落点 | 测试 |
|---|---|---|
| §4.1 市值口径、层现金、自由现金 | `Valuation.h::ValuePortfolio`；`Position.h::ApplySellFill/ApplyBuyFill` | PF_07、PF_10 |
| §4.1 小数股（EX-PF-15） | `FixedPoint.h::WholeShares/FractionalShares`；`Position.h::WholeSharesInLayer/SellableShares`；PF-10④"不超过 Core 当前整数股数" | PF_10（TD-PF-10）、PF_08 补充 |
| §4.1 可卖股数 / 两步法 | `SellableShares`（两步法本身 P3a） | P3a |
| §4.1 公司行动调整表 | 未纳入（PF-13 在 P1b/P3a） | — |
| §4.2 第 2、4 行（锚点、止损价） | `ApplyBuyFill`、`StopPriceFromAnchor` | PF_08（EX-PF-08） |
| §4.2 第 13 行（冻结标的不出现在买入计划） | `ComputeEffectiveTarget` + `RebalancePlanner`（`PlanReason::FROZEN_SYMBOL`） | PF_10（TD-PF-11） |
| §4.3 第 1–8 条 | `TriggerSuppressor`、`StrategyBarDeduper`、`RebalanceMonitor` | PF_20（T-PF-20-01..08） |
| §4.4 第 1–29 行 | `OrderStateMachine::Apply`（返回 `TransitionResult::tableRow`，可直接断言命中行号）、`CheckNewAutoOrderAllowed`（第 29 行） | `tests/unit/OMS_02_OrderStateMachineTest.cpp` · T-OMS-02-01..32（验收 P3a；**建议 P0 就写**，每行至少 1 个，含非法转换；套件 `Unit_OMS_02`） |
| §4.5 h（04:00 交易日边界） | `eastern::TradingDayKeyOf`、`kTradingDayBoundary` | ARC_03_EasternTime |
| §4.5 i（定期触发顺延） | `PeriodicTrigger` | PF_06（T-PF-06-08） |
| §4.5 j（跨夏令时定时器） | `NextEtOccurrence`、`EtDailyTimer` | ARC_03_EtSchedule |
| §4.6 参数默认值 | `TradingConfig.h`（全部字段注释写明 §4.6 出处）、`ConfigFields()` 默认值文本与"运行中可改" | ARC_07_ConfigDefaults |

---

## 5. EX 场景（阶段 = P0）→ 测试

| EX | 场景 | 被测 | 测试文件 |
|---|---|---|---|
| EX-TM-01 | 夏令时切换日（2026-03-08、2026-11-01）开收盘 UTC 正确；定时器不丢不重 | `DataTradingCalendar`、`eastern::*`、`EtDailyTimer` | ARC_03_TradingCalendarTest、ARC_03_EtScheduleTest |
| EX-TM-03 | 节假日 / 临时休市（2025-01-09）：不评估触发、不发单；定期触发顺延 | `IsWithinRth`、`RebalanceMonitor::OnMinuteBarClose`、`PeriodicTrigger` | ARC_03_TradingCalendarTest、PF_06_RebalanceMonitorTest、PF_06_TriggersTest |
| EX-PF-01 | 波段卖出 Swing 60 股 = 18,000，B 类比例不变 | `ApplySellFill(Swing)`、`ValuePortfolio` | PF_07_ValuationTest |
| EX-PF-02 | 日内额度 50 股盘中卖出，仍按 50 × 当前价计入 | `ValuePortfolio`（`intradayQuotaValue`） | PF_07_ValuationTest |
| EX-PF-03 | 手动买 NVDA 10,000：盈亏 = 0，不触发 | `ClassFlowAccumulator::RecordTrade`、`ComputeClassPnL`、`ClassPnLTrigger` | PF_06_TriggersTest |
| EX-PF-04 | 成本价起点反例：再平衡后盈亏归零不再触发 | `MakeBaselineAtCompletion`、`ComputeClassPnL` | PF_06_TriggersTest |
| EX-PF-05 | 偏离 5.2 一整天只 1 个事件；否决后扩大到 7.3 再 1 个 | `TriggerSuppressor` | PF_20_TriggerSuppressorTest |
| EX-PF-06 | Core 目标为负：不下 TSLA 单，NVDA 目标 15,000 | `RebalancePlanner::Compute` | PF_10_RebalancePlannerTest（TD-PF-07） |
| EX-PF-07 | 三类同涨 10%：触发、计划为空、事件 0、基准重置 | `RebalanceMonitor`、`RebalancePlanner` | PF_20_RebalanceMonitorTest |
| EX-PF-08 | 锚点 233.33，止损价 221.67；卖出后锚点不变 | `ApplyBuyFill`、`ApplySellFill`、`StopPriceFromAnchor` | PF_08_PositionAndPriceTest |
| EX-PF-13 | 1 股、BRK.A、现金 0、某类为空、Target 0/0/100 | `RebalancePlanner::Compute` | PF_10_RebalancePlannerTest（TD-PF-02..05、09） |
| EX-PF-15 | 10.5432 股：小数在 Core，不参与卖出；保护单取 10 | `WholeShares`、`SellableShares`、`RebalancePlanner`（卖出上限） | PF_10（TD-PF-10）、PF_08 |
| EX-AD-01 | 同时启动两个实例：第二个提示后退出，不连接券商 | `StartupSequence::Run` | int/ARC_08_StartupSequenceTest |
| EX-AD-03 | 重启后订单编号续号 max(nextValidId, 本地最大 + 1) | `OrderIdAllocator` | ARC_08_OrderIdAllocatorTest |
| EX-AD-12 | 同一时间戳的 5 类事件处理顺序固定、账本一致 | `EventOrderLess`、`BusinessEventQueue`、`ReplayEngine` | ARC_04_EventOrderingTest |
| EX-NM-01 | 金额乘积接近 int64 上限：抛异常、计算作废、自动交易暂停 | `MulPriceQty` 等、`CalculationGuard` | ARC_05_FixedPointTest、ARC_05_CalculationGuardTest |
| EX-NM-02 | 舍入边界 0.00005、−0.00005 | `Fixed::Parse`、`MulDiv` | ARC_05_FixedPointTest |
| EX-NM-03 | Target 和为 99 或 101：拒绝保存 | `ValidateTargetPercent`、`TargetHistory::AddVersion` | PF_03_TargetTest |
| EX-NM-04 | 某类为 0 或 100：接受；为 0 的类全部列卖出 | `ValidateTargetPercent`、`RebalancePlanner`（Q-03） | PF_03_TargetTest、PF_10（TD-PF-09） |

---

## 6. 本环境的验证结果与 RT-17 初步结论

| 项 | 结果 |
|---|---|
| 干净构建 `cmake --preset linux-gcc-debug && cmake --build --preset linux-gcc-debug` | 通过（g++ 13.3，`-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow -Werror`） |
| clang 18 构建（ARC-02.AC2 / RT-17 前半） | 通过（预设 `linux-clang-coverage`） |
| 每个公共头文件单独编译（自包含性） | g++ 与 clang++ 均通过 |
| llvm-cov 源码级分支覆盖（RT-17 后半，Linux） | `scripts/coverage.sh` 可生成行 / 分支 / 函数汇总与 HTML（骨架阶段数值无意义：68 个文件、行 2.89%、分支 17.42%）。**环境注意**：本容器原先缺 clang 覆盖率运行时 `libclang_rt.profile`，已安装 `libclang-rt-18-dev` 后通过 |
| 覆盖率漏统计风险（RT-17 中发现） | 静态库中没被任何测试引用的 `.cpp` 不会链接进 TradingTests，llvm-cov 看不到它，"行覆盖 100%"会虚高。已在 `tests/CMakeLists.txt` 用 `$<LINK_LIBRARY:WHOLE_ARCHIVE,TradingCore>` 解决（修正前只统计到约 20 个文件，修正后 68 个）。Windows 上（MSVC `/WHOLEARCHIVE`）需一并验证 |
| 冒烟测试 | `Unit_TST_02.T01/T02` 通过 |
| 静态检查 `static_checks.py all` | includes / keywords / no-sleep / forbidden-calls / licenses / accounts / stubs / calendar-copy 全部 PASS（calendar-copy：内置日历未交付、跳过） |
| 覆盖率门槛（P0 实现阶段，2026-11-29） | domain / app 行 100%，分支 91.63% / 87.00%，TS_COV_EXCL 0 处（详见 p0-implementation-notes §6） |

RT-17 尚未结论的部分（须在 Windows 上补）：VS 2026 + clang-cl + llvm-cov 与 GoogleTest 一起出分支覆盖；VS 自带行覆盖工具名称与可用版本。
**已发现的工具限制**：llvm-cov 没有源码内排除标记（gcovr 的 `LCOV_EXCL_*` 对 llvm-cov 无效）。拟定做法：源码中用 `// TS_COV_EXCL(<理由>)`，
由 `scripts/coverage_gate.py` 从 `llvm-cov export` 的未覆盖行中扣除并统计总数（≤ 30，TST-01②）。Agent1 已认可（06 Q-30），脚本已实现并接入 coverage.sh。

---

## 7. TST-09② 系统测试报告格式（Agent5 使用）

```
# 系统测试报告：<阶段> / 构建号 <git 短哈希或日期> / <日期>
环境：<Windows 版本、参考机、TWS/Gateway 版本、Paper 账户（后 4 位）> | 或 "云端 Linux（仅 TradingCore）"
| EX 编号 | 层级 | 结果（通过/失败/未执行） | 缺陷编号 | 证据（日志 / 测试名） |
对账结果：<每日差异数，可解释 / 不可解释>
脚本类验收：ARC-01.AC1/2/3、ACC-03.AC2、NFR-07、NFR-08.AC1 的命令与退出码
未覆盖项及原因：<列表>
```

---

## 8. 本环境无法完成的 P0 项（列入验收报告"待 Windows 环境完成"）

| 项 | 对应 | 说明 / 准备情况 |
|---|---|---|
| VS 2026（MSVC v145）构建 | ARC-01.AC1（msbuild .sln）、NFR-01 | 预设 `windows-msvc` 与 `scripts/build.ps1` 已写好，**未验证**；需要支持 "Visual Studio 18 2026" 生成器的 CMake。代码已避免 GCC 扩展；`__int128` 只出现在 `Int128.cpp` 的 `#if` 分支中，MSVC 用 `Int128Portable.h`（纯 C++，已在 Linux 用 `-DTS_INT128_FORCE_PORTABLE` 跑全部测试验证） |
| Windows clang-cl 分支覆盖 + VS 行覆盖 | TST-01④、RT-17 | `scripts/coverage.ps1`、预设 `windows-clangcl-coverage`，未验证 |
| Qt 界面壳 | ARC-01③、NFR-01、RT-18 | `src/app/README.md` 占位，`TS_BUILD_APP=OFF` |
| TradingInfra 真实实现（TWS / SQLite / DPAPI / 日志 / 通知 / 互斥锁） | ARC-02（真实实现 P1a）、CON-08.AC2 真实券商部分 | `src/infra/README.md` 占位，`TS_BUILD_INFRA=OFF` |
| TWS API 最小连接程序 + 真实 IB Gateway（Paper）验证："连接 → managedAccounts 与 nextValidId → 读账户摘要 → 断开"，无错误码（2104/2106/2158 除外） | P0 退出标准③、§8 第 4 项、E-37 | 需 TWS API ≥ 10.35.01 + Protobuf 匹配 + 孟军的 Paper 账户 |
| ARC-03.AC4（电脑 / TWS 时区为美东与美中各跑一次） | ARC-03 | 规格书已标 P1a |
| 参考机信息与性能测量 | NFR-08.AC2 | `docs/test-env.md` 模板 |
| Win10 22H2 / Win11 冒烟 | NFR-01.AC1 | 每阶段末 |
| vcpkg 清单（vcpkg.json + baseline） | NFR-01② | 本环境用 FetchContent；`cmake/Dependencies.cmake` 已留 `TS_USE_VCPKG_DEPS` 开关 |

---

## 9. 待 Agent2 / Agent1 澄清（§9 第 6 条：不自行决定业务规则）

每项写明"接口上暂时怎么留口"。**标 ★ 的会直接影响 Agent4 的预期值**，建议优先回答。

| # | 问题 | 涉及 | 暂时的接口处理 |
|---|---|---|---|
| Q-01 ★ | §9 第 2 条说"套件名 = 需求编号"，又说"层级用名称前缀区分（Unit_、Int_）"。两者如何组合？ | §9-2、TST-02 | 暂定套件名 `Unit_PF_10`（层级前缀 + 需求编号），`trace.py` 按此解析；冒烟测试已按此命名 |
| Q-02 | 规格书未规定配置文件格式；§4.6 未列：端口默认值、日内层锁定开关、TWS 每日重启容差、启动后自动交易开关；P0 阶段账户号放在配置里（ACC-04 要求 P1a 起用 DPAPI） | ARC-07②、ACC-04 | 选用 `key = value` 文本格式（`ConfigCodec.h`）；端口默认 7497、`risk.intraday_layer_locked = true`、`reconnect.daily_restart_tolerance_min = 10`（取自 CON-02 表）；账户号暂存 `connection.account_id`，P1a 移入 ISecretStore |
| Q-03 ★ | PF-03"某类为 0 → 该类现有持仓**全部**列入卖出计划"，但 PF-10 只对 Core 层下单。该类的 Swing / Intraday 持股是否也卖？谁来卖？ | PF-03、PF-10、STR-08 | Planner 只规划 Core；Swing/Intraday 剩余部分在 `ClassPlanSummary` 中以 `LAYER_OVERWEIGHT` 说明，不下单 |
| Q-04 ★ | PF-05.AC3"CASH 目标低于缓冲时提升到缓冲值"——多出来的金额从哪里扣（同类其他成员按权重扣？还是允许 C 类超目标？） | PF-05、PF-10② | `AllocateClassTarget` 返回 `raisedToCashBuffer` 与说明；扣减规则未实现前不做 |
| Q-05 ★ | 类目标 × 类内权重四舍五入后，成员目标之和可能与类目标差几个 10⁻⁴ 美元：残差是否需要分配？分给谁？ | PF-10②、PF-05 | 暂不分配残差（各自四舍五入远离零） |
| Q-06 | 首次运行（PF-04）时 A/B 类的类内权重建议值用"等权"（PF-05 默认）还是"按当前市值"？C 类 CASH 用"自由现金占 C 类比例"，其他 C 成员呢？ | PF-04、PF-05 | 两个函数都提供：`EqualWeightPercents`、`SuggestWeightsFromValues` |
| Q-07 ★ | PF-10④ d = Core 目标市值 / 当前价 − Core 股数：先把除法结果舍入到 10⁻⁴ 股再 floor/ceil，还是按精确有理数 floor/ceil？（两者在边界上结果不同） | PF-10④、ARC-05 | 头文件注释暂按"精确有理数"（不做中间舍入）；`MemberPlanDetail::realDelta` 仅供显示 |
| Q-08 ★ | 止损锚点：① 哪些买入更新锚点（PF-08② 写"买入时"，§1 与 §4.2 写"再平衡买入时"；波段策略买 Swing、手动买入归 Core 是否也算）？② 锚点存 10⁻⁴（233.3333）还是到分？③ 止损价 221.67 是按最小价位取整的结果吗？取整方向（卖出止损向下？四舍五入？） | PF-08②、§4.2、RSK-01 | `ApplyBuyFill` 带 `BuySource` 参数以便按澄清结果区分；锚点与止损价暂按 10⁻⁴ 四舍五入远离零；按最小价位取整未实现 |
| Q-09 | PF-08③ 从 Core 划给 Swing 时，若 Swing 已有持股，入场价是与原入场价加权平均，还是整体改为划拨价？ | PF-08③、PF-14 | `TransferCoreToSwing` 接口已定，合并方式待定 |
| Q-10 | PF-08⑤"相差 > 0.5%"的分母是券商 NetLiquidation 还是本地净值？边界是严格大于？ | PF-08⑤、PF-08.AC4 | 暂按 \|本地 − 券商\| / 券商 > 0.5%（严格大于） |
| Q-11 | PF-06② 当某类当前市值 ≤ 0（如目标为 0 且已卖完）时，盈亏触发器如何判定？ | PF-06② | 暂定该类不评估（不命中） |
| Q-12 | PF-06③ 定期触发：① 是整体命中还是每类各一个？② 程序在当期评估时刻之后才启动（当天 10:00 已过 / 当期首日已过）是否补评估？ | PF-06③、PF-20 | `TriggerHit::assetClass` 为空表示整体；抑制键 = (触发器, 空)；补评估规则未实现 |
| Q-13 | "含过期行情标的的类别本次不评估"：权重偏离触发器的 Actual 比例依赖全部类别的市值，C 类某标的过期时 A、B 类还能评估吗？ | PF-06、PF-08④ | 按类给出 `classEvaluable`；是否"一类过期全部不评估"待定 |
| Q-14 ★ | PF-20 第 2 条"偏离比上次触发时再扩大 ≥ 2 个百分点"：基准是事件生成时的偏离，还是事件结束（否决）时的偏离？方向反转（+5 → −7）算不算扩大？多条规则同时适用时的判定顺序（我们定为 8→7→6→1→2→3）是否认可？ | PF-20、EX-PF-05 | 基准 = 事件生成时（`OnEventRaised` 的 magnitude），比较绝对值；顺序见 `TriggerSuppressor.h` |
| Q-16 | RSK-12 选"自动分给同类其他标的"但同类已无其他未冻结标的时怎么办？ | RSK-12、PF-10 | 暂退回现金占位 |
| Q-16b ★ | PF-20 第 4 条"计划为空 → 视为再平衡完成、重置基准"对**权重偏离**触发器也适用吗？若偏离 ≥ 5 但因 LAYER_OVERWEIGHT / 低于最小交易额导致计划为空，会每分钟重复"触发 → 空计划 → 重置"。空计划后是否也进入冷却？ | PF-20、PF-06① | 暂按规格书字面：任何触发器计划为空都重置基准、不发事件、不冷却（可能每分钟写一条日志） |
| Q-17 | PF-10 计划阶段若卖出所得 + 自由现金 − 手续费 − 缓冲 不足以覆盖全部买入：计划中是否按比例缩减买单（RSK-11 的缩减发生在执行时）？ | PF-10⑥⑦、RSK-11 | 计划不缩减，相关类别标 `CASH_INSUFFICIENT` |
| Q-18 ★ | PF-10⑥ 预估手续费的费率模型（IBKR Fixed / Tiered？每股、最低、最高比例）与默认值（§4.6 未列） | PF-10⑥ | 注入 `IFeeEstimator`；测试用 `FakeFeeEstimator(perOrder, perShare)`，TD-PF 默认 0 |
| Q-19 | §4.4 表中未列出的 (状态, 输入) 组合如何处理（如 Unknown 期间收到 execDetails；工作状态收到 Cancelled 但不是收盘 DAY 单撤销；PreCancelled 收到撤单被拒；Created 收到任何券商消息）？第 22 行"DAY 单收盘被撤"如何识别？第 8 行两次查询的时间点？ | §4.4、OMS-02 | 一律"非法转换：状态不变 + 告警"（`TransitionResult::tableRow = 0, legal = false`）；第 22 行由输入 `atSessionClose` 标志区分；第 8 行由 `queryAttempt` 表示 |
| Q-20 | ARC-07④ 规格书未列出"券商拒单""撤单被拒""警告类"错误码的具体取值；表外错误码的默认类别与动作 | ARC-07④、§4.4 第 15/18/19 行 | 表外码 = `Unknown / LogAndAlert`；162 按消息是否含 "pacing" 区分 |
| Q-21 | Replay 模式是否执行 CON-04 三道检查（不连接券商）？ | CON-04、ARC-06 | `StartupSequence` 中 Replay 的处理未定（实现前需答复） |
| Q-22 | ARC-06 Live 后 4 位输错：允许重试几次？输错是否告警 / 记日志？ | ARC-06 | 每次调用独立判定，不计次数 |
| Q-23 | RSK-06"配置中无法开启杠杆"：配置中出现 `leverage.*` 键时是**拒绝整份配置**还是**忽略该键并告警**？ | RSK-06 | 暂定拒绝（`ConfigForbiddenKey`），更安全 |
| Q-24 | 新增测试依赖 nlohmann/json 3.11.3（MIT，仅 TradingTests）按 NFR-07 需登记许可，请 Agent1 认可 | NFR-07 | 已写入 `dependencies.json`（状态"待确认"） |
| Q-25 | DAT-12 同一优先级内的分配顺序（P1b 前回答即可） | DAT-12 | 未实现 |
| Q-26 | ARC-03.AC3"产生 1 条提醒"：多天不一致时是 1 条总提醒还是每天 1 条？ | ARC-03 | 暂定一次核对 1 条（列出全部日期） |
| Q-27 ★ | PF-10.AC1"完全相等"：金额 / 股数 / 价格比较到 10⁻⁴，比例比到 10⁻⁶（而不是到分 / 0.01%）——是否认可？ | PF-10、TD-PF | TD-PF README 已按全精度比较书写 |
| Q-28 | ARC-07.AC3 需要"旧版本配置样本"，但目前只有 schema 1。是否同意定义一个合成的 schema 0（扁平键名）专门验证迁移框架？ | ARC-07③、TD-CFG-01 | 已在 `testdata/TD-CFG-01/README.md` 定义映射 |
| Q-29 | ARC-04.AC3 依赖 NFR-02（P3a）与回测（P2）；NFR-04.AC2 依赖指标（P2）。同意把这两个验收点的测试推迟到对应阶段、P0 退出时登记为"依赖后续阶段"吗？ | ARC-04、NFR-04、P0 退出标准④ | 本清单已标注推迟 |
| Q-30 | TST-01② 行级排除标记：llvm-cov 不支持源码内排除，拟用 `// TS_COV_EXCL(理由)` + 门槛脚本扣除（§6）。是否认可？ | TST-01、RT-17 | `coverage-exclusions.txt` 已说明 |
| Q-31 | ARC-07①"VIX 等指数须 secType=IND、exchange=CBOE"：exchange=CBOE 是对所有指数，还是仅 VIX 一类？（NDX 等不在 CBOE） | ARC-07①、DAT-11 | `ValidateInstrument` 暂只检查指数 secType=IND 且 exchange 非空 |

| Q-32 | ARC-05.AC2 计算溢出使自动交易暂停后，如何恢复（孟军手动解除？下一次计算成功自动解除？是否需要先确认"计算错误"事件？） | ARC-05、RSK-13⑥ | `AutoTradingController::ClearPause(CalculationError)` 由调用方触发；自动解除逻辑不做 |
| Q-33 | ARC-05"IBKR 的 double 在适配层一次性转为定点"的转换口径：Agent3 提议按 double 的最短十进制表示再四舍五入远离零（0.1 + 0.2 → 0.3000）。请确认，这决定 ARC-05.AC1 中 0.1 + 0.2 样本的预期值 | ARC-05.AC1 | `Fixed::FromDouble` 注释已写明该口径 |

（注：Q-15 已并入 Q-31，编号保留不复用。）

---

## 10. 给 Agent4 的提示

1. 全部业务函数当前返回 `NotImplemented` 或默认值；先写测试让它们"红"，Agent3 实现后变"绿"。**不要**为了让测试现在通过而放宽断言。
2. 构造期望值时尽量绕开被测函数（用 `FromRaw`、毫秒常量），否则被测函数的同一个错误会同时进入期望值与实际值。
3. 时间相关测试只用 `FakeClock` 推进；不要 `sleep`（NFR-08.AC1 的静态检查会失败）。读文件只用 `ReadTestDataFile`。
4. TD-PF 预期值请手算并第二人复核（§6.3），`reviewed_by` 为空的样本不要作为 PF-10.AC1 的通过依据。
5. 标 ★ 的待澄清问题会改变预期值；答复前可以先写测试骨架并用 `GTEST_SKIP() << "等待 Q-xx"` 标注，答复后补断言（不要猜）。
