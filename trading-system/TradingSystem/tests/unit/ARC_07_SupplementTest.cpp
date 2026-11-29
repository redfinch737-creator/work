/// @file ARC_07_SupplementTest.cpp
/// @brief P0 实现阶段补充（TST-01①）：布尔配置值只接受 true / false。

#include <gtest/gtest.h>

#include "Trace.h"
#include "domain/config/ConfigCodec.h"

using namespace ts;
using namespace ts::testing;

TEST(Unit_ARC_07, T90_BoolValueMustBeTrueOrFalse) {
  Trace({.req = "ARC-07", .type = 'U'});
  for (const char* v : {"yes", "1", "TRUE"}) {
    const auto c = ParseConfig(std::string("schema_version = 1\nmode = paper\nstartup.auto_trading_paper = ") + v + "\n");
    ASSERT_FALSE(c.ok()) << v;
    EXPECT_EQ(c.error().code, ErrorCode::ConfigInvalidValue) << v;
  }
  const auto ok = ParseConfig("schema_version = 1\nmode = paper\nstartup.auto_trading_paper = false\n");
  ASSERT_TRUE(ok.ok()) << ok.error().message;
}

TEST(Unit_ARC_07, T91_MalformedNumericDurationRatioAndTimeValuesRejected) {
  Trace({.req = "ARC-07", .type = 'U'});
  const char* bad[] = {
      "connection.client_id = 7x",                      // Int：尾部非数字
      "connection.client_id = -3",                      // Int：负数
      "connection.client_id = ",                        // Int：空
      "rebalance.no_new_trigger_before_close_min = 3m", // DurationMin
      "logging.journal_batch_flush_ms = abc",           // DurationMs
      "risk.stale_quote_sec = -1",                      // DurationSec
      "rebalance.min_trade_floor = -200",               // Money：负数
      "rebalance.min_trade_floor = 2e2",                // Money：不接受指数
      "fees.per_share = abc",                           // Price
      "rebalance.weight_deviation_pp = five",           // PercentRatio
      "rebalance.weight_deviation_pp = -5",             // PercentRatio：负数
      "risk.take_profit_atr_multiple = x3",             // PlainRatio
      "rebalance.periodic_time_et = 1000",              // TimeOfDay：缺冒号
      "rebalance.periodic_time_et = 10-00",             // TimeOfDay：分隔符
      "rebalance.periodic_time_et = 1a:00",             // TimeOfDay：非数字
      "rebalance.periodic_time_et = 10:0a",
      "rebalance.periodic_time_et = 1:000",
      "rebalance.periodic_time_et = 24:00",             // 小时越界
      "rebalance.periodic_time_et = 10:60",             // 分钟越界
  };
  for (const char* line : bad) {
    const auto c = ParseConfig(std::string("schema_version = 1\nmode = paper\n") + line + "\n");
    ASSERT_FALSE(c.ok()) << line;
    EXPECT_TRUE(c.error().code == ErrorCode::ConfigInvalidValue || c.error().code == ErrorCode::ParseError) << line;
  }
}
