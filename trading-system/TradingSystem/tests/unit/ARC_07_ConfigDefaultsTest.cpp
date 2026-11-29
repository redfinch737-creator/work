/// @file ARC_07_ConfigDefaultsTest.cpp
/// @brief ARC-07②（配置管理）支撑测试：默认值逐项 = 规格书 §4.6；"运行中可改"标记 = §4.6；06-p0-clarifications Q-02（非 §4.6 项）
///        与 Q-18（手续费配置项）。p0-worklist 注明本组"不占验收点"，因此只标 req = ARC-07。

#include <gtest/gtest.h>

#include <map>
#include <string>

#include "TestData.h"
#include "TestHelpers.h"
#include "Trace.h"
#include "domain/config/ConfigCodec.h"
#include "domain/config/TradingConfig.h"

using namespace ts;
using namespace ts::testing;
using std::chrono::minutes;
using std::chrono::seconds;

namespace {

const ConfigFieldInfo* Field(std::string_view key) {
  for (const auto& f : ConfigFields()) {
    if (f.key == key) return &f;
  }
  return nullptr;
}

}  // namespace

TEST(Unit_ARC_07, T42_DefaultsEqualSection46Table) {
  Trace({.req = "ARC-07", .rule = "§4.6", .type = 'U'});
  const TradingConfig c{};
  // 再平衡 / 触发
  EXPECT_TRUE(c.rebalance.weightDeviationEnabled);
  EXPECT_EQ(c.rebalance.weightDeviationPp, Pp(5));
  EXPECT_TRUE(c.rebalance.classPnLEnabled);
  EXPECT_EQ(c.rebalance.classPnLPct, Pp(10));
  EXPECT_FALSE(c.rebalance.periodicEnabled);
  EXPECT_EQ(c.rebalance.periodicInterval, PeriodicInterval::Quarterly);
  EXPECT_EQ(c.rebalance.periodicTimeEt, (EtTimeOfDay{10, 0, 0}));
  EXPECT_EQ(c.rebalance.cooldownDeviationIncreasePp, Pp(2));
  EXPECT_EQ(c.rebalance.cooldownPnLIncreaseFractionOfY, RatioRaw(500'000));
  EXPECT_EQ(c.rebalance.noNewTriggerBeforeClose, minutes(30));
  EXPECT_EQ(c.rebalance.minTrade.floor, Usd(200));
  EXPECT_EQ(c.rebalance.minTrade.pctOfNav, RatioRaw(2'000));
  EXPECT_EQ(c.rebalance.cashBuffer.floor, Usd(500));
  EXPECT_EQ(c.rebalance.cashBuffer.pctOfNav, RatioRaw(5'000));
  EXPECT_EQ(c.rebalance.manualTradeAskThresholdPp, Pp(1));
  EXPECT_EQ(c.rebalance.netLiqTolerance, RatioRaw(5'000));
  EXPECT_EQ(c.rebalance.unexplainedCashChange, Usd(10));
  EXPECT_EQ(c.rebalance.executionRecheckPricePct, Pp(2));
  EXPECT_EQ(c.rebalance.frozenAllocation, FrozenAllocationMode::CashPlaceholder);
  // 风控
  EXPECT_EQ(c.risk.maxOrderPctOfNav, Pp(5));
  EXPECT_EQ(c.risk.maxDailyTurnoverPctOfNav, Pp(50));
  EXPECT_EQ(c.risk.perSymbolExtraPp, Pp(2));
  EXPECT_EQ(c.risk.outsidePortfolioSymbolPct, Pp(5));
  EXPECT_EQ(c.risk.maxPriceDeviationPct, Pp(2));
  EXPECT_EQ(c.risk.staleQuoteAfter, seconds(15));
  EXPECT_EQ(c.risk.stopLossPct, Pp(5));
  EXPECT_EQ(c.risk.takeProfitTrailPct, Pp(8));
  EXPECT_EQ(c.risk.takeProfitActivationPct, Pp(10));
  EXPECT_EQ(c.risk.takeProfitAtrPeriod, 14);
  EXPECT_EQ(c.risk.takeProfitAtrMultiple, RatioRaw(3'000'000));
  EXPECT_EQ(c.risk.autoLossCircuitPct, Pp(1));
  EXPECT_EQ(c.risk.portfolioDrawdownAlertPct, Pp(3));
  EXPECT_EQ(c.risk.clockDriftWarn, seconds(2));
  EXPECT_EQ(c.risk.clockDriftPause, seconds(30));
  EXPECT_EQ(c.risk.diskFreeWarnGiB, 5);
  EXPECT_EQ(c.risk.intradayRoundTripsPerDay, 1);
  EXPECT_TRUE(c.risk.intradayLayerLocked);
  // 事件
  EXPECT_EQ(c.events.timeout, minutes(5));
  EXPECT_EQ(c.events.voidPriceChangePct, Pp(2));
  EXPECT_EQ(c.events.strategyEventValidity, minutes(30));
  EXPECT_EQ(c.events.paperGuardrail.perEventPctOfNav, Pp(25));
  EXPECT_EQ(c.events.paperGuardrail.dailyPctOfNav, Pp(50));
  EXPECT_EQ(c.events.liveGuardrail.perEventPctOfNav, Pp(5));
  EXPECT_EQ(c.events.liveGuardrail.dailyPctOfNav, Pp(20));
  EXPECT_EQ(c.events.paperDefaultMode, EventMode::TimeoutExecute);
  EXPECT_EQ(c.events.liveDefaultMode, EventMode::Manual);
  EXPECT_EQ(c.events.maxPendingEvents, 50);
  // 执行时间线
  EXPECT_EQ(c.execution.rebalanceDeadlineBeforeClose, minutes(10));
  EXPECT_EQ(c.execution.cancelAllBeforeClose, minutes(2));
  EXPECT_EQ(c.execution.intradayRebuyBeforeClose, minutes(20));
  EXPECT_EQ(c.execution.marketableLimitMinTicks, 2);
  EXPECT_EQ(c.execution.marketableLimitPct, RatioRaw(1'000));
  EXPECT_EQ(c.execution.marketableRepostAfter, seconds(60));
  EXPECT_EQ(c.execution.marketableMaxReposts, 1);
  EXPECT_EQ(c.execution.slicedLimitSegments, 4);
  EXPECT_EQ(c.execution.pendingSubmitTimeout, seconds(10));
  EXPECT_EQ(c.execution.pendingCancelTimeout, seconds(30));
  EXPECT_EQ(c.execution.unknownQueryInterval, seconds(10));
  EXPECT_EQ(c.execution.unknownQueryAttempts, 2);
  // 限速、重连
  EXPECT_EQ(c.throttle.globalMessagesPerSecond, 40);
  EXPECT_EQ(c.throttle.newOrdersPerSecond, 5);
  EXPECT_EQ(c.throttle.maxInFlightOrders, 20);
  EXPECT_EQ(c.reconnect.interval, seconds(300));
  EXPECT_EQ(c.reconnect.intervalNearCloseWithObligation, seconds(30));
  EXPECT_EQ(c.reconnect.clientIdInUseRetry, seconds(30));
  EXPECT_EQ(c.reconnect.manualLoginAlertAfterFailures, 3);
  EXPECT_EQ(c.reconnect.dailyRestartTolerance, minutes(10));  // Q-02
  // 择时、数据、日志
  EXPECT_EQ(c.timing.confidenceThreshold, RatioRaw(600'000));
  EXPECT_EQ(c.timing.maxWait, minutes(30));
  EXPECT_EQ(c.data.marketDataLines, 80);
  EXPECT_EQ(c.data.pollingInterval, seconds(60));
  EXPECT_EQ(c.data.historicalInFlight, 5);
  EXPECT_EQ(c.data.historicalMinInterval, seconds(1));
  EXPECT_EQ(c.data.historicalBackoffInitial, seconds(30));
  EXPECT_EQ(c.data.historicalBackoffMax, seconds(600));
  EXPECT_EQ(c.data.minuteLookback, MinuteBarLookback::Years);
  EXPECT_EQ(c.data.minuteLookbackYears, 2);
  EXPECT_EQ(c.data.jumpThresholdDaily, Pp(20));
  EXPECT_EQ(c.data.jumpThresholdMinute, Pp(10));
  EXPECT_EQ(c.data.synthesisTolerance.absolute, PxRaw(100));
  EXPECT_EQ(c.data.synthesisTolerance.relative, RatioRaw(1'000));
  EXPECT_EQ(c.logging.journalBatchFlushInterval, std::chrono::milliseconds(200));
  EXPECT_EQ(c.logging.journalBatchFlushCount, 100);
  EXPECT_EQ(c.logging.backupRetentionDays, 30);
  EXPECT_EQ(c.logging.logRetentionDays, 90);
  // 模式与连接（ARC-06、ARC-08②、Q-02）
  EXPECT_EQ(c.mode, RunMode::Paper);
  EXPECT_EQ(c.connection.clientId, 7);
  EXPECT_EQ(c.connection.port, 7497);
  EXPECT_EQ(c.connection.host, "127.0.0.1");
  EXPECT_TRUE(c.connection.accountId.empty());
  EXPECT_TRUE(c.autoTradingOnStartPaper);
  EXPECT_FALSE(c.autoTradingOnStartLive);
  EXPECT_EQ(eastern::kTradingDayBoundary, (EtTimeOfDay{4, 0, 0}));
}

TEST(Unit_ARC_07, T43_RuntimeModifiableFlagsEqualSection46) {
  Trace({.req = "ARC-07", .rule = "§4.6", .type = 'U'});
  const std::map<std::string, bool> expected = {
      {"rebalance.weight_deviation_pp", true}, {"rebalance.class_pnl_pct", true}, {"rebalance.periodic_enabled", true},
      {"rebalance.periodic_interval", true}, {"rebalance.periodic_time_et", true}, {"rebalance.cooldown_deviation_increase_pp", true},
      {"rebalance.no_new_trigger_before_close_min", true}, {"rebalance.min_trade_floor", true}, {"rebalance.min_trade_nav_pct", true},
      {"rebalance.cash_buffer_floor", true}, {"rebalance.cash_buffer_nav_pct", true}, {"rebalance.manual_trade_ask_threshold_pp", true},
      {"rebalance.net_liq_tolerance_pct", true}, {"rebalance.unexplained_cash_change", true}, {"rebalance.execution_recheck_price_pct", true},
      {"risk.max_order_nav_pct", true}, {"risk.max_daily_turnover_nav_pct", true}, {"risk.per_symbol_extra_pp", true},
      {"risk.outside_portfolio_symbol_pct", true}, {"risk.max_price_deviation_pct", true}, {"risk.stale_quote_sec", true},
      {"risk.stop_loss_pct", true}, {"risk.take_profit_trail_pct", true}, {"risk.take_profit_activation_pct", true},
      {"risk.auto_loss_circuit_pct", true}, {"risk.portfolio_drawdown_alert_pct", true}, {"risk.intraday_round_trips_per_day", true},
      {"risk.disk_free_warn_gib", true}, {"risk.clock_drift_warn_sec", false}, {"risk.clock_drift_pause_sec", false},
      {"risk.intraday_layer_locked", false},  // Q-02
      {"events.timeout_min", true}, {"events.void_price_change_pct", true}, {"events.strategy_event_validity_min", true},
      {"events.paper_guardrail_event_pct", true}, {"events.live_guardrail_daily_pct", true}, {"events.paper_default_mode", true},
      {"events.live_default_mode", true}, {"events.max_pending", false},
      {"execution.rebalance_deadline_before_close_min", true}, {"execution.cancel_all_before_close_min", true},
      {"execution.intraday_rebuy_before_close_min", true}, {"execution.marketable_limit_min_ticks", true},
      {"execution.sliced_limit_segments", true}, {"execution.pending_submit_timeout_sec", false},
      {"execution.pending_cancel_timeout_sec", false},
      {"throttle.global_messages_per_second", false}, {"throttle.new_orders_per_second", false}, {"throttle.max_in_flight_orders", false},
      {"reconnect.interval_sec", false}, {"reconnect.interval_near_close_with_obligation_sec", false},
      {"reconnect.client_id_in_use_retry_sec", false}, {"reconnect.manual_login_alert_after_failures", true},
      {"timing.confidence_threshold", true}, {"timing.max_wait_min", true},
      {"data.market_data_lines", true}, {"data.polling_interval_sec", true}, {"data.historical_in_flight", true},
      {"data.minute_lookback_years", true}, {"data.jump_threshold_daily_pct", true}, {"data.synthesis_tolerance_abs", true},
      {"logging.journal_batch_flush_ms", false}, {"logging.journal_batch_flush_count", false}, {"logging.backup_retention_days", true},
      {"logging.log_retention_days", true}, {"connection.client_id", false},
  };
  for (const auto& [key, flag] : expected) {
    const auto* f = Field(key);
    ASSERT_NE(f, nullptr) << key;
    EXPECT_EQ(f->runtimeModifiable, flag) << key;
  }
}

TEST(Unit_ARC_07, T44_DefaultTextsInSchemaEqualSection46) {
  Trace({.req = "ARC-07", .rule = "§4.6", .type = 'U'});
  const std::map<std::string, std::string> expected = {
      {"schema_version", "1"}, {"mode", "paper"}, {"connection.port", "7497"}, {"connection.client_id", "7"},
      {"rebalance.weight_deviation_pp", "5"}, {"rebalance.class_pnl_pct", "10"}, {"rebalance.periodic_enabled", "false"},
      {"rebalance.periodic_interval", "quarterly"}, {"rebalance.periodic_time_et", "10:00"}, {"rebalance.min_trade_floor", "200"},
      {"rebalance.min_trade_nav_pct", "0.2"}, {"rebalance.cash_buffer_floor", "500"}, {"rebalance.cash_buffer_nav_pct", "0.5"},
      {"rebalance.net_liq_tolerance_pct", "0.5"}, {"risk.stop_loss_pct", "5"}, {"risk.stale_quote_sec", "15"},
      {"risk.intraday_layer_locked", "true"}, {"events.timeout_min", "5"}, {"events.max_pending", "50"},
      {"execution.pending_submit_timeout_sec", "10"}, {"execution.pending_cancel_timeout_sec", "30"},
      {"throttle.global_messages_per_second", "40"}, {"reconnect.interval_sec", "300"}, {"reconnect.daily_restart_tolerance_min", "10"},
      {"startup.auto_trading_paper", "true"}, {"startup.auto_trading_live", "false"}, {"data.market_data_lines", "80"},
      {"logging.log_retention_days", "90"},
  };
  for (const auto& [key, text] : expected) {
    const auto* f = Field(key);
    ASSERT_NE(f, nullptr) << key;
    EXPECT_EQ(f->defaultText, text) << key;
  }
}

TEST(Unit_ARC_07, T45_MinimalFileTakesDefaultsPerQ02) {
  Trace({.req = "ARC-07", .dataset = "TD-CFG-01", .type = 'U'});
  const auto text = ReadTestDataFile("TD-CFG-01/minimal-paper.tscfg");
  ASSERT_TRUE(text.ok());
  const auto c = ParseConfig(text.value());
  ASSERT_TRUE(c.ok()) << c.error().message;
  EXPECT_EQ(c.value().mode, RunMode::Paper);
  EXPECT_EQ(c.value().connection.port, 7497);
  EXPECT_EQ(c.value().connection.clientId, 7);
  EXPECT_TRUE(c.value().autoTradingOnStartPaper);
  EXPECT_TRUE(c.value().risk.intradayLayerLocked);
  EXPECT_EQ(c.value().rebalance.weightDeviationPp, Pp(5));
}

TEST(Unit_ARC_07, T46_SerializeParseRoundTrip) {
  Trace({.req = "ARC-07", .type = 'U'});
  TradingConfig c = DefaultTradingConfig();
  c.rebalance.weightDeviationPp = Pp(6);
  c.rebalance.minTrade.floor = UsdRaw(2'505'000);  // 250.5
  c.connection.accountId = "DU0000009";
  const std::string text = SerializeConfig(c);
  ASSERT_FALSE(text.empty());
  EXPECT_EQ(text.rfind("schema_version = 1", 0), 0u) << "首行必须是 schema_version";
  const auto back = ParseConfig(text);
  ASSERT_TRUE(back.ok()) << back.error().message;
  EXPECT_EQ(SerializeConfig(back.value()), text);
  EXPECT_EQ(back.value().rebalance.weightDeviationPp, Pp(6));
  EXPECT_EQ(back.value().rebalance.minTrade.floor, UsdRaw(2'505'000));
  EXPECT_EQ(back.value().connection.accountId, "DU0000009");
}

TEST(Unit_ARC_07, T47_CheckRuntimeModifiable) {
  Trace({.req = "ARC-07", .rule = "§4.6", .type = 'U'});
  EXPECT_TRUE(CheckRuntimeModifiable("rebalance.weight_deviation_pp").ok());
  EXPECT_EQ(CheckRuntimeModifiable("connection.client_id").code(), ErrorCode::PreconditionFailed);
  EXPECT_EQ(CheckRuntimeModifiable("risk.clock_drift_warn_sec").code(), ErrorCode::PreconditionFailed);
  EXPECT_EQ(CheckRuntimeModifiable("no.such_key").code(), ErrorCode::ConfigUnknownKey);
}

TEST(Unit_ARC_07, T48_UnknownKeyAndBadValueRejected) {
  Trace({.req = "ARC-07", .dataset = "TD-CFG-01", .type = 'U'});
  const auto text = ReadTestDataFile("TD-CFG-01/unknown-key.tscfg");
  ASSERT_TRUE(text.ok());
  auto c = ParseConfig(text.value());
  ASSERT_FALSE(c.ok());
  EXPECT_EQ(c.error().code, ErrorCode::ConfigUnknownKey);
  c = ParseConfig("schema_version = 1\nmode = paper\nconnection.port = abc\n");
  ASSERT_FALSE(c.ok());
  EXPECT_EQ(c.error().code, ErrorCode::ConfigInvalidValue);
  c = ParseConfig("schema_version = 1\nmode = sandbox\n");
  ASSERT_FALSE(c.ok());
  EXPECT_EQ(c.error().code, ErrorCode::ConfigInvalidValue);
  c = ParseConfig("schema_version = 1\nthis line has no equals sign\n");
  ASSERT_FALSE(c.ok());
  EXPECT_EQ(c.error().code, ErrorCode::ParseError);
}

TEST(Unit_ARC_07, T49_FeeConfigKeysPerQ18) {
  // Q-18：新增 fees.per_share = 0.005、fees.min_per_order = 1.00、fees.max_pct_of_value = 1（%），均运行中可改。
  // ConfigFields 是数据表，本测试可编译；TradingConfig 对应字段缺失（IR-01），字段默认值断言以注释保留。
  Trace({.req = "ARC-07,PF-10", .rule = "§4.6", .type = 'U'});
  const struct { const char* key; const char* text; } fees[] = {
      {"fees.per_share", "0.005"}, {"fees.min_per_order", "1"}, {"fees.max_pct_of_value", "1"}};
  for (const auto& f : fees) {
    const auto* info = Field(f.key);
    ASSERT_NE(info, nullptr) << f.key << " 未登记到 ConfigFields（Q-18 / IR-01）";
    EXPECT_EQ(info->defaultText, f.text) << f.key;
    EXPECT_TRUE(info->runtimeModifiable) << f.key;
  }
  // IR-01 落实后：
  // EXPECT_EQ(TradingConfig{}.fees.perShare, PxRaw(50));          // 0.005
  // EXPECT_EQ(TradingConfig{}.fees.minPerOrder, Usd(1));
  // EXPECT_EQ(TradingConfig{}.fees.maxPctOfValue, Pp(1));
}
