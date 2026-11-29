/// @file ARC_06_LiveConfirmationTest.cpp
/// @brief ARC-06.AC1：未输入或输错后 4 位时不进入 Live（Q-22：不计次数、不锁定）；ARC-06.AC2：见 CON-04（此处汇总 CON-04 三道检查的入口）；
///        默认模式 Paper（ARC-06 原文）。启动顺序中的 Live 确认见 tests/int/ARC_08_StartupSequenceTest.cpp。

#include <gtest/gtest.h>

#include "Trace.h"
#include "domain/account/AccountMode.h"
#include "domain/config/TradingConfig.h"

using namespace ts;
using ts::testing::Trace;

namespace {

AccountConnectionConfig LiveCfg() {
  AccountConnectionConfig c;
  c.mode = RunMode::Live;
  c.accountId = "U0000001";
  c.port = 7496;
  return c;
}

}  // namespace

TEST(Unit_ARC_06, T01_LiveNeedsCorrectLastFourDigits) {
  Trace({.req = "ARC-06,CON-04", .ac = "ARC-06.AC1", .type = 'U'});
  const auto c = LiveCfg();
  EXPECT_EQ(VerifyLiveConfirmation(c, std::nullopt).code(), ErrorCode::LiveConfirmationRequired);
  EXPECT_EQ(VerifyLiveConfirmation(c, std::string_view("")).code(), ErrorCode::LiveConfirmationRequired);
  EXPECT_EQ(VerifyLiveConfirmation(c, std::string_view("0002")).code(), ErrorCode::LiveConfirmationMismatch);
  EXPECT_EQ(VerifyLiveConfirmation(c, std::string_view("001")).code(), ErrorCode::LiveConfirmationMismatch);
  EXPECT_EQ(VerifyLiveConfirmation(c, std::string_view("00001")).code(), ErrorCode::LiveConfirmationMismatch);
  EXPECT_TRUE(VerifyLiveConfirmation(c, std::string_view("0001")).ok());
}

TEST(Unit_ARC_06, T02_RetriesAreNotLimited) {
  // Q-22：每次调用独立判定，连续输错后输对仍成功
  Trace({.req = "ARC-06", .ac = "ARC-06.AC1", .type = 'U'});
  const auto c = LiveCfg();
  for (int i = 0; i < 10; ++i) EXPECT_EQ(VerifyLiveConfirmation(c, std::string_view("9999")).code(), ErrorCode::LiveConfirmationMismatch);
  EXPECT_TRUE(VerifyLiveConfirmation(c, std::string_view("0001")).ok());
}

TEST(Unit_ARC_06, T03_NonLiveModesNeedNoConfirmation) {
  Trace({.req = "ARC-06", .ac = "ARC-06.AC1", .type = 'U'});
  auto c = LiveCfg();
  c.mode = RunMode::Paper;
  c.accountId = "DU0000001";
  EXPECT_TRUE(VerifyLiveConfirmation(c, std::nullopt).ok());
  c.mode = RunMode::Replay;
  c.accountId.clear();
  EXPECT_TRUE(VerifyLiveConfirmation(c, std::nullopt).ok());
}

TEST(Unit_ARC_06, T04_DefaultModeIsPaper) {
  Trace({.req = "ARC-06", .ac = "ARC-06.AC1", .type = 'U'});
  EXPECT_EQ(TradingConfig{}.mode, RunMode::Paper);
  EXPECT_EQ(DefaultTradingConfig().mode, RunMode::Paper);
  EXPECT_EQ(DefaultTradingConfig().connection.port, 7497);
}

TEST(Unit_ARC_06, T05_LiveAlsoPassesAllCon04Checks) {
  // ARC-06.AC2"见 CON-04"：Live 必须同时通过 CON-04 ①②③
  Trace({.req = "ARC-06,CON-04", .ac = "ARC-06.AC2", .type = 'U'});
  auto c = LiveCfg();
  EXPECT_TRUE(CheckPreConnect(c).ok());
  EXPECT_TRUE(CheckManagedAccounts(c, {"U0000001"}).ok());
  EXPECT_TRUE(VerifyLiveConfirmation(c, std::string_view("0001")).ok());
  c.port = 7497;  // ① 不过
  EXPECT_EQ(CheckPreConnect(c).code(), ErrorCode::ModePortMismatch);
  EXPECT_EQ(CheckManagedAccounts(LiveCfg(), {"DU0000001"}).code(), ErrorCode::ManagedAccountMismatch);  // ② 不过
}
