/// @file RSK_06_LeverageDisabledTest.cpp
/// @brief RSK-06.AC1：配置中无法开启杠杆（DV-07；06-p0-clarifications Q-23：任何以 leverage 开头的键，不论值，整份配置被拒绝）。

#include <gtest/gtest.h>

#include <algorithm>
#include <cctype>
#include <string>

#include "TestData.h"
#include "Trace.h"
#include "domain/config/ConfigCodec.h"
#include "domain/risk/LeveragePolicy.h"

using namespace ts;
using ts::testing::ReadTestDataFile;
using ts::testing::Trace;

static_assert(!risk::kLeverageAvailable, "RSK-06：首版不提供杠杆");

TEST(Unit_RSK_06, T01_LeverageCompiledOut) {
  Trace({.req = "RSK-06", .ac = "RSK-06.AC1", .type = 'U'});
  EXPECT_FALSE(risk::kLeverageAvailable);
}

TEST(Unit_RSK_06, T02_ConfigSchemaHasNoLeverageKey) {
  Trace({.req = "RSK-06", .ac = "RSK-06.AC1", .type = 'U'});
  ASSERT_FALSE(ConfigFields().empty());
  for (const auto& f : ConfigFields()) {
    std::string k(f.key);
    std::transform(k.begin(), k.end(), k.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    EXPECT_EQ(k.find("leverage"), std::string::npos) << f.key;
  }
}

TEST(Unit_RSK_06, T03_IsForbiddenLeverageKeyByPrefixCaseInsensitive) {
  Trace({.req = "RSK-06", .ac = "RSK-06.AC1", .type = 'U'});
  for (const char* k : {"leverage.enabled", "leverage_max", "LEVERAGE", "Leverage.ratio", "leverage"}) {
    EXPECT_TRUE(risk::IsForbiddenLeverageKey(k)) << k;
  }
  for (const char* k : {"rebalance.weight_deviation_pp", "risk.stop_loss_pct", "", "lever", "deleverage"}) {
    EXPECT_FALSE(risk::IsForbiddenLeverageKey(k)) << k;
  }
}

TEST(Unit_RSK_06, T04_ConfigWithAnyLeverageKeyIsRejectedWhateverTheValue) {
  Trace({.req = "RSK-06", .ac = "RSK-06.AC1", .dataset = "TD-CFG-01", .type = 'U'});
  for (const char* path : {"TD-CFG-01/forbidden-leverage.tscfg", "TD-CFG-01/forbidden-leverage-false.tscfg",
                           "TD-CFG-01/forbidden-leverage-flat.tscfg"}) {
    const auto text = ReadTestDataFile(path);
    ASSERT_TRUE(text.ok()) << path;
    const auto cfg = ParseConfig(text.value());
    ASSERT_FALSE(cfg.ok()) << path;
    EXPECT_EQ(cfg.error().code, ErrorCode::ConfigForbiddenKey) << path;
  }
}
