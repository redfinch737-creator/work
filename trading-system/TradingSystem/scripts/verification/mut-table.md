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

PF-10 21 15 6 0
PF-06 14 13 1 1
PF-20 14 11 3 0
PF-07 9 8 1 0
PF-08 13 11 2 1
OMS-02 22 19 3 0
ARC-05 11 11 0 0
CON-04 11 8 3 0
