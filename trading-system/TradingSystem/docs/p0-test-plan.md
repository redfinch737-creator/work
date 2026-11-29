# P0 测试计划与测试清单（Agent4 → Agent3）

> 日期：2026-11-29　作者：Agent4（测试工程）
> 依据：规格书 `03-requirements-spec-v1.2.md`（v1.2.2）、`06-p0-clarifications.md`（Q-01..Q-33，与头文件注释冲突时以它为准）、`05-freeze-record.md`、`docs/p0-worklist.md`
> 阶段：P0 第二步"测试先行"。头文件与 Fake 均为空实现，**绝大多数测试现在应失败（红）**；Agent3 实现后变绿。本文件只描述测试，不含业务实现。

## 0. 摘要

| 项 | 结果 |
|---|---|
| 测试总数 | **367**（Agent4 新增 365，Agent3 原有冒烟 2）：Unit 348、Int 15、Fault 4；30 个测试套件、42 个测试源文件 |
| 构建 | `cmake --preset linux-gcc-debug && cmake --build --preset linux-gcc-debug`：**通过**（g++ 13，`-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow -Werror`）；`linux-clang-coverage`（clang 18）同样**通过**，两者均列出 367 个测试 |
| 运行（去掉 MANIFEST 门禁，见 §0.1） | **通过 22、失败 340、跳过 5**；无崩溃、无 harness 错误（全部失败都来自被测函数 / Fake 的空实现） |
| 运行（实际配置：MANIFEST 存在） | 启动时 TST-07 校验失败（`Sha256Hex` 为空实现）→ GoogleTest **跳过全部 367 个测试**；`ctest -L unit/int/fault` 各 1 条，均 Failed |
| P0 EX 场景 | **19 / 19** 有测试（§2） |
| §4.4 订单状态表 | **29 / 29** 行有测试，断言 `TransitionResult::tableRow`（§3）；另有 Q-19 表外组合 7 个测试 |
| 追溯 `trace.py --phase P0` | 未标需求的测试 **0**；缺口 **11** 项，全部是脚本 / 人工 / 推迟验收点（§6）；失败 436 条（按"需求 × 测试"计数） |
| TD-PF 样本 | **16 个**（TD-PF-01..16；TD-PF-07 为 v2），全部 Agent4 手算，`reviewed_by = "Agent4"`，**待第二人复核** |
| 接口变更请求 | **IR-01..IR-07**（§4） |
| 待澄清 | **C-01..C-08**（§5） |
| SKIP | **5 个**（§7） |

### 0.1 关于 MANIFEST 与全局跳过（请 Agent3 优先处理）

`tests/support/TestMain.cpp` 在全局环境 `SetUp` 中做 TST-07 校验，失败即 `ASSERT`；GoogleTest 对全局 SetUp 的致命失败会**跳过全部测试**。
本轮已按任务生成 `testdata/MANIFEST.sha256`（53 个数据文件），而 `ts::Sha256Hex` 仍是空实现（返回空串），因此在实际配置下所有测试都显示为"跳过"。
本文件中的通过 / 失败数是把 MANIFEST 临时移走后运行得到的（运行完已放回，`make_manifest.py --check` 一致）。
**建议 Agent3 第一个实现 `Sha256` / `Sha256Hex`**（标准算法，`Unit_NFR_04.T01` 有 FIPS 180-4 向量），之后全局门禁自然恢复正常。

### 0.2 编写约定（本轮全部测试遵守）

- 命名：`TEST(<层级>_<需求编号下划线>, Tnn_<驼峰描述>)`（§9 第 2 条，Q-01）；每个测试第一行 `ts::testing::Trace({...})` 写入 req / ac / ex / dataset / rule / type。
- PF-20 的验收点编号约定：`PF-20.ACn` = §4.3 第 n 条（规格书 PF-20 行只写"见 §4.3 各条验收"，见 C-08）；OMS-02 测试的 `rule` = `§4.4#行号`。
- 预期值一律用常量构造（`FromRaw`、`Usd/Px/Shares/Pp` 等 raw 常量；时间用 `std::chrono::sys_days` 独立换算的毫秒，`tests/support/TestHelpers.h`），不调用被测函数算期望值；
  测试数据的十进制文本由测试自带的严格解析器读取（`DecimalToRaw`，不取整）。
- 失败只断言 `ErrorCode`，不断言消息文本；时间只用 `FakeClock` 推进；读文件只用 `ReadTestDataFile`；无真实睡眠（`static_checks.py no-sleep` PASS）。
- ACC-03 的关键字不出现在测试源码中（`static_checks.py keywords` 会扫描 tests/），关键字与样本键从 `TD-CFG-01/acc03-forbidden-*.v1.txt` 读取；
  相应的 TD-CFG-01 样本文件命名为 `forbidden-credential-1/2.tscfg`（README 原拟名含关键字）。
- 测试之间无共享可变状态（每个测试自建 Fake / 日历 / 状态机）。

### 0.3 新增的测试支撑代码（tests/support，非业务实现）

| 文件 | 内容 |
|---|---|
| `TestHelpers.h/.cpp` | 独立的期望值构造（UTC 毫秒、定点常量）、测试数据十进制解析、TD-CAL-01 预期表读取、用 TD-CAL-01 输入构造 `DataTradingCalendar` |
| `TdPf.h/.cpp` | TD-PF JSON → `PlannerInput`（直接构造快照、价格、有效目标，不调用被测函数）；计划 / 估值 / 有效目标的逐字段比较（Q-27 全精度） |
| `MonitorFixture.h` | `RebalanceMonitor` 装配（Fake 全家 + TD-CAL-01 日历 + 测试用 `IPortfolioStateProvider`，记录快照调用与基准重置） |

`tests/CMakeLists.txt` 无需修改（`CONFIGURE_DEPENDS` glob 已收入 unit / int / fault / support 下的新文件）。

## 1. 测试清单

### 1.1 按需求模块分布

| 套件需求 | 测试数 |
|---|---|
| ACC-03 | 4 |
| ARC-02 | 14 |
| ARC-03 | 24 |
| ARC-04 | 9 |
| ARC-05 | 24 |
| ARC-06 | 5 |
| ARC-07 | 49 |
| ARC-08 | 15 |
| CON-04 | 15 |
| CON-08 | 4 |
| NFR-04 | 6 |
| OMS-02 | 38 |
| PF-03 | 7 |
| PF-04 | 6 |
| PF-05 | 10 |
| PF-06 | 21 |
| PF-07 | 10 |
| PF-08 | 14 |
| PF-10 | 31 |
| PF-20 | 25 |
| RSK-06 | 4 |
| TST-02 | 4 |
| TST-07 | 6 |
| TST-08 | 12 |
| TST-09 | 10 |
| **合计** | **367** |

| 层级 | 测试数 |
|---|---|
| Fault | 4 |
| Int | 15 |
| Unit | 348 |

### 1.2 测试清单（按文件；"预期结果"取自测试名的描述部分，详细断言见源码）

**`tests/fault/ARC_08_StartupFaultTest.cpp`**

| 测试名 | 需求编号.验收点 | 类型 | 数据集 | 预期结果（一句话） | 本轮结果 |
|---|---|---|---|---|---|
| `Fault_ARC_08.T01_StorageWriteFailureAbortsStartupWithoutConnect` | ARC-08.AC3,TST-09.AC1 | F | — | Storage write failure aborts startup without connect | FAIL |
| `Fault_ARC_08.T02_CleanShutdownMarkerWriteFailureIsReported` | ARC-08.AC3,TST-09.AC1 | F | — | Clean shutdown marker write failure is reported | FAIL |

**`tests/fault/TST_09_BrokerFaultTest.cpp`**

| 测试名 | 需求编号.验收点 | 类型 | 数据集 | 预期结果（一句话） | 本轮结果 |
|---|---|---|---|---|---|
| `Fault_TST_09.T01_DroppedAckLeadsToUnknownAfterTenSeconds` | TST-09.AC1,TST-08.AC1 / §4.4#1,§4.4#6 | F | TD-IB-01 | Dropped ack leads to unknown after ten seconds | FAIL |
| `Fault_TST_09.T02_DroppedCancelAckLeavesPendingCancel` | TST-09.AC1 / §4.4#11,§4.4#16 | F | — | Dropped cancel ack leaves pending cancel | FAIL |

**`tests/int/ARC_04_ReplayDeterminismTest.cpp`**

| 测试名 | 需求编号.验收点 | 类型 | 数据集 | 预期结果（一句话） | 本轮结果 |
|---|---|---|---|---|---|
| `Int_ARC_04.T01_SameEventSequenceTwiceGivesSameLedgerSha256` | ARC-04.AC1,NFR-04.AC1 | I | — | Same event sequence twice gives same ledger sha256 | FAIL |
| `Int_ARC_04.T02_ShuffledSameTimestampCategoriesGiveSameSha256` | ARC-04.AC1,ARC-04.AC2 / EX-AD-12 | I | — | Shuffled same timestamp categories give same sha256 | FAIL |
| `Int_ARC_04.T03_DifferentInputGivesDifferentSha256` | ARC-04.AC1,NFR-04.AC1 | I | — | Different input gives different sha256 | FAIL |

**`tests/int/ARC_08_StartupSequenceTest.cpp`**

| 测试名 | 需求编号.验收点 | 类型 | 数据集 | 预期结果（一句话） | 本轮结果 |
|---|---|---|---|---|---|
| `Int_ARC_08.T01_SecondInstanceExitsWithoutConnecting` | ARC-08.AC1 / EX-AD-01 | I | — | Second instance exits without connecting | FAIL |
| `Int_ARC_08.T02_FirstCleanStartWritesRunningMarker` | ARC-08.AC3 | I | — | First clean start writes running marker | FAIL |
| `Int_ARC_08.T03_RestartAfterKillDetectsAbnormalExit` | ARC-08.AC3 | I | — | Restart after kill detects abnormal exit | FAIL |
| `Int_ARC_08.T04_CleanShutdownThenRestartIsNormal` | ARC-08.AC3 | I | — | Clean shutdown then restart is normal | FAIL |
| `Int_ARC_08.T05_MismatchedConfigSampleFailsBeforeAnyConnect` | CON-04.AC1 | I | TD-CFG-01 | Mismatched config sample fails before any connect | FAIL |
| `Int_ARC_08.T06_LiveStartupRequiresConfirmation` | ARC-06.AC1 | I | — | Live startup requires confirmation | FAIL |
| `Int_ARC_08.T07_ReplaySkipsCon04AndLiveConfirmation` | CON-04.AC1 | I | TD-CFG-01 | Replay skips con04 and live confirmation | FAIL |

**`tests/int/CON_04_ManagedAccountsGateTest.cpp`**

| 测试名 | 需求编号.验收点 | 类型 | 数据集 | 预期结果（一句话） | 本轮结果 |
|---|---|---|---|---|---|
| `Int_CON_04.T01_ManagedAccountsMismatchDisconnectsWithZeroRequests` | CON-04.AC2 | I | TD-IB-27,TD-CFG-01 | Managed accounts mismatch disconnects with zero requests | FAIL |
| `Int_CON_04.T02_MatchingAccountUnlocksRequests` | CON-04.AC2 | I | — | Matching account unlocks requests | FAIL |
| `Int_CON_04.T03_NoRequestsReachBrokerBeforeManagedAccounts` | CON-04.AC2 | I | — | No requests reach broker before managed accounts | FAIL |
| `Int_CON_04.T04_CallbacksAfterMismatchAreNotForwarded` | CON-04.AC2 | I | — | Callbacks after mismatch are not forwarded | FAIL |
| `Int_CON_04.T05_ReconnectResetsVerification` | CON-04.AC2 | I | — | Reconnect resets verification | FAIL |

**`tests/unit/ACC_03_NoPasswordInConfigTest.cpp`**

| 测试名 | 需求编号.验收点 | 类型 | 数据集 | 预期结果（一句话） | 本轮结果 |
|---|---|---|---|---|---|
| `Unit_ACC_03.T01_ConfigSchemaHasNoCredentialFields` | ACC-03.AC1 | U | TD-CFG-01 | Config schema has no credential fields | PASS |
| `Unit_ACC_03.T02_IsForbiddenSecretKeyMatchesSampleList` | ACC-03.AC1 | U | TD-CFG-01 | Is forbidden secret key matches sample list | FAIL |
| `Unit_ACC_03.T03_ParseConfigRejectsCredentialKeys` | ACC-03.AC1 | U | TD-CFG-01 | Parse config rejects credential keys | FAIL |
| `Unit_ACC_03.T04_SerializedDefaultConfigContainsNoCredentialWords` | ACC-03.AC1 | U | TD-CFG-01 | Serialized default config contains no credential words | FAIL |

**`tests/unit/ARC_02_FakesTest.cpp`**

| 测试名 | 需求编号.验收点 | 类型 | 数据集 | 预期结果（一句话） | 本轮结果 |
|---|---|---|---|---|---|
| `Unit_ARC_02.T01_FakeClockFiresTimersInDueOrderWithoutRealWaiting` | ARC-02.AC1 | U | — | Fake clock fires timers in due order without real waiting | FAIL |
| `Unit_ARC_02.T02_FakeClockPastDueTimerFiresOnAdvanceByZero` | ARC-02.AC1 | U | — | Fake clock past due timer fires on advance by zero | FAIL |
| `Unit_ARC_02.T03_FakeStorageMetaTargetsAndLedger` | ARC-02.AC1 | U | — | Fake storage meta targets and ledger | FAIL |
| `Unit_ARC_02.T04_FakeNotifierRecordsByKind` | ARC-02.AC1 | U | — | Fake notifier records by kind | FAIL |
| `Unit_ARC_02.T05_FakeSingleInstanceLock` | ARC-02.AC1 | U | — | Fake single instance lock | FAIL |
| `Unit_ARC_02.T06_FakeAccountData` | ARC-02.AC1 | U | — | Fake account data | FAIL |
| `Unit_ARC_02.T07_FakeSecretStore` | ARC-02.AC1 | U | — | Fake secret store | FAIL |
| `Unit_ARC_02.T08_FakeJournal` | ARC-02.AC1 | U | — | Fake journal | FAIL |
| `Unit_ARC_02.T09_FakeFlexReportAndConfigStore` | ARC-02.AC1 | U | — | Fake flex report and config store | FAIL |
| `Unit_ARC_02.T10_FakeTradingCalendarReturnsSetSessionsOnly` | ARC-02.AC1 | U | — | Fake trading calendar returns set sessions only | FAIL |
| `Unit_ARC_02.T11_FakeHistoricalDataReturnsSeededBars` | ARC-02.AC1 | U | — | Fake historical data returns seeded bars | FAIL |
| `Unit_ARC_02.T12_FakeMarketDataSubscriptionsAndInjection` | ARC-02.AC1 | U | — | Fake market data subscriptions and injection | FAIL |
| `Unit_ARC_02.T13_FakeBrokerDefaultHandshake` | ARC-02.AC1 | U | — | Fake broker default handshake | FAIL |
| `Unit_ARC_02.T14_FakeAppEventSinkAndFakeFeeEstimator` | ARC-02.AC1 | U | — | Fake app event sink and fake fee estimator | FAIL |

**`tests/unit/ARC_03_CalendarCrossCheckTest.cpp`**

| 测试名 | 需求编号.验收点 | 类型 | 数据集 | 预期结果（一句话） | 本轮结果 |
|---|---|---|---|---|---|
| `Unit_ARC_03.T21_CompareWithContractHoursFindsEachMismatchedDay` | ARC-03.AC3 | U | TD-CAL-01 | Compare with contract hours finds each mismatched day | FAIL |
| `Unit_ARC_03.T22_CrossCheckWithTwoMismatchedDaysSendsExactlyOneReminder` | ARC-03.AC3 | U | TD-CAL-01 | Cross check with two mismatched days sends exactly one reminder | FAIL |
| `Unit_ARC_03.T23_CrossCheckAllConsistentSendsNothing` | ARC-03.AC3 | U | TD-CAL-01 | Cross check all consistent sends nothing | FAIL |
| `Unit_ARC_03.T24_EachStartupCheckSendsItsOwnSingleReminder` | ARC-03.AC3 | U | TD-CAL-01 | Each startup check sends its own single reminder | FAIL |

**`tests/unit/ARC_03_EasternTimeTest.cpp`**

| 测试名 | 需求编号.验收点 | 类型 | 数据集 | 预期结果（一句话） | 本轮结果 |
|---|---|---|---|---|---|
| `Unit_ARC_03.T01_DaylightTimeSwitchesAtTwoAmLocal` | ARC-03.AC1 / EX-TM-01 | U | — | Daylight time switches at two am local | FAIL |
| `Unit_ARC_03.T02_FromUtcGivesEasternWallClock` | ARC-03.AC1 / EX-TM-01 | U | — | From utc gives eastern wall clock | FAIL |
| `Unit_ARC_03.T03_ToUtcHandlesNonexistentAndAmbiguousLocalTimes` | ARC-03.AC1 / EX-TM-01 / §4.5 j | U | — | To utc handles nonexistent and ambiguous local times | FAIL |
| `Unit_ARC_03.T04_TradingDayBoundaryIsFourAmEastern` | ARC-03.AC1 / §4.5 h | U | — | Trading day boundary is four am eastern | FAIL |
| `Unit_ARC_03.T05_MakeUtcAndIso8601RoundTrip` | ARC-03.AC1,NFR-04.AC1 | U | — | Make utc and iso8601 round trip | FAIL |

**`tests/unit/ARC_03_EtScheduleTest.cpp`**

| 测试名 | 需求编号.验收点 | 类型 | 数据集 | 预期结果（一句话） | 本轮结果 |
|---|---|---|---|---|---|
| `Unit_ARC_03.T14_NextEtOccurrenceAcrossSpringForward` | ARC-03.AC2 / EX-TM-01 / §4.5 j | U | — | Next et occurrence across spring forward | FAIL |
| `Unit_ARC_03.T15_NextEtOccurrenceTradingDaysOnlyAndFallBack` | ARC-03.AC2 / EX-TM-01 | U | TD-CAL-01 | Next et occurrence trading days only and fall back | FAIL |
| `Unit_ARC_03.T16_NextEtOccurrenceErrors` | ARC-03.AC2 / EX-TM-01 | U | — | Next et occurrence errors | FAIL |
| `Unit_ARC_03.T17_DailyTimerAcrossSpringForwardNoLossNoDuplicate` | ARC-03.AC2 / EX-TM-01 / §4.5 j | U | — | Daily timer across spring forward no loss no duplicate | FAIL |
| `Unit_ARC_03.T18_DailyTimerAcrossFallBackNoLossNoDuplicate` | ARC-03.AC2 / EX-TM-01 / §4.5 j | U | — | Daily timer across fall back no loss no duplicate | FAIL |
| `Unit_ARC_03.T19_TradingDayTimerAt0400BoundaryAcrossDstSkipsWeekend` | ARC-03.AC2 / EX-TM-01 / §4.5 h,§4.5 j | U | TD-CAL-01 | Trading day timer at0400 boundary across dst skips weekend | FAIL |
| `Unit_ARC_03.T20_DailyTimerStopCancelsPendingFire` | ARC-03.AC2 | U | — | Daily timer stop cancels pending fire | FAIL |

**`tests/unit/ARC_03_TradingCalendarTest.cpp`**

| 测试名 | 需求编号.验收点 | 类型 | 数据集 | 预期结果（一句话） | 本轮结果 |
|---|---|---|---|---|---|
| `Unit_ARC_03.T06_SevenAcceptanceDatesMatchTdCal01` | ARC-03.AC1 / EX-TM-01,EX-TM-03 | U | TD-CAL-01 | Seven acceptance dates match td cal01 | FAIL |
| `Unit_ARC_03.T07_EveryDay2020To2027MatchesTdCal01` | ARC-03.AC1 / EX-TM-01,EX-TM-03 | U | TD-CAL-01 | Every day2020 to2027 matches td cal01 | FAIL |
| `Unit_ARC_03.T08_IsWithinRthUsesHalfOpenInterval` | ARC-03.AC1 / EX-TM-03 | U | TD-CAL-01 | Is within rth uses half open interval | FAIL |
| `Unit_ARC_03.T09_NextAndPreviousTradingSessionSkipClosures` | ARC-03.AC1 / EX-TM-03 / §4.5 i | U | TD-CAL-01 | Next and previous trading session skip closures | FAIL |
| `Unit_ARC_03.T10_NextOpenAfterIsStrictlyLater` | ARC-03.AC1 | U | TD-CAL-01 | Next open after is strictly later | FAIL |
| `Unit_ARC_03.T11_SessionContainingUsesEasternCalendarDate` | ARC-03.AC1 / EX-TM-01 | U | TD-CAL-01 | Session containing uses eastern calendar date | FAIL |
| `Unit_ARC_03.T12_QueriesOutsideCoverageReturnCalendarOutOfRange` | ARC-03.AC1 | U | TD-CAL-01 | Queries outside coverage return calendar out of range | FAIL |
| `Unit_ARC_03.T13_ParseCalendarCsvValidatesContent` | ARC-03.AC1 | U | — | Parse calendar csv validates content | FAIL |

**`tests/unit/ARC_04_EventOrderingTest.cpp`**

| 测试名 | 需求编号.验收点 | 类型 | 数据集 | 预期结果（一句话） | 本轮结果 |
|---|---|---|---|---|---|
| `Unit_ARC_04.T01_EventOrderLessIsTimeThenCategoryThenSequence` | ARC-04.AC2 / EX-AD-12 | U | — | Event order less is time then category then sequence | FAIL |
| `Unit_ARC_04.T02_QueueAssignsSequenceAndPopsInOrder` | ARC-04.AC2 | U | — | Queue assigns sequence and pops in order | FAIL |
| `Unit_ARC_04.T03_FiveCategoriesShuffledTenTimesProcessedIdentically` | ARC-04.AC2 / EX-AD-12 | U | — | Five categories shuffled ten times processed identically | FAIL |
| `Unit_ARC_04.T04_SameTimeSameCategoryKeepsScriptOrder` | ARC-04.AC2 / EX-AD-12 | U | — | Same time same category keeps script order | FAIL |
| `Unit_ARC_04.T05_ClockAdvancedToEventTimeAndTimersFireInBetween` | ARC-04.AC2 | U | — | Clock advanced to event time and timers fire in between | FAIL |
| `Unit_ARC_04.T06_ReplayRejectsPastEventsAndPropagatesHandlerError` | ARC-04.AC2 | U | — | Replay rejects past events and propagates handler error | FAIL |

**`tests/unit/ARC_05_CalculationGuardTest.cpp`**

| 测试名 | 需求编号.验收点 | 类型 | 数据集 | 预期结果（一句话） | 本轮结果 |
|---|---|---|---|---|---|
| `Unit_ARC_05.T16_OverflowAbortsCalculationPublishesEventAndPauses` | ARC-05.AC2 / EX-NM-01 | U | — | Overflow aborts calculation publishes event and pauses | FAIL |
| `Unit_ARC_05.T17_DivisionByZeroAlsoAbortsCalculation` | ARC-05.AC2 | U | — | Division by zero also aborts calculation | FAIL |
| `Unit_ARC_05.T18_NonThrowingComputationResultPassesThroughUnchanged` | ARC-05.AC2 | U | — | Non throwing computation result passes through unchanged | FAIL |
| `Unit_ARC_05.T19_OtherExceptionsAreNotSwallowed` | ARC-05.AC2 | U | — | Other exceptions are not swallowed | FAIL |
| `Unit_ARC_05.T20_CalculationErrorPauseOnlyClearedManually` | ARC-05.AC2 / EX-NM-01 | U | — | Calculation error pause only cleared manually | FAIL |
| `Unit_ARC_05.T21_AutoTradingActiveRequiresSwitchOnAndNoReasons` | ARC-05.AC2 | U | — | Auto trading active requires switch on and no reasons | FAIL |

**`tests/unit/ARC_05_FixedPointTest.cpp`**

| 测试名 | 需求编号.验收点 | 类型 | 数据集 | 预期结果（一句话） | 本轮结果 |
|---|---|---|---|---|---|
| `Unit_ARC_05.T01_ParseRoundsHalfAwayFromZeroAtBoundary` | ARC-05.AC1 / EX-NM-02 | U | — | Parse rounds half away from zero at boundary | FAIL |
| `Unit_ARC_05.T02_ParseHonoursExplicitRoundingModes` | ARC-05.AC1 / EX-NM-02 | U | — | Parse honours explicit rounding modes | FAIL |
| `Unit_ARC_05.T03_PointOnePlusPointTwoIsExactlyPointThree` | ARC-05.AC1 | U | — | Point one plus point two is exactly point three | FAIL |
| `Unit_ARC_05.T04_FromDoubleUsesShortestDecimalThenHalfAway` | ARC-05.AC1 / EX-NM-02 | U | — | From double uses shortest decimal then half away | FAIL |
| `Unit_ARC_05.T05_FromDoubleRejectsNanInfinityAndOverflow` | ARC-05.AC1 | U | — | From double rejects nan infinity and overflow | FAIL |
| `Unit_ARC_05.T06_ParseRejectsMalformedAndOverflow` | ARC-05.AC1 | U | — | Parse rejects malformed and overflow | FAIL |
| `Unit_ARC_05.T07_ToStringIsCanonicalFixedDecimal` | ARC-05.AC1,NFR-04.AC1 | U | — | To string is canonical fixed decimal | FAIL |
| `Unit_ARC_05.T08_MulDivRoundsOnceWith128BitIntermediate` | ARC-05.AC1 / EX-NM-02 | U | — | Mul div rounds once with128 bit intermediate | FAIL |
| `Unit_ARC_05.T09_DivRoundModesAndErrors` | ARC-05.AC1,ARC-05.AC2 | U | — | Div round modes and errors | FAIL |
| `Unit_ARC_05.T10_CrossTypeOperationsRoundOnce` | ARC-05.AC1 | U | — | Cross type operations round once | FAIL |
| `Unit_ARC_05.T11_DivisionsReturnDivisionByZeroAsResult` | ARC-05.AC1 | U | — | Divisions return division by zero as result | FAIL |
| `Unit_ARC_05.T12_WholeAndFractionalShares` | ARC-05.AC1 / EX-PF-15 / §4.1 小数股 | U | — | Whole and fractional shares | FAIL |
| `Unit_ARC_05.T13_PriceTimesSharesNearInt64LimitThrows` | ARC-05.AC2 / EX-NM-01 | U | — | Price times shares near int64 limit throws | FAIL |
| `Unit_ARC_05.T14_AdditionNegationAbsAndMulIntOverflowThrow` | ARC-05.AC2 / EX-NM-01 | U | — | Addition negation abs and mul int overflow throw | FAIL |
| `Unit_ARC_05.T15_CheckedIntegerOpsThrowOnOverflow` | ARC-05.AC2 / EX-NM-01 | U | — | Checked integer ops throw on overflow | FAIL |

**`tests/unit/ARC_05_LedgerSchemaTest.cpp`**

| 测试名 | 需求编号.验收点 | 类型 | 数据集 | 预期结果（一句话） | 本轮结果 |
|---|---|---|---|---|---|
| `Unit_ARC_05.T22_LedgerColumnsContainNoDouble` | ARC-05.AC3 | U | — | Ledger columns contain no double | PASS |
| `Unit_ARC_05.T23_LedgerColumnsMatchCanonicalExportDefinition` | ARC-05.AC3,NFR-04.AC1 | U | — | Ledger columns match canonical export definition | PASS |
| `Unit_ARC_05.T24_LedgerMonetaryColumnsUseFixedPointTypes` | ARC-05.AC3 | U | — | Ledger monetary columns use fixed point types | PASS |

**`tests/unit/ARC_06_LiveConfirmationTest.cpp`**

| 测试名 | 需求编号.验收点 | 类型 | 数据集 | 预期结果（一句话） | 本轮结果 |
|---|---|---|---|---|---|
| `Unit_ARC_06.T01_LiveNeedsCorrectLastFourDigits` | ARC-06.AC1 | U | — | Live needs correct last four digits | FAIL |
| `Unit_ARC_06.T02_RetriesAreNotLimited` | ARC-06.AC1 | U | — | Retries are not limited | FAIL |
| `Unit_ARC_06.T03_NonLiveModesNeedNoConfirmation` | ARC-06.AC1 | U | — | Non live modes need no confirmation | FAIL |
| `Unit_ARC_06.T04_DefaultModeIsPaper` | ARC-06.AC1 | U | — | Default mode is paper | PASS |
| `Unit_ARC_06.T05_LiveAlsoPassesAllCon04Checks` | ARC-06.AC2 | U | — | Live also passes all con04 checks | FAIL |

**`tests/unit/ARC_07_ConfigDefaultsTest.cpp`**

| 测试名 | 需求编号.验收点 | 类型 | 数据集 | 预期结果（一句话） | 本轮结果 |
|---|---|---|---|---|---|
| `Unit_ARC_07.T42_DefaultsEqualSection46Table` | ARC-07 / §4.6 | U | — | Defaults equal section46 table | PASS |
| `Unit_ARC_07.T43_RuntimeModifiableFlagsEqualSection46` | ARC-07 / §4.6 | U | — | Runtime modifiable flags equal section46 | PASS |
| `Unit_ARC_07.T44_DefaultTextsInSchemaEqualSection46` | ARC-07 / §4.6 | U | — | Default texts in schema equal section46 | PASS |
| `Unit_ARC_07.T45_MinimalFileTakesDefaultsPerQ02` | ARC-07 | U | TD-CFG-01 | Minimal file takes defaults per q02 | FAIL |
| `Unit_ARC_07.T46_SerializeParseRoundTrip` | ARC-07 | U | — | Serialize parse round trip | FAIL |
| `Unit_ARC_07.T47_CheckRuntimeModifiable` | ARC-07 / §4.6 | U | — | Check runtime modifiable | FAIL |
| `Unit_ARC_07.T48_UnknownKeyAndBadValueRejected` | ARC-07 | U | TD-CFG-01 | Unknown key and bad value rejected | FAIL |
| `Unit_ARC_07.T49_FeeConfigKeysPerQ18` | ARC-07,PF-10 / §4.6 | U | — | Fee config keys per q18 | FAIL |

**`tests/unit/ARC_07_ConfigMigrationTest.cpp`**

| 测试名 | 需求编号.验收点 | 类型 | 数据集 | 预期结果（一句话） | 本轮结果 |
|---|---|---|---|---|---|
| `Unit_ARC_07.T37_SchemaV0MigratesToV1WithSameValues` | ARC-07.AC3 | U | TD-CFG-01 | Schema v0 migrates to v1 with same values | FAIL |
| `Unit_ARC_07.T38_SchemaV0MappedValuesAreExact` | ARC-07.AC3 | U | TD-CFG-01 | Schema v0 mapped values are exact | FAIL |
| `Unit_ARC_07.T39_ReadSchemaVersion` | ARC-07.AC3 | U | TD-CFG-01 | Read schema version | FAIL |
| `Unit_ARC_07.T40_CurrentVersionTextIsReturnedUnchanged` | ARC-07.AC3 | U | TD-CFG-01 | Current version text is returned unchanged | FAIL |
| `Unit_ARC_07.T41_UnknownOrNewerSchemaIsUnsupported` | ARC-07.AC3 | U | TD-CFG-01 | Unknown or newer schema is unsupported | FAIL |

**`tests/unit/ARC_07_IbErrorCodesTest.cpp`**

| 测试名 | 需求编号.验收点 | 类型 | 数据集 | 预期结果（一句话） | 本轮结果 |
|---|---|---|---|---|---|
| `Unit_ARC_07.T01_Code100PacingThrottle` | ARC-07.AC1 | U | — | Code100 pacing throttle | FAIL |
| `Unit_ARC_07.T02_Code162PacingViolation` | ARC-07.AC1 | U | — | Code162 pacing violation | FAIL |
| `Unit_ARC_07.T03_Code162NonPacingIsHistoricalDataError` | ARC-07.AC1 | U | — | Code162 non pacing is historical data error | FAIL |
| `Unit_ARC_07.T04_Code326ClientIdInUse` | ARC-07.AC1 | U | — | Code326 client id in use | FAIL |
| `Unit_ARC_07.T05_Code354NoSubscription` | ARC-07.AC1 | U | — | Code354 no subscription | FAIL |
| `Unit_ARC_07.T06_Code502SocketNotConnected` | ARC-07.AC1 | U | — | Code502 socket not connected | FAIL |
| `Unit_ARC_07.T07_Code504NotConnected` | ARC-07.AC1 | U | — | Code504 not connected | FAIL |
| `Unit_ARC_07.T08_Code1100BrokerLinkLost` | ARC-07.AC1 | U | — | Code1100 broker link lost | FAIL |
| `Unit_ARC_07.T09_Code1101RestoredDataLost` | ARC-07.AC1 | U | — | Code1101 restored data lost | FAIL |
| `Unit_ARC_07.T10_Code1102RestoredDataKept` | ARC-07.AC1 | U | — | Code1102 restored data kept | FAIL |
| `Unit_ARC_07.T11_Code1300PortChanged` | ARC-07.AC1 | U | — | Code1300 port changed | FAIL |
| `Unit_ARC_07.T12_Code2104InfoOnly` | ARC-07.AC1 | U | — | Code2104 info only | FAIL |
| `Unit_ARC_07.T13_Code2106InfoOnly` | ARC-07.AC1 | U | — | Code2106 info only | FAIL |
| `Unit_ARC_07.T14_Code2110BrokerLinkLost` | ARC-07.AC1 | U | — | Code2110 broker link lost | FAIL |
| `Unit_ARC_07.T15_Code2158InfoOnly` | ARC-07.AC1 | U | — | Code2158 info only | FAIL |
| `Unit_ARC_07.T16_Code10197CompetingSession` | ARC-07.AC1 | U | — | Code10197 competing session | FAIL |
| `Unit_ARC_07.T17_Code202OrderCancelledInfoOnly` | ARC-07.AC1 | U | — | Code202 order cancelled info only | FAIL |
| `Unit_ARC_07.T18_Code201OrderRejected` | ARC-07.AC1 | U | — | Code201 order rejected | FAIL |
| `Unit_ARC_07.T19_Code203SecurityNotAvailable` | ARC-07.AC1 | U | — | Code203 security not available | FAIL |
| `Unit_ARC_07.T20_Code110PriceNotOnTick` | ARC-07.AC1 | U | — | Code110 price not on tick | FAIL |
| `Unit_ARC_07.T21_Code161CancelRejectedNotCancellable` | ARC-07.AC1 | U | — | Code161 cancel rejected not cancellable | FAIL |
| `Unit_ARC_07.T22_Code10148CancelRejected` | ARC-07.AC1 | U | — | Code10148 cancel rejected | FAIL |
| `Unit_ARC_07.T23_Code10147CancelTargetNotFound` | ARC-07.AC1 | U | — | Code10147 cancel target not found | FAIL |
| `Unit_ARC_07.T24_Code399OrderWarning` | ARC-07.AC1 | U | — | Code399 order warning | FAIL |
| `Unit_ARC_07.T25_Code2102ModifyStillProcessingWarning` | ARC-07.AC1 | U | — | Code2102 modify still processing warning | FAIL |
| `Unit_ARC_07.T26_Code2109OutsideRthIgnoredWarning` | ARC-07.AC1 | U | — | Code2109 outside rth ignored warning | FAIL |
| `Unit_ARC_07.T27_Code2137CrossSideWarning` | ARC-07.AC1 | U | — | Code2137 cross side warning | FAIL |
| `Unit_ARC_07.T28_UnlistedCodeIsUnknownLogAndAlert` | ARC-07.AC1 | U | — | Unlisted code is unknown log and alert | PASS |
| `Unit_ARC_07.T29_KnownTableCoversEverySpecCodeExactlyOnce` | ARC-07.AC1 | U | — | Known table covers every spec code exactly once | FAIL |

**`tests/unit/ARC_07_InstrumentCatalogTest.cpp`**

| 测试名 | 需求编号.验收点 | 类型 | 数据集 | 预期结果（一句话） | 本轮结果 |
|---|---|---|---|---|---|
| `Unit_ARC_07.T30_SameSymbolDifferentExchangesNotConfused` | ARC-07.AC2 | U | — | Same symbol different exchanges not confused | FAIL |
| `Unit_ARC_07.T31_AmbiguousAndNotFoundLookups` | ARC-07.AC2 | U | — | Ambiguous and not found lookups | FAIL |
| `Unit_ARC_07.T32_UpsertSameConIdUpdatesInPlace` | ARC-07.AC2 | U | — | Upsert same con id updates in place | FAIL |
| `Unit_ARC_07.T33_ValidateInstrumentBasicFields` | ARC-07.AC2 | U | — | Validate instrument basic fields | FAIL |
| `Unit_ARC_07.T34_IndexRulesPerQ31` | ARC-07.AC2 | U | — | Index rules per q31 | FAIL |
| `Unit_ARC_07.T35_IndexLookupUsesExchange` | ARC-07.AC2 | U | — | Index lookup uses exchange | FAIL |
| `Unit_ARC_07.T36_FakeInstrumentRepositoryHasCatalogSemantics` | ARC-07.AC2,ARC-02.AC1 | U | — | Fake instrument repository has catalog semantics | FAIL |

**`tests/unit/ARC_08_OrderIdAllocatorTest.cpp`**

| 测试名 | 需求编号.验收点 | 类型 | 数据集 | 预期结果（一句话） | 本轮结果 |
|---|---|---|---|---|---|
| `Unit_ARC_08.T01_SmallerNextValidIdContinuesAfterLocalMax` | ARC-08.AC2 / EX-AD-03 | U | — | Smaller next valid id continues after local max | FAIL |
| `Unit_ARC_08.T02_LargerNextValidIdWins` | ARC-08.AC2 / EX-AD-03 | U | — | Larger next valid id wins | FAIL |
| `Unit_ARC_08.T03_FirstRunWithoutPersistedMax` | ARC-08.AC2 | U | — | First run without persisted max | FAIL |
| `Unit_ARC_08.T04_NotReadyBeforeNextValidIdAndAfterDisconnect` | ARC-08.AC2 / EX-AD-03 | U | — | Not ready before next valid id and after disconnect | FAIL |
| `Unit_ARC_08.T05_NonPositiveNextValidIdRejected` | ARC-08.AC2 | U | — | Non positive next valid id rejected | FAIL |
| `Unit_ARC_08.T06_TdIb28ReplayNeverReusesIds` | ARC-08.AC2 / EX-AD-03 | U | TD-IB-28 | Td ib28 replay never reuses ids | FAIL |

**`tests/unit/CON_04_AccountModeTest.cpp`**

| 测试名 | 需求编号.验收点 | 类型 | 数据集 | 预期结果（一句话） | 本轮结果 |
|---|---|---|---|---|---|
| `Unit_CON_04.T01_MismatchedConfigSamplesAreRejectedBeforeConnect` | CON-04.AC1 | U | TD-CFG-01 | Mismatched config samples are rejected before connect | FAIL |
| `Unit_CON_04.T02_CorrectConfigSamplesPassPreConnect` | CON-04.AC1 | U | TD-CFG-01 | Correct config samples pass pre connect | FAIL |
| `Unit_CON_04.T03_PreConnectRulesWithoutConfigFiles` | CON-04.AC1 | U | — | Pre connect rules without config files | FAIL |
| `Unit_CON_04.T04_ModeOfDefaultPortFollowsRt12` | CON-04.AC1 | U | — | Mode of default port follows rt12 | FAIL |
| `Unit_CON_04.T05_ParseRunMode` | CON-04.AC1 | U | — | Parse run mode | FAIL |
| `Unit_CON_04.T06_ManagedAccountsMustContainConfiguredAccountWithMatchingPrefix` | CON-04.AC2 | U | TD-IB-27 | Managed accounts must contain configured account with matching prefix | FAIL |
| `Unit_CON_04.T07_SplitManagedAccountsTrimsAndDropsEmpty` | CON-04.AC2 | U | — | Split managed accounts trims and drops empty | FAIL |
| `Unit_CON_04.T08_LiveStartRequiresLastFourDigits` | ARC-06.AC1 | U | — | Live start requires last four digits | FAIL |
| `Unit_CON_04.T09_MaskAccountIdKeepsLastFour` | CON-04.AC2 | U | — | Mask account id keeps last four | FAIL |
| `Unit_CON_04.T10_ReplaySampleParsesWithoutAccount` | CON-04.AC1 | U | TD-CFG-01 | Replay sample parses without account | FAIL |

**`tests/unit/CON_08_OrderEntryGuardTest.cpp`**

| 测试名 | 需求编号.验收点 | 类型 | 数据集 | 预期结果（一句话） | 本轮结果 |
|---|---|---|---|---|---|
| `Unit_CON_08.T01_OrderEntryIsCompiledOutInThisBuild` | CON-08.AC1 | U | — | Order entry is compiled out in this build | PASS |
| `Unit_CON_08.T02_PlaceModifyCancelReturnOrderDisabledWithoutReachingBroker` | CON-08.AC1,CON-08.AC2 | U | — | Place modify cancel return order disabled without reaching broker | FAIL |
| `Unit_CON_08.T03_ReadOnlyRequestsPassThrough` | CON-08.AC1 | U | — | Read only requests pass through | FAIL |
| `Unit_CON_08.T04_FullDecoratorChainBlocksOrdersAndScriptNeverSeesPlaceOrder` | CON-08.AC2 | U | TD-IB-01 | Full decorator chain blocks orders and script never sees place order | FAIL |

**`tests/unit/NFR_04_CanonicalLedgerTest.cpp`**

| 测试名 | 需求编号.验收点 | 类型 | 数据集 | 预期结果（一句话） | 本轮结果 |
|---|---|---|---|---|---|
| `Unit_NFR_04.T01_Sha256MatchesFips180Vectors` | NFR-04.AC1,TST-07.AC1 | U | — | Sha256 matches fips180 vectors | FAIL |
| `Unit_NFR_04.T02_ExportHasFourSectionsHeadersAndLfOnly` | NFR-04.AC1 | U | — | Export has four sections headers and lf only | FAIL |
| `Unit_NFR_04.T03_ExportRowsSortedAndFormatted` | NFR-04.AC1 | U | — | Export rows sorted and formatted | FAIL |
| `Unit_NFR_04.T04_ExportIsDeterministicRegardlessOfInputOrder` | NFR-04.AC1 | U | — | Export is deterministic regardless of input order | FAIL |
| `Unit_NFR_04.T05_ExportRejectsDelimiterInTextAndFillSeqGaps` | NFR-04.AC1 | U | — | Export rejects delimiter in text and fill seq gaps | FAIL |
| `Unit_NFR_04.T06_EmptyLedgerExportsHeadersAndCashRow` | NFR-04.AC1 | U | — | Empty ledger exports headers and cash row | FAIL |

**`tests/unit/OMS_02_OrderStateMachineTest.cpp`**

| 测试名 | 需求编号.验收点 | 类型 | 数据集 | 预期结果（一句话） | 本轮结果 |
|---|---|---|---|---|---|
| `Unit_OMS_02.T00_WorkingAndTerminalSets` | OMS-02.AC1 / §4.4 状态说明 | U | — | Working and terminal sets | FAIL |
| `Unit_OMS_02.T01_Row1_CreatedSendSucceeded` | OMS-02.AC1 / §4.4#1 | U | — | Row1 created send succeeded | FAIL |
| `Unit_OMS_02.T02_Row2_CreatedLocalAbort` | OMS-02.AC1 / §4.4#2 | U | — | Row2 created local abort | FAIL |
| `Unit_OMS_02.T03_Row3_PendingSubmitApiPending` | OMS-02.AC1 / §4.4#3 | U | — | Row3 pending submit api pending | FAIL |
| `Unit_OMS_02.T04_Row4_PreSubmittedStopsAckTimer` | OMS-02.AC1 / §4.4#4 | U | — | Row4 pre submitted stops ack timer | FAIL |
| `Unit_OMS_02.T05_Row5_SubmittedStopsAckTimer` | OMS-02.AC1 / §4.4#5 | U | — | Row5 submitted stops ack timer | FAIL |
| `Unit_OMS_02.T06_Row6_AckTimeoutToUnknown` | OMS-02.AC1 / §4.4#6 | U | — | Row6 ack timeout to unknown | FAIL |
| `Unit_OMS_02.T07_Row7_UnknownQueryFound` | OMS-02.AC1 / §4.4#7 | U | — | Row7 unknown query found | FAIL |
| `Unit_OMS_02.T08_Row8_UnknownNotFoundTwice` | OMS-02.AC1 / §4.4#8 | U | — | Row8 unknown not found twice | FAIL |
| `Unit_OMS_02.T09_Row9_PartialFillInWorkingState` | OMS-02.AC1 / §4.4#9 | U | — | Row9 partial fill in working state | FAIL |
| `Unit_OMS_02.T10_Row10_FullFillOrFilledStatus` | OMS-02.AC1 / §4.4#10 | U | — | Row10 full fill or filled status | FAIL |
| `Unit_OMS_02.T11_Row11_CancelRequested` | OMS-02.AC1 / §4.4#11 | U | — | Row11 cancel requested | FAIL |
| `Unit_OMS_02.T12_Row12_PendingCancelToPreCancelled` | OMS-02.AC1 / §4.4#12 | U | — | Row12 pending cancel to pre cancelled | FAIL |
| `Unit_OMS_02.T13_Row13_CancelConfirmedRestoresProtectionForSell` | OMS-02.AC1 / §4.4#13 | U | — | Row13 cancel confirmed restores protection for sell | FAIL |
| `Unit_OMS_02.T14_Row14_FillDuringCancelIsBooked` | OMS-02.AC1 / §4.4#14 | U | — | Row14 fill during cancel is booked | FAIL |
| `Unit_OMS_02.T15_Row15_CancelRejectedFollowsBrokerState` | OMS-02.AC1 / §4.4#15 | U | — | Row15 cancel rejected follows broker state | FAIL |
| `Unit_OMS_02.T16_Row16_CancelTimeoutToUnknown` | OMS-02.AC1 / §4.4#16 | U | — | Row16 cancel timeout to unknown | FAIL |
| `Unit_OMS_02.T17_Row17_ApiCancelledFromNonTerminal` | OMS-02.AC1 / §4.4#17 | U | — | Row17 api cancelled from non terminal | FAIL |
| `Unit_OMS_02.T18_Row18_BrokerRejectOrInactive` | OMS-02.AC1 / §4.4#18 | U | — | Row18 broker reject or inactive | FAIL |
| `Unit_OMS_02.T19_Row19_WarningAddsFlagInAnyState` | OMS-02.AC1 / §4.4#19 | U | — | Row19 warning adds flag in any state | FAIL |
| `Unit_OMS_02.T20_Row20_BrokerChangedParamsAreRecorded` | OMS-02.AC1 / §4.4#20 | U | — | Row20 broker changed params are recorded | FAIL |
| `Unit_OMS_02.T21_Row21_SocketDisconnectMarksPendingVerification` | OMS-02.AC1 / §4.4#21 | U | — | Row21 socket disconnect marks pending verification | FAIL |
| `Unit_OMS_02.T22_Row22_DayOrderCancelledAtCloseIsNormal` | OMS-02.AC1 / §4.4#22 | U | — | Row22 day order cancelled at close is normal | FAIL |
| `Unit_OMS_02.T23_Row23_LateFillAfterCancelIsBookedWithAlert` | OMS-02.AC1 / §4.4#23 | U | — | Row23 late fill after cancel is booked with alert | FAIL |
| `Unit_OMS_02.T24_Row24_InactiveThenWorkingStatus` | OMS-02.AC1 / §4.4#24 | U | — | Row24 inactive then working status | FAIL |
| `Unit_OMS_02.T25_Row25_FilledNeverRegresses` | OMS-02.AC1 / §4.4#25 | U | — | Row25 filled never regresses | FAIL |
| `Unit_OMS_02.T26_Row26_DuplicateTerminalStatusIgnored` | OMS-02.AC1 / §4.4#26 | U | — | Row26 duplicate terminal status ignored | FAIL |
| `Unit_OMS_02.T27_Row27_DuplicateExecIdIgnored` | OMS-02.AC1 / §4.4#27 | U | — | Row27 duplicate exec id ignored | FAIL |
| `Unit_OMS_02.T28_Row28_ExecutionCorrectionReplacesAndKeepsOriginal` | OMS-02.AC1 / §4.4#28 | U | — | Row28 execution correction replaces and keeps original | FAIL |
| `Unit_OMS_02.T29_Row29_NoNewAutoOrderWhileSymbolHasUnknownOrder` | OMS-02.AC1 / §4.4#29 | U | — | Row29 no new auto order while symbol has unknown order | FAIL |
| `Unit_OMS_02.T30_Q19_FillInUnknownIsBookedWithAlert` | OMS-02.AC1 / §4.4 表外（Q-19#1） | U | — | Q19 fill in unknown is booked with alert | FAIL |
| `Unit_OMS_02.T31_Q19_FillCompletingUnknownOrderGoesFilled` | OMS-02.AC1 / §4.4 表外（Q-19#1） | U | — | Q19 fill completing unknown order goes filled | FAIL |
| `Unit_OMS_02.T32_Q19_FillInCreatedIsBookedWithAlert` | OMS-02.AC1 / §4.4 表外（Q-19#1） | U | — | Q19 fill in created is booked with alert | FAIL |
| `Unit_OMS_02.T33_Q19_BrokerInitiatedCancelOutsideCloseAlerts` | OMS-02.AC1 / §4.4 表外（Q-19#2） | U | — | Q19 broker initiated cancel outside close alerts | FAIL |
| `Unit_OMS_02.T34_Q19_PreCancelledCancelRejectedSameAsRow15` | OMS-02.AC1 / §4.4 表外（Q-19#3）→ #15 | U | — | Q19 pre cancelled cancel rejected same as row15 | FAIL |
| `Unit_OMS_02.T35_Q19_UnknownReceivingStatusSameAsRow7` | OMS-02.AC1 / §4.4 表外（Q-19#4）→ #7 | U | — | Q19 unknown receiving status same as row7 | FAIL |
| `Unit_OMS_02.T36_Q19_OtherUnlistedCombinationsAreIllegal` | OMS-02.AC1 / §4.4 表外（Q-19#5） | U | — | Q19 other unlisted combinations are illegal | FAIL |
| `Unit_OMS_02.T37_InvalidInputsRejectedAndRecordUnchanged` | OMS-02.AC1 / §4.4 输入校验 | U | — | Invalid inputs rejected and record unchanged | FAIL |

**`tests/unit/PF_03_TargetTest.cpp`**

| 测试名 | 需求编号.验收点 | 类型 | 数据集 | 预期结果（一句话） | 本轮结果 |
|---|---|---|---|---|---|
| `Unit_PF_03.T01_TargetNotSummingTo100IsRejected` | PF-03.AC1 / EX-NM-03 | U | — | Target not summing to100 is rejected | FAIL |
| `Unit_PF_03.T02_ZeroZeroHundredIsAccepted` | PF-03.AC2 / EX-NM-04 | U | — | Zero zero hundred is accepted | FAIL |
| `Unit_PF_03.T03_ModificationCreatesNextVersionAndOldOneStaysQueryable` | PF-03.AC3 | U | — | Modification creates next version and old one stays queryable | FAIL |
| `Unit_PF_03.T04_ComponentOutOfRangeIsRejected` | PF-03.AC1 | U | — | Component out of range is rejected | FAIL |
| `Unit_PF_03.T05_IntraClassWeightValidation` | PF-03.AC2 | U | — | Intra class weight validation | FAIL |
| `Unit_PF_03.T06_EarlierEffectiveTimeOrBadWeightsLeaveHistoryUnchanged` | PF-03.AC3 | U | — | Earlier effective time or bad weights leave history unchanged | FAIL |
| `Unit_PF_03.T07_RestoreRequiresConsecutiveVersions` | PF-03.AC3 | U | — | Restore requires consecutive versions | FAIL |

**`tests/unit/PF_04_LargestRemainderTest.cpp`**

| 测试名 | 需求编号.验收点 | 类型 | 数据集 | 预期结果（一句话） | 本轮结果 |
|---|---|---|---|---|---|
| `Unit_PF_04.T01_ThirtyThreePointFourCase` | PF-04.AC1 | U | — | Thirty three point four case | FAIL |
| `Unit_PF_04.T02_FiftyPointFiveTieGoesToA` | PF-04.AC2 | U | — | Fifty point five tie goes to a | FAIL |
| `Unit_PF_04.T03_LargestRemainderGoesToC` | PF-04.AC3 | U | — | Largest remainder goes to c | FAIL |
| `Unit_PF_04.T04_EqualRemaindersAThenB` | PF-04.AC4 | U | — | Equal remainders athen b | FAIL |
| `Unit_PF_04.T05_ValuesAreFirstRoundedTo1e6` | PF-04.AC1,PF-04.AC4 | U | — | Values are first rounded to1e6 | FAIL |
| `Unit_PF_04.T06_InvalidInputs` | PF-04.AC1 | U | — | Invalid inputs | FAIL |

**`tests/unit/PF_05_IntraClassWeightsTest.cpp`**

| 测试名 | 需求编号.验收点 | 类型 | 数据集 | 预期结果（一句话） | 本轮结果 |
|---|---|---|---|---|---|
| `Unit_PF_05.T01_ThreeEqualWeightsAre34_33_33` | PF-05.AC1 | U | — | Three equal weights are34 33 33 | FAIL |
| `Unit_PF_05.T02_ClassTargetSplitByWeights` | PF-05.AC2 | U | — | Class target split by weights | FAIL |
| `Unit_PF_05.T03_CashBelowBufferRaisedAndDeductedFromSingleMember` | PF-05.AC3 | U | — | Cash below buffer raised and deducted from single member | FAIL |
| `Unit_PF_05.T04_CashRaiseDeductedProRataAndRoundedOnce` | PF-05.AC3 | U | — | Cash raise deducted pro rata and rounded once | FAIL |
| `Unit_PF_05.T05_CashOnlyClassExceedsTargetWhenNothingToDeduct` | PF-05.AC3 | U | — | Cash only class exceeds target when nothing to deduct | FAIL |
| `Unit_PF_05.T06_ResidualIsNotRedistributed` | PF-05.AC2 | U | — | Residual is not redistributed | FAIL |
| `Unit_PF_05.T07_InvalidWeightsRejected` | PF-05.AC2 | U | — | Invalid weights rejected | FAIL |
| `Unit_PF_05.T08_ToMemberWeightsConvertsPercentToRatio` | PF-05.AC2 | U | — | To member weights converts percent to ratio | FAIL |
| `Unit_PF_05.T09_MaxOfFloorAndNavPct` | PF-05.AC3 / §4.6 | U | — | Max of floor and nav pct | FAIL |
| `Unit_PF_05.T10_FirstRunSuggestionFromMarketValues` | PF-05.AC1 | U | — | First run suggestion from market values | FAIL |

**`tests/unit/PF_06_RebalanceMonitorTest.cpp`**

| 测试名 | 需求编号.验收点 | 类型 | 数据集 | 预期结果（一句话） | 本轮结果 |
|---|---|---|---|---|---|
| `Unit_PF_06.T17_WeekendHourProducesNoEvents` | PF-06.AC5 / EX-TM-03 | U | TD-CAL-01,TD-PF-05 | Weekend hour produces no events | FAIL |
| `Unit_PF_06.T18_SpecialClosureHourProducesNoEvents` | PF-06.AC5 / EX-TM-03 | U | TD-CAL-01,TD-PF-05 | Special closure hour produces no events | FAIL |
| `Unit_PF_06.T19_AfterCloseHourProducesNoEvents` | PF-06.AC5 / EX-TM-03 | U | TD-CAL-01,TD-PF-05 | After close hour produces no events | FAIL |
| `Unit_PF_06.T20_SamePortfolioDuringRthProducesOneProposal` | PF-06.AC5,PF-06.AC1 | U | TD-CAL-01,TD-PF-05 | Same portfolio during rth produces one proposal | FAIL |
| `Unit_PF_06.T21_StalePriceClassIsNotEvaluatedOthersAre` | PF-06.AC1,PF-08.AC3 | U | TD-CAL-01,TD-PF-05 | Stale price class is not evaluated others are | FAIL |

**`tests/unit/PF_06_TriggersTest.cpp`**

| 测试名 | 需求编号.验收点 | 类型 | 数据集 | 预期结果（一句话） | 本轮结果 |
|---|---|---|---|---|---|
| `Unit_PF_06.T01_Deviation4_99ppDoesNotTrigger` | PF-06.AC1 | U | — | Deviation4 99pp does not trigger | FAIL |
| `Unit_PF_06.T02_Deviation5_00ppTriggers` | PF-06.AC1 | U | — | Deviation5 00pp triggers | FAIL |
| `Unit_PF_06.T03_Deviation5_01ppTriggers` | PF-06.AC1 | U | — | Deviation5 01pp triggers | FAIL |
| `Unit_PF_06.T04_PnL9_99PercentDoesNotTrigger` | PF-06.AC2 | U | — | Pn l9 99 percent does not trigger | FAIL |
| `Unit_PF_06.T05_PnL10_00PercentTriggersEitherSign` | PF-06.AC2 | U | — | Pn l10 00 percent triggers either sign | FAIL |
| `Unit_PF_06.T06_ManualBuyIsNotPnL_ExPf03` | PF-06.AC3 / EX-PF-03 | U | — | Manual buy is not pn l ex pf03 | FAIL |
| `Unit_PF_06.T07_CostBasisCounterExample_ExPf04` | PF-06.AC3 / EX-PF-04 | U | — | Cost basis counter example ex pf04 | FAIL |
| `Unit_PF_06.T08_FlowAccumulatorRules` | PF-06.AC3 | U | — | Flow accumulator rules | FAIL |
| `Unit_PF_06.T09_QuarterFirstDayHolidayPostponed` | PF-06.AC4 / EX-TM-03 / §4.5 i | U | TD-CAL-01 | Quarter first day holiday postponed | FAIL |
| `Unit_PF_06.T10_LateStartWithinPeriodCatchesUpOnce` | PF-06.AC4 | U | TD-CAL-01 | Late start within period catches up once | FAIL |
| `Unit_PF_06.T11_MissedPeriodIsNotCaughtUpInNextPeriod` | PF-06.AC4 | U | TD-CAL-01 | Missed period is not caught up in next period | FAIL |
| `Unit_PF_06.T12_MonthlyFirstDayOnSundayPostponedAndRestoredPeriodsRespected` | PF-06.AC4 / EX-TM-03 | U | TD-CAL-01 | Monthly first day on sunday postponed and restored periods respected | FAIL |
| `Unit_PF_06.T13_PeriodicIgnoresClassEvaluableAndNeedsCalendar` | PF-06.AC4 | U | TD-CAL-01 | Periodic ignores class evaluable and needs calendar | FAIL |
| `Unit_PF_06.T14_PnLTriggerSkipsClassWithNonPositiveValue` | PF-06.AC2 | U | — | Pn ltrigger skips class with non positive value | FAIL |
| `Unit_PF_06.T15_NonEvaluableClassIsSkippedOthersStillEvaluated` | PF-06.AC1,PF-08.AC3 | U | — | Non evaluable class is skipped others still evaluated | FAIL |
| `Unit_PF_06.T16_TriggerSetOrderingDisabledAndDuplicates` | PF-06.AC1,PF-06.AC2 | U | — | Trigger set ordering disabled and duplicates | FAIL |

**`tests/unit/PF_07_ValuationTest.cpp`**

| 测试名 | 需求编号.验收点 | 类型 | 数据集 | 预期结果（一句话） | 本轮结果 |
|---|---|---|---|---|---|
| `Unit_PF_07.T01_SwingSaleKeepsClassValue_ExPf01Sample` | PF-07.AC1 / EX-PF-01 / §4.1 | U | TD-PF-12 | Swing sale keeps class value ex pf01 sample | FAIL |
| `Unit_PF_07.T02_SwingSaleThroughLedgerDoesNotChangeClassValue` | PF-07.AC1 / EX-PF-01 / §4.1 | U | — | Swing sale through ledger does not change class value | FAIL |
| `Unit_PF_07.T03_IntradaySoldStillCountsQuotaTimesPrice` | PF-07.AC1 / EX-PF-02 / §4.1 | U | — | Intraday sold still counts quota times price | FAIL |
| `Unit_PF_07.T04_IntradayUnsettledCashExcludedFromAllClasses` | PF-07.AC1 / EX-PF-02 / §4.1 | U | TD-PF-13 | Intraday unsettled cash excluded from all classes | SKIP |
| `Unit_PF_07.T05_IntradayLayerDisabledWhenStartedAfterOpenWithoutSnapshot` | PF-07.AC2 / §4.5 d | U | — | Intraday layer disabled when started after open without snapshot | FAIL |
| `Unit_PF_07.T06_IntradayLockedOrSnapshotBasedQuota` | PF-07.AC2 / §4.5 d | U | — | Intraday locked or snapshot based quota | FAIL |
| `Unit_PF_07.T07_FreeCashExcludesLayerCashAndPendingBuys` | PF-07.AC1 / §4.1 | U | — | Free cash excludes layer cash and pending buys | FAIL |
| `Unit_PF_07.T08_ClassEvaluableFollowsPriceUsability` | PF-07.AC1,PF-08.AC3 | U | TD-PF-01 | Class evaluable follows price usability | FAIL |
| `Unit_PF_07.T09_ValuationErrors` | PF-07.AC1 | U | — | Valuation errors | FAIL |
| `Unit_PF_07.T10_NetLiquidationUsesActualSharesAndSubtractsBorrowing` | PF-08.AC4 | U | TD-PF-07 | Net liquidation uses actual shares and subtracts borrowing | FAIL |

**`tests/unit/PF_08_PositionAndPriceTest.cpp`**

| 测试名 | 需求编号.验收点 | 类型 | 数据集 | 预期结果（一句话） | 本轮结果 |
|---|---|---|---|---|---|
| `Unit_PF_08.T01_ExPf08AnchorStopAndSellKeepsAnchor` | PF-08.AC1 / EX-PF-08 / §4.2#2,§4.2#4 | U | — | Ex pf08 anchor stop and sell keeps anchor | FAIL |
| `Unit_PF_08.T02_ManualBuyToCoreUpdatesAnchor` | PF-08.AC1 / EX-PF-08 | U | — | Manual buy to core updates anchor | FAIL |
| `Unit_PF_08.T03_IntradayRebuyDoesNotChangeAnchor` | PF-08.AC1 | U | — | Intraday rebuy does not change anchor | FAIL |
| `Unit_PF_08.T04_SwingStrategyBuyUpdatesAnchorEntryAndUsesLayerCash` | PF-08.AC1 / §4.1 | U | — | Swing strategy buy updates anchor entry and uses layer cash | FAIL |
| `Unit_PF_08.T05_AnchorLifecycleFirstBuyClearAtZeroKeepWithFraction` | PF-08.AC1 | U | — | Anchor lifecycle first buy clear at zero keep with fraction | FAIL |
| `Unit_PF_08.T06_StopPriceRoundsUpToTickOnceFromExactValue` | PF-08.AC1 / EX-PF-08 / §4.2#2 | U | — | Stop price rounds up to tick once from exact value | FAIL |
| `Unit_PF_08.T07_CoreToSwingTransferWeightsSwingEntry` | PF-08.AC1 | U | — | Core to swing transfer weights swing entry | FAIL |
| `Unit_PF_08.T08_FractionalSharesStayInCoreAndAreNotSellable` | PF-08.AC1 / EX-PF-15 / §4.1 小数股 | U | — | Fractional shares stay in core and are not sellable | FAIL |
| `Unit_PF_08.T09_BaselineResetOnCompletionAndBrokerCostStored` | PF-08.AC2 | U | — | Baseline reset on completion and broker cost stored | FAIL |
| `Unit_PF_08.T10_PriceDuringRthLastTradeOrMidQuote` | PF-08.AC3 | U | — | Price during rth last trade or mid quote | FAIL |
| `Unit_PF_08.T11_ClosedMarketUsesLastCloseAndDisablesTriggers` | PF-08.AC3 | U | — | Closed market uses last close and disables triggers | FAIL |
| `Unit_PF_08.T12_StaleQuoteUsesLastValidAndBlocksTriggersAndOrders` | PF-08.AC3 | U | — | Stale quote uses last valid and blocks triggers and orders | FAIL |
| `Unit_PF_08.T13_MissingPriceFieldsReturnStalePrice` | PF-08.AC3 | U | — | Missing price fields return stale price | FAIL |
| `Unit_PF_08.T14_NetLiqDeviationStrictlyGreaterThanHalfPercentFails` | PF-08.AC4 | U | — | Net liq deviation strictly greater than half percent fails | FAIL |

**`tests/unit/PF_10_FeeEstimatorTest.cpp`**

| 测试名 | 需求编号.验收点 | 类型 | 数据集 | 预期结果（一句话） | 本轮结果 |
|---|---|---|---|---|---|
| `Unit_PF_10.T31_FixedFeeEstimatorMatchesQ18Table` | PF-10.AC1 | U | — | Fixed fee estimator matches q18 table | SKIP |

**`tests/unit/PF_10_RebalancePlannerTest.cpp`**

| 测试名 | 需求编号.验收点 | 类型 | 数据集 | 预期结果（一句话） | 本轮结果 |
|---|---|---|---|---|---|
| `Unit_PF_10.T01_TdPf01RegularPlanMatchesExpected` | PF-10.AC1,PF-10.AC3 | U | TD-PF-01 | Td pf01 regular plan matches expected | FAIL |
| `Unit_PF_10.T02_TdPf02OneSharePosition` | PF-10.AC1 / EX-PF-13 | U | TD-PF-02 | Td pf02 one share position | FAIL |
| `Unit_PF_10.T03_TdPf03HighPriceBrkaIntegerSharesResidual` | PF-10.AC1,PF-10.AC3 / EX-PF-13 | U | TD-PF-03 | Td pf03 high price brka integer shares residual | FAIL |
| `Unit_PF_10.T04_TdPf04ZeroCashFundedBySellsWithFees` | PF-10.AC1 / EX-PF-13 | U | TD-PF-04 | Td pf04 zero cash funded by sells with fees | FAIL |
| `Unit_PF_10.T05_TdPf05EmptyClassFullyBought` | PF-10.AC1 / EX-PF-13 | U | TD-PF-05 | Td pf05 empty class fully bought | FAIL |
| `Unit_PF_10.T06_TdPf06CoreInsufficientSellCappedAtWholeShares` | PF-10.AC1,PF-10.AC3 | U | TD-PF-06 | Td pf06 core insufficient sell capped at whole shares | FAIL |
| `Unit_PF_10.T07_TdPf07CoreTargetNegativeRedistributed` | PF-10.AC1,PF-10.AC2 / EX-PF-06 | U | TD-PF-07 | Td pf07 core target negative redistributed | FAIL |
| `Unit_PF_10.T08_TdPf08AllClassesUpPlanEmpty` | PF-10.AC1 / EX-PF-07 | U | TD-PF-08 | Td pf08 all classes up plan empty | FAIL |
| `Unit_PF_10.T09_TdPf09Target0_0_100SellsCoreOnly` | PF-10.AC1,PF-10.AC3 / EX-NM-04 | U | TD-PF-09 | Td pf09 target0 0 100 sells core only | FAIL |
| `Unit_PF_10.T10_TdPf10FractionalSharesStayInCore` | PF-10.AC1 / EX-PF-15 / §4.1 小数股 | U | TD-PF-10 | Td pf10 fractional shares stay in core | FAIL |
| `Unit_PF_10.T11_TdPf11FrozenSymbolNotBought` | PF-10.AC1,PF-10.AC3 / §4.2#13 | U | TD-PF-11 | Td pf11 frozen symbol not bought | FAIL |
| `Unit_PF_10.T12_TdPf12SwingLayerCashPlanEmpty` | PF-10.AC1 / EX-PF-01 | U | TD-PF-12 | Td pf12 swing layer cash plan empty | FAIL |
| `Unit_PF_10.T13_TdPf13IntradaySoldPlanEmpty` | PF-10.AC1 / EX-PF-02 | U | TD-PF-13 | Td pf13 intraday sold plan empty | SKIP |
| `Unit_PF_10.T14_TdPf14NetLiqDeviationNoPlan` | PF-10.AC1,PF-08.AC4 | U | TD-PF-14 | Td pf14 net liq deviation no plan | FAIL |
| `Unit_PF_10.T15_TdPf15CashInsufficientBuyNotScaled` | PF-10.AC1,PF-10.AC3 | U | TD-PF-15 | Td pf15 cash insufficient buy not scaled | FAIL |
| `Unit_PF_10.T16_TdPf16CashBufferRaiseDeductedInClass` | PF-10.AC1,PF-05.AC3 | U | TD-PF-16 | Td pf16 cash buffer raise deducted in class | FAIL |
| `Unit_PF_10.T17_ExPf06NoTslaOrderAndNvdaTargetReducedTo15000` | PF-10.AC2 / EX-PF-06 | U | TD-PF-07 | Ex pf06 no tsla order and nvda target reduced to15000 | FAIL |
| `Unit_PF_10.T18_EveryClassDeviatingAtLeast1ppHasReason` | PF-10.AC3 | U | TD-PF-03,TD-PF-09 | Every class deviating at least1pp has reason | FAIL |
| `Unit_PF_10.T19_BuyFloorUsesExactRationalNotPreRounded` | PF-10.AC1 | U | — | Buy floor uses exact rational not pre rounded | FAIL |
| `Unit_PF_10.T20_SellCeilUsesExactRationalNotPreRounded` | PF-10.AC1 | U | — | Sell ceil uses exact rational not pre rounded | FAIL |
| `Unit_PF_10.T21_MinTradeStrictlyLessSkipsEqualPlaces` | PF-10.AC1,PF-10.AC3 | U | — | Min trade strictly less skips equal places | FAIL |
| `Unit_PF_10.T22_StalePriceMemberNotOrderedReasonStalePrice` | PF-10.AC3,PF-08.AC3 | U | TD-PF-01 | Stale price member not ordered reason stale price | FAIL |
| `Unit_PF_10.T23_NetLiqDeviationExactlyHalfPercentStillPlans` | PF-08.AC4 | U | TD-PF-14 | Net liq deviation exactly half percent still plans | FAIL |
| `Unit_PF_10.T24_MissingBrokerNetLiqIsInvalidArgument` | PF-08.AC4 | U | TD-PF-01 | Missing broker net liq is invalid argument | FAIL |
| `Unit_PF_10.T25_HeldInstrumentMissingFromNonZeroClassWeightsIsInvalid` | PF-10.AC1 | U | TD-PF-01 | Held instrument missing from non zero class weights is invalid | FAIL |
| `Unit_PF_10.T26_EffectiveTargetCashPlaceholderMatchesTdPf11` | PF-10.AC1 | U | TD-PF-11 | Effective target cash placeholder matches td pf11 | FAIL |
| `Unit_PF_10.T27_EffectiveTargetWithoutFrozenEqualsTarget` | PF-10.AC1 | U | — | Effective target without frozen equals target | FAIL |
| `Unit_PF_10.T28_EffectiveTargetRedistributeInClass` | PF-10.AC1 | U | — | Effective target redistribute in class | FAIL |
| `Unit_PF_10.T29_EffectiveTargetRedistributeFallsBackToCashPlaceholder` | PF-10.AC1 | U | — | Effective target redistribute falls back to cash placeholder | FAIL |
| `Unit_PF_10.T30_EffectiveTargetFrozenNotInAnyClassIsInvalid` | PF-10.AC1 | U | — | Effective target frozen not in any class is invalid | FAIL |

**`tests/unit/PF_20_RebalanceMonitorTest.cpp`**

| 测试名 | 需求编号.验收点 | 类型 | 数据集 | 预期结果（一句话） | 本轮结果 |
|---|---|---|---|---|---|
| `Unit_PF_20.T15_ExPf07ThreeClassesUp10PercentExactNumbers` | PF-20.AC4 / EX-PF-07 / §4.3#4 | U | TD-CAL-01,TD-PF-08 | Ex pf07 three classes up10 percent exact numbers | SKIP |
| `Unit_PF_20.T16_EmptyPlanAfterPnLTriggerResetsBaselineAndEmitsNoEvent` | PF-20.AC4,PF-08.AC2 / EX-PF-07 / §4.3#4 | U | TD-CAL-01 | Empty plan after pn ltrigger resets baseline and emits no event | FAIL |
| `Unit_PF_20.T17_EmptyPlanFromDeviationCoolsDownUntilNextOpen` | PF-20.AC4,PF-20.AC2 / §4.3#4,§4.3#2 | U | TD-CAL-01 | Empty plan from deviation cools down until next open | FAIL |
| `Unit_PF_20.T18_PersistentDeviationKeepsAtMostOnePendingEvent` | PF-20.AC1 / §4.3#1 | U | TD-CAL-01,TD-PF-05 | Persistent deviation keeps at most one pending event | FAIL |
| `Unit_PF_20.T19_RejectedProposalCoolsDownThenReturnsNextDay` | PF-20.AC2 / EX-PF-05 / §4.3#2 | U | TD-CAL-01,TD-PF-05 | Rejected proposal cools down then returns next day | FAIL |
| `Unit_PF_20.T20_TriggerAt1535DeferredAndReevaluatedNextMorning` | PF-20.AC3 / §4.3#3 | U | TD-CAL-01,TD-PF-05 | Trigger at1535 deferred and reevaluated next morning | FAIL |
| `Unit_PF_20.T21_PlanExecutingClassesProduceNoNewEvents` | PF-20.AC6 / §4.3#6 | U | TD-CAL-01,TD-PF-05 | Plan executing classes produce no new events | FAIL |
| `Unit_PF_20.T22_UnreachableClassPausesItsTriggers` | PF-20.AC7 / EX-NM-04 / §4.3#7 | U | TD-CAL-01,TD-PF-09 | Unreachable class pauses its triggers | FAIL |
| `Unit_PF_20.T23_ReadOnlyLogsSuppressedAndEmitsNothing` | PF-20.AC8 / §4.3#8 | U | TD-CAL-01,TD-PF-05 | Read only logs suppressed and emits nothing | FAIL |
| `Unit_PF_20.T24_NetLiqDeviationAlertsAndSkipsPlan` | PF-08.AC4 | U | TD-CAL-01,TD-PF-05 | Net liq deviation alerts and skips plan | FAIL |
| `Unit_PF_20.T25_OverflowDuringEvaluationAbortsAndPausesAutoTrading` | ARC-05.AC2 / EX-NM-01 | U | TD-CAL-01,TD-PF-05 | Overflow during evaluation aborts and pauses auto trading | FAIL |

**`tests/unit/PF_20_TriggerSuppressorTest.cpp`**

| 测试名 | 需求编号.验收点 | 类型 | 数据集 | 预期结果（一句话） | 本轮结果 |
|---|---|---|---|---|---|
| `Unit_PF_20.T01_AtMostOnePendingEventPerTriggerAndClass` | PF-20.AC1 / §4.3#1 | U | TD-CAL-01 | At most one pending event per trigger and class | FAIL |
| `Unit_PF_20.T02_RejectedEventCoolsDownForTheRestOfTheDay_ExPf05` | PF-20.AC2 / EX-PF-05 / §4.3#2 | U | TD-CAL-01 | Rejected event cools down for the rest of the day ex pf05 | FAIL |
| `Unit_PF_20.T03_CooldownIncreaseThresholdIsInclusiveAndUsesAbsoluteValue` | PF-20.AC2 / EX-PF-05 / §4.3#2 | U | TD-CAL-01 | Cooldown increase threshold is inclusive and uses absolute value | FAIL |
| `Unit_PF_20.T04_CooldownEndsAtNextTradingDayOpen` | PF-20.AC2 / §4.3#2,§4.5 h | U | TD-CAL-01 | Cooldown ends at next trading day open | FAIL |
| `Unit_PF_20.T05_ApprovedEventDoesNotCoolDown` | PF-20.AC2 / §4.3#2 | U | TD-CAL-01 | Approved event does not cool down | FAIL |
| `Unit_PF_20.T06_PnLCooldownNeedsHalfOfY` | PF-20.AC2 / §4.3#2 | U | TD-CAL-01 | Pn lcooldown needs half of y | FAIL |
| `Unit_PF_20.T07_TriggerWithinLast30MinutesDeferredToNextOpen` | PF-20.AC3 / §4.3#3,§4.5 | U | TD-CAL-01 | Trigger within last30 minutes deferred to next open | FAIL |
| `Unit_PF_20.T08_PlanExecutingSuppressesSameClassOnly` | PF-20.AC6 / §4.3#6 | U | TD-CAL-01 | Plan executing suppresses same class only | FAIL |
| `Unit_PF_20.T09_PausedClassProducesNoEventsUntilResumed` | PF-20.AC7 / §4.3#7 | U | TD-CAL-01 | Paused class produces no events until resumed | FAIL |
| `Unit_PF_20.T10_ReadOnlySuppressesEverything` | PF-20.AC8 / §4.3#8 | U | TD-CAL-01 | Read only suppresses everything | FAIL |
| `Unit_PF_20.T11_DecisionOrder8_7_6_1_2_3` | PF-20.AC1,PF-20.AC2,PF-20.AC3,PF-20.AC6,PF-20.AC7,PF-20.AC8 / §4.3 | U | TD-CAL-01 | Decision order8 7 6 1 2 3 | FAIL |
| `Unit_PF_20.T12_PeriodicTriggerKeyHasNoClass` | PF-20.AC1 / §4.3#1 | U | TD-CAL-01 | Periodic trigger key has no class | FAIL |
| `Unit_PF_20.T13_StrategyFiresAtMostOncePerBar` | PF-20.AC5 / §4.3#5 | U | — | Strategy fires at most once per bar | FAIL |
| `Unit_PF_20.T14_EmptyPlanEntersCooldownPerQ16b` | PF-20.AC4 / §4.3#4 | U | TD-CAL-01 | Empty plan enters cooldown per q16b | SKIP |

**`tests/unit/RSK_06_LeverageDisabledTest.cpp`**

| 测试名 | 需求编号.验收点 | 类型 | 数据集 | 预期结果（一句话） | 本轮结果 |
|---|---|---|---|---|---|
| `Unit_RSK_06.T01_LeverageCompiledOut` | RSK-06.AC1 | U | — | Leverage compiled out | PASS |
| `Unit_RSK_06.T02_ConfigSchemaHasNoLeverageKey` | RSK-06.AC1 | U | — | Config schema has no leverage key | PASS |
| `Unit_RSK_06.T03_IsForbiddenLeverageKeyByPrefixCaseInsensitive` | RSK-06.AC1 | U | — | Is forbidden leverage key by prefix case insensitive | FAIL |
| `Unit_RSK_06.T04_ConfigWithAnyLeverageKeyIsRejectedWhateverTheValue` | RSK-06.AC1 | U | TD-CFG-01 | Config with any leverage key is rejected whatever the value | FAIL |

**`tests/unit/TST_02_SmokeTest.cpp`**

| 测试名 | 需求编号.验收点 | 类型 | 数据集 | 预期结果（一句话） | 本轮结果 |
|---|---|---|---|---|---|
| `Unit_TST_02.T01_GoogleTestHarnessRunsAndLinksTradingCore` | TST-02 | U | — | Google test harness runs and links trading core | PASS |
| `Unit_TST_02.T02_TestDataDirectoryIsReadableAndSandboxed` | TST-02 | U | — | Test data directory is readable and sandboxed | PASS |

**`tests/unit/TST_02_TestIsolationTest.cpp`**

| 测试名 | 需求编号.验收点 | 类型 | 数据集 | 预期结果（一句话） | 本轮结果 |
|---|---|---|---|---|---|
| `Unit_TST_02.T03_TestDataSandboxRejectsEscapesAndAbsolutePaths` | TST-02.AC1 | I | — | Test data sandbox rejects escapes and absolute paths | PASS |
| `Unit_TST_02.T04_SuiteNamesCarryLayerPrefix` | TST-02.AC1 | I | — | Suite names carry layer prefix | PASS |

**`tests/unit/TST_07_TestDataManifestTest.cpp`**

| 测试名 | 需求编号.验收点 | 类型 | 数据集 | 预期结果（一句话） | 本轮结果 |
|---|---|---|---|---|---|
| `Unit_TST_07.T01_StartupManifestVerificationPasses` | TST-07.AC1 | I | — | Startup manifest verification passes | PASS |
| `Unit_TST_07.T02_ManifestListsEveryDataFile` | TST-07.AC1 | I | — | Manifest lists every data file | FAIL |
| `Unit_TST_07.T03_EachManifestDigestMatchesContent` | TST-07.AC1 | I | — | Each manifest digest matches content | FAIL |
| `Unit_TST_07.T04_TamperedCopyIsDetected` | TST-07.AC1 | I | TD-PF-01 | Tampered copy is detected | FAIL |
| `Unit_TST_07.T05_TestDataContainsOnlyPlaceholderAccounts` | TST-07.AC1 | I | — | Test data contains only placeholder accounts | PASS |
| `Unit_TST_07.T06_EveryDatasetDirectoryHasReadme` | TST-07.AC1 | I | — | Every dataset directory has readme | PASS |

**`tests/unit/TST_08_FakeBrokerScriptTest.cpp`**

| 测试名 | 需求编号.验收点 | 类型 | 数据集 | 预期结果（一句话） | 本轮结果 |
|---|---|---|---|---|---|
| `Unit_TST_08.T01_ParseTdIb01ScriptAndMeta` | TST-08.AC1 | I | TD-IB-01 | Parse td ib01 script and meta | FAIL |
| `Unit_TST_08.T02_ParseRejectsMalformedScripts` | TST-08.AC1 | I | — | Parse rejects malformed scripts | FAIL |
| `Unit_TST_08.T03_KnownCallbackNames` | TST-08.AC1 | I | — | Known callback names | PASS |
| `Unit_TST_08.T04_ReplayTdIb01DeliversCallbacksAtScriptedTimes` | TST-08.AC1 | I | TD-IB-01 | Replay td ib01 delivers callbacks at scripted times | FAIL |
| `Unit_TST_08.T05_ReplayTdIb01ReachesExpectedFinalOrderState` | TST-08.AC1 / §4.4#1,#4,#5,#10 | I | TD-IB-01 | Replay td ib01 reaches expected final order state | FAIL |
| `Unit_TST_08.T06_InjectDuplicateExecution` | TST-08.AC1,TST-09.AC1 | I | TD-IB-01 | Inject duplicate execution | FAIL |
| `Unit_TST_08.T07_InjectReorderOfNextTwoCallbacks` | TST-08.AC1,TST-09.AC1 | I | TD-IB-01 | Inject reorder of next two callbacks | FAIL |
| `Unit_TST_08.T08_InjectErrorCodeBeforeNextCallback` | TST-08.AC1,TST-09.AC1 | I | TD-IB-01 | Inject error code before next callback | FAIL |
| `Unit_TST_08.T09_InjectDelayBeforeNextCallback` | TST-08.AC1,TST-09.AC1 | I | TD-IB-01 | Inject delay before next callback | FAIL |
| `Unit_TST_08.T10_InjectDisconnectAfterPlaceOrder` | TST-08.AC1,TST-09.AC1 | I | — | Inject disconnect after place order | FAIL |
| `Unit_TST_08.T11_FailNextConnectReturnsIoErrorAndError502` | TST-08.AC1 | I | — | Fail next connect returns io error and error502 | FAIL |
| `Unit_TST_08.T12_RequestsAreRecorded` | TST-08.AC1 | I | — | Requests are recorded | FAIL |

**`tests/unit/TST_09_FaultRegistryTest.cpp`**

| 测试名 | 需求编号.验收点 | 类型 | 数据集 | 预期结果（一句话） | 本轮结果 |
|---|---|---|---|---|---|
| `Unit_TST_09.T01_EnableDisableClearByName` | TST-09.AC1 | I | — | Enable disable clear by name | FAIL |
| `Unit_TST_09.T02_HitConsumesRemainingHits` | TST-09.AC1 | I | — | Hit consumes remaining hits | FAIL |
| `Unit_TST_09.T03_NegativeRemainingHitsMeansAlways` | TST-09.AC1 | I | — | Negative remaining hits means always | FAIL |
| `Unit_TST_09.T04_DisabledPointNeverHits` | TST-09.AC1 | I | — | Disabled point never hits | PASS |
| `Unit_TST_09.T05_RegisteredNamesAreUniqueAndDotted` | TST-09.AC1 | I | — | Registered names are unique and dotted | PASS |
| `Unit_TST_09.T06_StorageWriteFailureLeavesContentUnchanged` | TST-09.AC1 | I | — | Storage write failure leaves content unchanged | FAIL |
| `Unit_TST_09.T07_StorageIntegrityAndLockFaults` | TST-09.AC1 | I | — | Storage integrity and lock faults | FAIL |
| `Unit_TST_09.T08_NotifierAndJournalFaults` | TST-09.AC1 | I | — | Notifier and journal faults | FAIL |


## 2. EX 场景覆盖（§6.5 阶段 = P0，共 19 个）

| EX | 测试数 | 测试 |
|---|---|---|
| EX-TM-01 | 12 | `Unit_ARC_03.T01`, `Unit_ARC_03.T02`, `Unit_ARC_03.T03`, `Unit_ARC_03.T14`, `Unit_ARC_03.T15`, `Unit_ARC_03.T16`, `Unit_ARC_03.T17`, `Unit_ARC_03.T18`, `Unit_ARC_03.T19`, `Unit_ARC_03.T06`, `Unit_ARC_03.T07`, `Unit_ARC_03.T11` |
| EX-TM-03 | 9 | `Unit_ARC_03.T06`, `Unit_ARC_03.T07`, `Unit_ARC_03.T08`, `Unit_ARC_03.T09`, `Unit_PF_06.T17`, `Unit_PF_06.T18`, `Unit_PF_06.T19`, `Unit_PF_06.T09`, `Unit_PF_06.T12` |
| EX-PF-01 | 3 | `Unit_PF_07.T01`, `Unit_PF_07.T02`, `Unit_PF_10.T12` |
| EX-PF-02 | 3 | `Unit_PF_07.T03`, `Unit_PF_07.T04`（SKIP）, `Unit_PF_10.T13`（SKIP） |
| EX-PF-03 | 1 | `Unit_PF_06.T06` |
| EX-PF-04 | 1 | `Unit_PF_06.T07` |
| EX-PF-05 | 3 | `Unit_PF_20.T19`, `Unit_PF_20.T02`, `Unit_PF_20.T03` |
| EX-PF-06 | 2 | `Unit_PF_10.T07`, `Unit_PF_10.T17` |
| EX-PF-07 | 3 | `Unit_PF_10.T08`, `Unit_PF_20.T15`（SKIP）, `Unit_PF_20.T16` |
| EX-PF-08 | 3 | `Unit_PF_08.T01`, `Unit_PF_08.T02`, `Unit_PF_08.T06` |
| EX-PF-13 | 4 | `Unit_PF_10.T02`, `Unit_PF_10.T03`, `Unit_PF_10.T04`, `Unit_PF_10.T05` |
| EX-PF-15 | 3 | `Unit_ARC_05.T12`, `Unit_PF_08.T08`, `Unit_PF_10.T10` |
| EX-AD-01 | 1 | `Int_ARC_08.T01` |
| EX-AD-03 | 4 | `Unit_ARC_08.T01`, `Unit_ARC_08.T02`, `Unit_ARC_08.T04`, `Unit_ARC_08.T06` |
| EX-AD-12 | 4 | `Int_ARC_04.T02`, `Unit_ARC_04.T01`, `Unit_ARC_04.T03`, `Unit_ARC_04.T04` |
| EX-NM-01 | 6 | `Unit_ARC_05.T16`, `Unit_ARC_05.T20`, `Unit_ARC_05.T13`, `Unit_ARC_05.T14`, `Unit_ARC_05.T15`, `Unit_PF_20.T25` |
| EX-NM-02 | 4 | `Unit_ARC_05.T01`, `Unit_ARC_05.T02`, `Unit_ARC_05.T04`, `Unit_ARC_05.T08` |
| EX-NM-03 | 1 | `Unit_PF_03.T01` |
| EX-NM-04 | 3 | `Unit_PF_03.T02`, `Unit_PF_10.T09`, `Unit_PF_20.T22` |

19 / 19 个 P0 EX 场景均有测试；EX-PF-02、EX-PF-07 各有 1 个 SKIP（IR-03、C-01），但都另有可运行的测试覆盖同一场景。

## 3. §4.4 订单状态转换表逐行覆盖（29 行）

| 行 | 测试数 | 测试（`Unit_OMS_02.Tnn` 对应第 nn 行，断言 `tableRow == nn`） |
|---|---|---|
| 1 | 3 | `Fault_TST_09.T01`, `Unit_OMS_02.T01`, `Unit_TST_08.T05` |
| 2 | 1 | `Unit_OMS_02.T02` |
| 3 | 1 | `Unit_OMS_02.T03` |
| 4 | 1 | `Unit_OMS_02.T04` |
| 5 | 1 | `Unit_OMS_02.T05` |
| 6 | 2 | `Fault_TST_09.T01`, `Unit_OMS_02.T06` |
| 7 | 1 | `Unit_OMS_02.T07` |
| 8 | 1 | `Unit_OMS_02.T08` |
| 9 | 1 | `Unit_OMS_02.T09` |
| 10 | 1 | `Unit_OMS_02.T10` |
| 11 | 2 | `Fault_TST_09.T02`, `Unit_OMS_02.T11` |
| 12 | 1 | `Unit_OMS_02.T12` |
| 13 | 1 | `Unit_OMS_02.T13` |
| 14 | 1 | `Unit_OMS_02.T14` |
| 15 | 1 | `Unit_OMS_02.T15` |
| 16 | 2 | `Fault_TST_09.T02`, `Unit_OMS_02.T16` |
| 17 | 1 | `Unit_OMS_02.T17` |
| 18 | 1 | `Unit_OMS_02.T18` |
| 19 | 1 | `Unit_OMS_02.T19` |
| 20 | 1 | `Unit_OMS_02.T20` |
| 21 | 1 | `Unit_OMS_02.T21` |
| 22 | 1 | `Unit_OMS_02.T22` |
| 23 | 1 | `Unit_OMS_02.T23` |
| 24 | 1 | `Unit_OMS_02.T24` |
| 25 | 1 | `Unit_OMS_02.T25` |
| 26 | 1 | `Unit_OMS_02.T26` |
| 27 | 1 | `Unit_OMS_02.T27` |
| 28 | 1 | `Unit_OMS_02.T28` |
| 29 | 1 | `Unit_OMS_02.T29` |

29 / 29 行。Q-19 表外组合：`Unit_OMS_02.T30`（Unknown 收到部分成交）、`T31`（Unknown 收到全部成交 → Filled）、`T32`（Created 收到成交）、`T33`（券商主动撤单）、`T34`（PreCancelled 撤单被拒 → 第 15 行）、`T35`（Unknown 收到状态 → 第 7 行）、`T36`（其他表外组合 → 非法、行号 0）；输入校验 `T37`；状态集合 `T00`。

### 3.1 追溯汇总（`trace.py --phase P0`，本轮）

| 需求 | 验收点数（trace.py 口径） | 已覆盖 | 测试数 | 通过数 |
|---|---|---|---|---|
| ACC-03 | 2 | 1 | 4 | 1 |
| ARC-01 | 3 | 0 | 0 | 0 |
| ARC-02 | 2 | 1 | 18 | 0 |
| ARC-03 | 4 | 3 | 24 | 0 |
| ARC-04 | 3 | 2 | 9 | 0 |
| ARC-05 | 3 | 3 | 27 | 3 |
| ARC-06 | 2 | 2 | 10 | 1 |
| ARC-07 | 3 | 3 | 49 | 4 |
| ARC-08 | 3 | 3 | 14 | 0 |
| CON-04 | 2 | 2 | 21 | 0 |
| CON-08 | 2 | 2 | 5 | 1 |
| NFR-01 | 2 | 0 | 0 | 0 |
| NFR-04 | 2 | 1 | 12 | 1 |
| NFR-07 | 1 | 0 | 0 | 0 |
| NFR-08 | 2 | 0 | 3 | 0 |
| PF-03 | 3 | 3 | 9 | 0 |
| PF-04 | 4 | 4 | 7 | 0 |
| PF-05 | 3 | 3 | 12 | 0 |
| PF-06 | 5 | 5 | 29 | 0 |
| PF-07 | 2 | 2 | 12 | 0 |
| PF-08 | 4 | 4 | 24 | 0 |
| PF-10 | 3 | 3 | 38 | 0 |
| PF-20 | 1 | 8 | 26 | 0 |
| RSK-06 | 1 | 1 | 4 | 2 |
| TST-01 | 1 | 0 | 0 | 0 |
| TST-02 | 1 | 1 | 4 | 4 |
| TST-05 | 1 | 0 | 0 | 0 |
| TST-07 | 1 | 1 | 7 | 3 |
| TST-08 | 1 | 1 | 14 | 1 |
| TST-09 | 1 | 1 | 17 | 2 |

## 4. 接口变更请求（未改 src/；相关测试用 SKIP 或部分断言保留完整代码）

| 编号 | 头文件 | 要加什么 | 为什么 / 依据 | 受影响测试 |
|---|---|---|---|---|
| IR-01 | `domain/rebalance/RebalancePlanner.h`（或新文件）、`domain/config/TradingConfig.h`、`ConfigCodec.cpp` 键表 | `FixedFeeEstimator : IFeeEstimator`（构造参数：每股费率 Price、每单最低 Money、成交额上限 Ratio）；`TradingConfig::fees { perShare = 0.005, minPerOrder = 1.00, maxPctOfValue = 1% }`；`ConfigFields()` 增加 `fees.per_share`="0.005"、`fees.min_per_order`="1"、`fees.max_pct_of_value`="1"（均运行中可改） | 06-p0-clarifications Q-18（真实费率模型单独做单元测试） | `Unit_PF_10.T31`（SKIP，算例表在注释中）；`Unit_ARC_07.T49`（可编译，当前红） |
| IR-02 | `domain/rebalance/TriggerSuppressor.h` | `Status OnEmptyPlan(const std::vector<SuppressionKey>& keys, const std::vector<Ratio>& magnitudes, TimestampUtc at)`：各键按 §4.3 第 2 条进入冷却，基准 = 本次命中值 | Q-16b（需求变更）、Q-16b "给 Agent3"第 4 条 | `Unit_PF_20.T14`（SKIP）；监控层等价行为 `Unit_PF_20.T17` 不依赖该接口、已可运行 |
| IR-03 | `domain/portfolio/Position.h`（或 `Valuation.h` 的 `PortfolioSnapshot`） | 表示"盘中日内买卖产生、收盘结算前的现金差额"的字段（建议 `Money InstrumentPosition::intradayUnsettledCash`），`ValuePortfolio` 计算自由现金时从账户现金中扣除、且不计入任何类别；并写明 `ApplySellFill(Layer::Intraday)` 的所得是进入该字段还是 `intradayCash`（§4.1 定义 Intraday 层现金 = "收盘结算后的日内盈亏"） | PF-07"盘中日内买卖产生的现金差额不参与触发"、EX-PF-02"现金差额不计入"；当前快照只有账户现金，无法区分 | `Unit_PF_07.T04`、`Unit_PF_10.T13`（SKIP）；数据 TD-PF-13 已就绪（`positions[].intraday_unsettled_cash`）；不依赖该字段的部分 `Unit_PF_07.T03` 已可运行 |
| IR-04 | `domain/broker/IbErrorCodes.h` | `IbErrorCategory` 增加 `CancelReject`、`OrderWarning`；`IbErrorAction` 增加 `OrderInactiveAndAlert`（201/203/110）、`UseLatestBrokerStatusLogOnly`（161/10148/10147）、`WarnFlagAndAlert`（399/2102/2109/2137） | Q-20 表的"类别 / 动作"列在现有枚举中没有对应值 | `Unit_ARC_07.T18..T27`：现在只断言"已登记、不是表外码"（以及 201/203/110 的类别 OrderReject），精确断言在注释中 |
| IR-05（可选） | `tests/support/TestData.h` | 纯函数 `Status VerifyManifestText(std::string_view manifest, const std::function<Result<std::string>(std::string_view)>& reader)`，`VerifyTestDataManifest` 调用它 | TST-07"篡改后校验失败"可直接用内存中的篡改副本验证校验器本身（p0-worklist §2.4 TST-07 已提出） | `Unit_TST_07.T04` 目前用"篡改副本的摘要 ≠ 清单"作代理验证 |
| IR-06（确认） | `domain/portfolio/Position.h` | `StopPriceFromAnchor` 若按 Q-08 增加最小价位参数，请保持"缺省 = 按规则推断（≥ 1 美元 0.01、< 1 美元 0.0001）"；测试按现有签名 + 推断规则书写 | Q-08 第 4 条"需为其增加最小价位参数或按上述规则推断" | `Unit_PF_08.T01、T06` |
| IR-07（流程） | （数据）`src/core/domain/calendar/data/nyse-calendar.csv` | 正式内置日历交付后，复制一份到 `testdata/`（作为新数据集版本并登记 MANIFEST），以便测试把它与 TD-CAL-01 v2 逐日核对；测试不能直接读 src/（TST-02③） | ARC-03"两份独立来源互相校验" | 届时新增 `Unit_ARC_03` 核对测试；目前用 TD-CAL-01 的例外日文件作为输入 |

另请 Agent3 / Agent5 处理的脚本项（不改头文件）：`scripts/trace.py` 需 ① 认按验收点推迟的阶段写法（ARC-03 ④、ARC-04 ③、NFR-04 ②，Q-29）；
② 支持把脚本 / 人工类验收结果（§6 表）作为输入并入追溯表，否则这些验收点在 `--phase P0` 下永远是"缺口"。

## 5. 待澄清（写测试时发现、无法唯一确定预期值的地方）

| 编号 | 问题 | 涉及 | 测试中的处理 |
|---|---|---|---|
| C-01 | **EX-PF-07 与 PF-06② 口径矛盾**：三类 40,000/30,000/30,000 → 44,000/33,000/33,000，盈亏 4,000；PF-06② 阈值 = "该类**当前**市值 × Y%" = 44,000 × 10% = 4,400，4,000 < 4,400 → **不触发**，与 EX-PF-07"盈亏触发器触发"不符（Q-16b 算例也假定会触发）。是改 EX 数字（如同涨 12%），还是阈值按基准市值？ | PF-06②、PF-20 第 4 条、EX-PF-07、TD-PF-08 | `Unit_PF_20.T15`（原数字）SKIP；`Unit_PF_20.T16` 用"同涨 12%"变体验证规则 4（按现有字面口径会触发） |
| C-02 | §4.4 表外例外的**命中行号**：Q-19 第 1 条（Created / Unknown 等状态收到新成交：记账 + 告警）和第 2 条（工作状态收到非收盘 Cancelled：转 Cancelled + 告警，"动作同第 13 行"）应返回 `tableRow` = 0、13 还是其他？另：第 17 行"任一非终态"字面包含 Created 与 Unknown，但 Q-19 第 4、5 条把 Unknown 收到状态归第 7 行、Created 收到 orderStatus 判为非法——Created / Unknown 收到 ApiCancelled 按哪一行？ | OMS-02、§4.4、Q-19 | `Unit_OMS_02.T30..T33` 只断言状态、legal 与动作，不断言行号；`T17` 不含 Created / Unknown |
| C-03 | 规范化账本导出中 `source` 列的文本：`OrderSource` 没有 `ToString`，是写来源码字符（`R`）还是英文名（`Rebalance`）？ | NFR-04、Ledger.h 文件头 | `Unit_NFR_04.T03` 不比较该列，其余列逐字比较 |
| C-04 | `TradingConfig::mode` 与 `TradingConfig::connection.mode` 重复：`ParseConfig` 是否同步写两处？`StartupSequence` / `CheckPreConnect` 以哪个为准？ | ARC-06、CON-04、ConfigCodec | `Unit_CON_04` 用 `TradingConfig::mode` 覆盖 `connection.mode`；`Int_ARC_08` 两处设为相同 |
| C-05 | §4.3 第 3 条边界：恰好"收盘 − 30 分钟"（15:30:00 ET）成立的触发是否推迟？ | PF-20 第 3 条 | 测试避开边界（15:29 发出、15:35 推迟） |
| C-06 | §4.5 d 推算口径：开盘后启动、无前一日快照、但有券商当前持仓与当日成交时，Intraday 额度如何由"当前总持股 − 当日成交"推出（当前总持股不区分层）？ | PF-07、§4.5 d、EX-AD-11（P4） | P0 只测锁定 / 无数据 / 有快照三种明确情形（`Unit_PF_07.T05、T06`） |
| C-07 | `ts::SpecVersion()` 返回 "1.2.1"（Agent3 冒烟测试也断言 "1.2.1"），而规格书已为 v1.2.2（Q 变更）。是否更新？ | TST-02、BuildInfo | 未改 Agent3 的冒烟测试 |
| C-08 | PF-20 验收点编号：规格书 PF-20 行没有 ①②③，`trace.py` 只算 1 个验收点。本轮约定 `PF-20.ACn` = §4.3 第 n 条，请 Agent1 认可或给出编号规则 | §9 第 3 条、PF-20 | 已按约定标注（PF-20.AC1..AC8） |

另：测试对 Fake"行为约定"做了以下解读，请 Agent3 实现 Fake 时确认（若不同请告知，我改测试）：
FakeBroker 的默认握手与 `t_ms = 0` 的脚本步在下一次 `AdvanceBy(0)` 时发出；`kBrokerDuplicateExec` 把下一条 execDetails 连发两次；`kBrokerReorderNext` 交换脚本中接下来两条回调；
`kBrokerInjectError` 在下一条回调前插入 `error(errorCode)`；`kBrokerDelayNext` 把下一条回调推迟 `delay`；`kBrokerDropAck` / `kBrokerDropCancelAck` 丢弃 placeOrder / cancelOrder 之后的 orderStatus；
`FailNextConnect` 的 `error(502)` 在 `AdvanceBy(0)` 时送达；`FakeStorage` 在 `kStorageLocked` 下写入返回 IoError；`FakeClock::MonotonicNanos()` = 虚拟毫秒 × 10⁶；
`FakeFeeEstimator::Estimate` = 每单金额 + 每股金额 × 股数；`FakeTradingCalendar::FirstDate/LastDate` = 已设定的最早 / 最晚日期。

## 6. 脚本 / 人工类验收点（不在 GoogleTest 中；本轮实际执行结果）

| 验收点 | 方式 | 本轮结果 |
|---|---|---|
| ARC-01.AC1 | `cmake --preset linux-gcc-debug && cmake --build --preset linux-gcc-debug` | PASS（Linux）；msbuild / VS 2026 待 Windows |
| ARC-01.AC2 | `scripts/static_checks.py includes` | PASS（TradingApp 部分待 Qt） |
| ARC-01.AC3 | 同上（启发式） | 待 Qt（src/app 无源码） |
| ARC-02.AC2 | `cmake --preset linux-clang-coverage && cmake --build --preset linux-clang-coverage` | PASS（clang 18；含全部 367 个测试） |
| ACC-03.AC2 | `scripts/static_checks.py keywords` | PASS（新增测试与数据未引入关键字） |
| NFR-07.AC1 | `scripts/static_checks.py licenses` | PASS |
| NFR-08.AC1 | `scripts/static_checks.py no-sleep` | PASS（新增测试无真实睡眠 / 真实时钟） |
| NFR-08.AC2 | 人工（Windows 参考机） | 待 Windows |
| NFR-01.AC1 / AC2 | 人工冒烟 / 依赖锁定检查 | 待 Windows / 待脚本 |
| TST-01 | `scripts/coverage.sh` | 本轮未运行（空实现阶段覆盖率无意义）；实现后由 Agent3 / Agent5 运行 |
| TST-05 | 代码评审 | 流程项 |
| ARC-03.AC4 / ARC-04.AC3 / NFR-04.AC2 | 推迟到 P1a / P3a / P2（Q-29） | 不在 P0 |
| TST-07（账户号） | `scripts/static_checks.py accounts` | PASS（另有 `Unit_TST_07.T05` 同口径检查） |

`static_checks.py all` 退出码 0（includes / keywords / no-sleep / forbidden-calls / licenses / accounts / stubs 全部 PASS）。

## 7. SKIP 列表

| 测试 | 原因 |
|---|---|
| `Unit_PF_07.T04_IntradayUnsettledCashExcludedFromAllClasses` | IR-03 |
| `Unit_PF_10.T13_TdPf13IntradaySoldPlanEmpty` | IR-03 |
| `Unit_PF_10.T31_FixedFeeEstimatorMatchesQ18Table` | IR-01 |
| `Unit_PF_20.T14_EmptyPlanEntersCooldownPerQ16b` | IR-02（监控层等价行为由 T17 覆盖） |
| `Unit_PF_20.T15_ExPf07ThreeClassesUp10PercentExactNumbers` | C-01（规则 4 由 T16 覆盖） |

## 8. 测试数据（本轮新增 / 补全，MANIFEST 已生成：53 个文件）

| 数据集 | 内容 | 复核 |
|---|---|---|
| TD-CAL-01 v2 | `td-cal-01.v2.csv`（2020–2027 逐日 2,922 行）+ `nyse-exceptions-2020-2027.v1.csv`（测试输入，93 个例外日）+ 生成脚本（规则推算与 NYSE 公告两源核对） | 待第二人复核 |
| TD-BAR-01 v2 | 3 标的 × 5 交易日 × 390 根（5,850 行），含跳空 / 恰好触及限价 / 穿过 1 个价位 / 均线交叉 / < 1 美元标的；5 分钟与日线期望合成；生成脚本 | — |
| TD-PF | 16 个样本（见 `testdata/TD-PF/README.md`），每个含 `calculation` 手算摘要，`reviewed_by = "Agent4"`；修复轮新增 TD-PF-17..21（§10） | 01..16：Agent5 已复核一致；17..21：待第二人复核（记录见 `testdata/TD-PF/REVIEW.md`） |
| TD-CFG-01 | 新增 15 个配置样本 + ACC-03 关键字 / 样本键表 | — |
| TD-IB | 新增 TD-IB-28（nextValidId 小于本地最大值 + 重连） | — |

需复核标记（§9 第 6 条，受需求变更影响）：`Unit_PF_03.*`、`Unit_PF_10.T09`（Q-03）；`Unit_PF_08.T01..T06`（Q-08）；`Unit_PF_20.T14..T17`（Q-16b）；`Unit_ARC_07.T34`（Q-31）；全部测试命名（Q-01）。

## 9. 运行方法

```bash
cmake --preset linux-gcc-debug && cmake --build --preset linux-gcc-debug
ctest --test-dir build/linux-gcc-debug -L unit --output-on-failure      # 每层一条：-L unit / int / fault
build/linux-gcc-debug/tests/TradingTests --gtest_output=xml:build/linux-gcc-debug/test-results/all.xml
python3 scripts/trace.py build/linux-gcc-debug/test-results/all.xml --spec ../03-requirements-spec-v1.2.md --phase P0 --out build/trace
python3 scripts/make_manifest.py            # 修改 testdata 后重新生成清单（--check 只校验）
```

## 10. P0 修复轮新增 / 修改的测试（Agent4，2026-11-29，依据 07-p0-fix-round-decisions §2.3 / §7）

本轮只改 `tests/`、`testdata/` 与本文件；没有接口变更。新增 22 个测试、修改 4 个；新增样本 TD-PF-17..21（`reviewed_by = "Agent4"`，待 Agent5 第二人复核，见 `testdata/TD-PF/REVIEW.md`）。

### 10.1 任务 → 测试 → 杀死的变异

| 任务 | 测试 | 要点（预期值来源） | 杀死的变异 |
|---|---|---|---|
| A4-01 | `Unit_PF_10.T32_TdPf17MultiRoundNegativeDeductionRoundsOnce` | TD-PF-17 全字段 + Z / W final 8,250.0000、各 100 股（07 §1.4 算例 A） | M:PF10-10（新实现下的 3 种定义，见 10.2） |
| A4-02 | `Unit_PF_10.T33_TwoNegativesInOneRoundOnlySurvivorAbsorbs` | 07 §1.4 算例 B：Z final 2,000.0000，X / Y 为 0 | M:PF10-10c |
| A4-03 | `Unit_PF_10.T34_TdPf18FeeTurnsZeroGapIntoCashInsufficient` | TD-PF-18：缺口 1 → CASH_INSUFFICIENT；CASH 计划后 499 | M:PF10-09 |
| A4-04 | `Unit_PF_10.T35_TdPf19CashGapExactlyZeroIsNotInsufficient` | TD-PF-19：缺口 0 → 不标；CASH 计划后 500 | M:PF10-07 |
| A4-05 | `Unit_PF_10.T36_TdPf20DeviationExactly1ppBorrowsOtherClassReasons`；`Unit_PF_10.T18`（加入 TD-PF-20） | C 偏离 1.000000pp、成员无原因 → {INTEGER_SHARES} | M:PF10-12 |
| A4-06 | `Unit_PF_10.T38_FrozenSymbolWithPositiveWeightIsNeverBought` | 冻结标的权重 0.5、低于目标 → 无买单、FROZEN_SYMBOL；同类未冻结标的照常买 200 股 | M:PF10-14 |
| A4-07 | `Unit_PF_05.T11_CashRaiseLargerThanOtherMemberTargetDeductsToZeroOnly` | TLT 0.0000、CASH 500.0000、说明含 100.0000 | M:PF10-19 |
| A4-08 | `Unit_PF_10.T37_TdPf21AllClassesDownPlanEmpty` | TD-PF-21：同跌 10%、空计划 | —（D-11 数据集补全） |
| A4-09 | `Unit_PF_20.T26_DecideAtExactNextOpenEmitsOneSecondEarlierStillCoolsDown` | 3/10 13:30:00 UTC → Emit；13:29:59 → SuppressedCooldown | M:PF20-03 |
| A4-10 | `Unit_PF_20.T27_NewEventClearsOldCooldownEvenIfApproved` | 否决 → 7.3 新事件 → 同意 → 5.5 → Emit | M:PF20-10 |
| A4-11 | `Unit_PF_20.T28_CooldownEndUsesTradingDayKeyAt0400Eastern` | 3/11 01:00 ET 否决 → 3/11 13:30 UTC 解除 | M:PF20-14 |
| A4-12 | `Unit_PF_20.T03`（改"方向反转"一行） | 触发器从 Actual 0.328 / 目标 0.400 算出命中 magnitude 72,000 → Emit | —（D-10①） |
| A4-13 | `Unit_PF_08.T15_AnchorWeightsCorePlusSwingShares` | 07 §2.4：233.3333 / 221.67、208.3333、233.2226 / 221.57 | M:PF08-01 |
| A4-14 | `Unit_PF_07.T11_MarketClosedMakesEveryClassNonEvaluableIncludingCashOnlyClass` | 休市三类 false（C 只含 CASH）；开市对照组三类 true | M:PF07-06 |
| A4-15 | `Unit_OMS_02.T38_Row11_CancelRequestedOutsidePreSubmittedOrSubmittedIsIllegal` | PendingSubmit / ApiPending + 撤单 → legal = false、row 0、状态不变 | M:OMS-15 |
| A4-16 | `Unit_OMS_02.T39_Row18_OrderStatusInactiveMarksPlanItemFailed` | 6 个起始状态 × 买 / 卖：MarkPlanItemFailed + Alert；仅卖单 RestoreProtectiveQty | M:OMS-18 |
| A4-17 | `Unit_OMS_02.T40_PendingCancelCancelledAtCloseIsRow13NotRow22` | PendingCancel / PreCancelled + Cancelled + atSessionClose → 第 13 行、RestoreProtectiveQty | M:OMS-01 |
| A4-18 | `Unit_CON_04.T11_ManagedAccountsListedButPrefixMismatchingModeIsRejected` | Live + DU 已列出 → 拒绝；Paper + U 已列出 → 拒绝 | M:CON-04 |
| A4-19 | `Unit_CON_04.T12_PreConnectReplaySkipsAccountAndPortChecks` | Replay、账户空、7496 → OK | M:CON-08 |
| A4-20 | `Unit_CON_04.T13_PaperPrefixIsExactlyDuNotJustD` | Paper + D… → 拒绝；Live + D… → 通过 | M:CON-09 |
| A4-21 | `Unit_ARC_05.T97` / `T98` / `T99`（复核结论写在 `ARC_05_SupplementTest.cpp` 注释） | 两积相加后取整的可移植路径；公共接口 vs 独立 __int128 模型（含商溢出抛异常、除数 0）；不依赖 __int128 的 219 行预期表（MSVC 上也运行） | —（#10 需复核） |
| A4-22 | `Unit_TST_02.T01`（改） | `SpecVersion() == "1.2.4"` | — |
| A4-23 | `Unit_TST_07.T02`（改：清单不含 REVIEW.md）；`testdata/TD-PF/REVIEW.md`、README、MANIFEST | 复核记录方式（D-12④） | — |

账户号按 TST-07 占位约定书写（DU0000001 / U0000001 / D0000001），与 07 原文的数字部分不同、规则相同。

### 10.2 变异验证（Agent4 在 /tmp 副本中实测；正式复验由 Agent5 做，07 §4.2 L4）

方法同验收报告 §5.2：`/tmp/a4-mut`（工作目录副本，含 Agent3 已落地的 A3-01 / A3-02）→ 逐个应用 `scripts/verification/mutants.py` 的原文变异 → 增量构建（gcc Debug，关 `-Werror`）→ 跑全部测试 → 还原。
17 个存活变异全部被杀死；M:PF10-10 的原文在新实现中不存在，按 07 §2.3"Z_k 成员仍留在 A_k 中"给出 3 个定义：
a. 后几轮变负的成员不退出承担集合（S = A₀）；b. 后几轮被取 0 的成员仍计入 W_k；c. 全部被取 0 的成员（含 Z₀）仍计入 W_k——三者都被杀死（a、b 由 T32，c 由 T07 / T17 / T32 / T33）。

### 10.3 样本与 07 数字的差异（待 Agent1 确认）

TD-PF-18 / 19：07 A4-03 的"NVDA 100 股 @500、NAV 100,495"按 §4.6 现金缓冲 = max(500, 0.5% × 100,495) = 502.4750，使"缺口恰好 0"不成立；
样本把 NVDA 价格改为 495.05（NAV = 100,000、缓冲 500），07 的其余关键数字全部保持（详见两个样本的 `calculation` 第 2 条）。
