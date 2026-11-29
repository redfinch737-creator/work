/// @file CON_04_AccountModeTest.cpp
/// @brief CON-04 账户模式三道检查的纯逻辑：①连接前（CON-04.AC1，TD-CFG-01 错配样本不发起连接）、②managedAccounts 判定（CON-04.AC2 的单元部分）、
///        ③Live 后 4 位（ARC-06）。连接 / 断开 / 请求计数的集成验证见 tests/int/CON_04_ManagedAccountsGateTest.cpp。

#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "TestData.h"
#include "Trace.h"
#include "domain/account/AccountMode.h"
#include "domain/config/ConfigCodec.h"

using namespace ts;
using ts::testing::ReadTestDataFile;
using ts::testing::Trace;

namespace {

AccountConnectionConfig Cc(RunMode mode, std::string account, int port) {
  AccountConnectionConfig c;
  c.mode = mode;
  c.accountId = std::move(account);
  c.port = port;
  return c;
}

/// 读 TD-CFG-01 → ParseConfig → 连接检查所用的配置（mode 取 TradingConfig::mode，见 06 C-04）。
Result<AccountConnectionConfig> FromSample(const char* file) {
  const auto text = ReadTestDataFile(std::string("TD-CFG-01/") + file);
  if (!text) return text.error();
  const auto cfg = ParseConfig(text.value());
  if (!cfg) return cfg.error();
  AccountConnectionConfig c = cfg.value().connection;
  c.mode = cfg.value().mode;
  return c;
}

}  // namespace

TEST(Unit_CON_04, T01_MismatchedConfigSamplesAreRejectedBeforeConnect) {
  Trace({.req = "CON-04", .ac = "CON-04.AC1", .dataset = "TD-CFG-01", .type = 'U'});
  const struct { const char* file; ErrorCode code; } cases[] = {
      {"paper-account-live-prefix.tscfg", ErrorCode::ModeAccountPrefixMismatch},
      {"live-account-du-prefix.tscfg", ErrorCode::ModeAccountPrefixMismatch},
      {"live-port-paper-default.tscfg", ErrorCode::ModePortMismatch},
      {"gateway-live-4001-paper.tscfg", ErrorCode::ModePortMismatch},
  };
  for (const auto& c : cases) {
    const auto cc = FromSample(c.file);
    ASSERT_TRUE(cc.ok()) << c.file << ": " << cc.error().message;
    const Status s = CheckPreConnect(cc.value());
    ASSERT_FALSE(s.ok()) << c.file;
    EXPECT_EQ(s.error().code, c.code) << c.file;
  }
}

TEST(Unit_CON_04, T02_CorrectConfigSamplesPassPreConnect) {
  Trace({.req = "CON-04", .ac = "CON-04.AC1", .dataset = "TD-CFG-01", .type = 'U'});
  for (const char* file : {"paper-ok.tscfg", "paper-nondefault-port.tscfg", "gateway-paper-4002-ok.tscfg", "live-ok.tscfg"}) {
    const auto cc = FromSample(file);
    ASSERT_TRUE(cc.ok()) << file << ": " << cc.error().message;
    const Status s = CheckPreConnect(cc.value());
    EXPECT_TRUE(s.ok()) << file << ": " << (s.ok() ? "" : s.error().message);
  }
}

TEST(Unit_CON_04, T03_PreConnectRulesWithoutConfigFiles) {
  // 独立于 ParseConfig 的同一组规则（RT-12：TWS 7497/7496，Gateway 4002/4001）
  Trace({.req = "CON-04", .ac = "CON-04.AC1", .type = 'U'});
  EXPECT_TRUE(CheckPreConnect(Cc(RunMode::Paper, "DU0000001", 7497)).ok());
  EXPECT_TRUE(CheckPreConnect(Cc(RunMode::Paper, "DU0000001", 4002)).ok());
  EXPECT_TRUE(CheckPreConnect(Cc(RunMode::Live, "U0000001", 7496)).ok());
  EXPECT_TRUE(CheckPreConnect(Cc(RunMode::Live, "U0000001", 4001)).ok());
  EXPECT_TRUE(CheckPreConnect(Cc(RunMode::Live, "U0000001", 7500)).ok());  // 非默认端口不校验
  EXPECT_EQ(CheckPreConnect(Cc(RunMode::Paper, "DU0000001", 7496)).code(), ErrorCode::ModePortMismatch);
  EXPECT_EQ(CheckPreConnect(Cc(RunMode::Live, "U0000001", 4002)).code(), ErrorCode::ModePortMismatch);
  EXPECT_EQ(CheckPreConnect(Cc(RunMode::Paper, "U0000001", 7497)).code(), ErrorCode::ModeAccountPrefixMismatch);
  EXPECT_EQ(CheckPreConnect(Cc(RunMode::Live, "DU0000001", 7496)).code(), ErrorCode::ModeAccountPrefixMismatch);
  EXPECT_EQ(CheckPreConnect(Cc(RunMode::Paper, "", 7497)).code(), ErrorCode::InvalidArgument);
  EXPECT_EQ(CheckPreConnect(Cc(RunMode::Live, "", 7496)).code(), ErrorCode::InvalidArgument);
}

TEST(Unit_CON_04, T04_ModeOfDefaultPortFollowsRt12) {
  Trace({.req = "CON-04", .ac = "CON-04.AC1", .type = 'U'});
  EXPECT_EQ(ModeOfDefaultPort(7497), RunMode::Paper);
  EXPECT_EQ(ModeOfDefaultPort(7496), RunMode::Live);
  EXPECT_EQ(ModeOfDefaultPort(4002), RunMode::Paper);
  EXPECT_EQ(ModeOfDefaultPort(4001), RunMode::Live);
  EXPECT_FALSE(ModeOfDefaultPort(7500).has_value());
  EXPECT_FALSE(ModeOfDefaultPort(0).has_value());
}

TEST(Unit_CON_04, T05_ParseRunMode) {
  Trace({.req = "CON-04,ARC-06", .ac = "CON-04.AC1", .type = 'U'});
  auto m = ParseRunMode("paper");
  ASSERT_TRUE(m.ok());
  EXPECT_EQ(m.value(), RunMode::Paper);
  m = ParseRunMode("live");
  ASSERT_TRUE(m.ok());
  EXPECT_EQ(m.value(), RunMode::Live);
  m = ParseRunMode("replay");
  ASSERT_TRUE(m.ok());
  EXPECT_EQ(m.value(), RunMode::Replay);
  for (const char* bad : {"", "demo", "paper "}) {
    const auto b = ParseRunMode(bad);
    ASSERT_FALSE(b.ok()) << bad;
    EXPECT_EQ(b.error().code, ErrorCode::ParseError);
  }
}

TEST(Unit_CON_04, T06_ManagedAccountsMustContainConfiguredAccountWithMatchingPrefix) {
  Trace({.req = "CON-04", .ac = "CON-04.AC2", .ex = "", .dataset = "TD-IB-27", .type = 'U'});
  const auto paper = Cc(RunMode::Paper, "DU0000001", 7497);
  EXPECT_TRUE(CheckManagedAccounts(paper, {"DU0000001"}).ok());
  EXPECT_TRUE(CheckManagedAccounts(paper, {"DU0000002", "DU0000001"}).ok());
  EXPECT_EQ(CheckManagedAccounts(paper, {"U0000009"}).code(), ErrorCode::ManagedAccountMismatch);  // TD-IB-27
  EXPECT_EQ(CheckManagedAccounts(paper, {"DU0000002"}).code(), ErrorCode::ManagedAccountMismatch);
  EXPECT_EQ(CheckManagedAccounts(paper, {}).code(), ErrorCode::ManagedAccountMismatch);
  const auto live = Cc(RunMode::Live, "U0000001", 7496);
  EXPECT_TRUE(CheckManagedAccounts(live, {"U0000001"}).ok());
  EXPECT_EQ(CheckManagedAccounts(live, {"DU0000001"}).code(), ErrorCode::ManagedAccountMismatch);
}

TEST(Unit_CON_04, T07_SplitManagedAccountsTrimsAndDropsEmpty) {
  Trace({.req = "CON-04", .ac = "CON-04.AC2", .type = 'U'});
  EXPECT_EQ(SplitManagedAccounts("DU111,DU222"), (std::vector<std::string>{"DU111", "DU222"}));
  EXPECT_EQ(SplitManagedAccounts(" DU111 , DU222 ,"), (std::vector<std::string>{"DU111", "DU222"}));
  EXPECT_EQ(SplitManagedAccounts("U0000009"), (std::vector<std::string>{"U0000009"}));
  EXPECT_TRUE(SplitManagedAccounts("").empty());
}

TEST(Unit_CON_04, T08_LiveStartRequiresLastFourDigits) {
  // CON-04③ = ARC-06（Q-22 算例，账户号为占位值）
  Trace({.req = "CON-04,ARC-06", .ac = "ARC-06.AC1", .type = 'U'});
  const auto live = Cc(RunMode::Live, "U0000001", 7496);
  EXPECT_EQ(VerifyLiveConfirmation(live, std::nullopt).code(), ErrorCode::LiveConfirmationRequired);
  EXPECT_EQ(VerifyLiveConfirmation(live, std::string_view("0002")).code(), ErrorCode::LiveConfirmationMismatch);
  EXPECT_TRUE(VerifyLiveConfirmation(live, std::string_view("0001")).ok());
}

TEST(Unit_CON_04, T09_MaskAccountIdKeepsLastFour) {
  Trace({.req = "CON-04", .ac = "CON-04.AC2", .type = 'U'});
  EXPECT_EQ(MaskAccountId("U9876543"), "****6543");
  EXPECT_EQ(MaskAccountId("DU0000001"), "****0001");
}

TEST(Unit_CON_04, T10_ReplaySampleParsesWithoutAccount) {
  // Q-21：Replay 不做 CON-04 检查（启动顺序中的行为见 Int_ARC_08）；这里只验证样本可解析为 Replay 且账户号为空
  Trace({.req = "CON-04,ARC-06", .ac = "CON-04.AC1", .dataset = "TD-CFG-01", .type = 'U'});
  const auto text = ReadTestDataFile("TD-CFG-01/replay-no-account.tscfg");
  ASSERT_TRUE(text.ok());
  const auto cfg = ParseConfig(text.value());
  ASSERT_TRUE(cfg.ok()) << cfg.error().message;
  EXPECT_EQ(cfg.value().mode, RunMode::Replay);
  EXPECT_TRUE(cfg.value().connection.accountId.empty());
  EXPECT_EQ(cfg.value().connection.port, 7496);
}

// ================================================================ P0 修复轮（07 §2.3，A4-18..A4-20 / D-06）
// 账户号按 TST-07 的占位约定（DU/U/D 后接 0000…）书写；07 原文的 "DU1234567" / "U1234567" / "D1234567" 只差数字部分，规则相同。
TEST(Unit_CON_04, T11_ManagedAccountsListedButPrefixMismatchingModeIsRejected) {
  // A4-18（M:CON-04、CON-04②"必须包含配置的账户号**且前缀与模式一致**"）：直接调用 CheckManagedAccounts，不经过 CON-04①。
  Trace({.req = "CON-04", .ac = "CON-04.AC2", .type = 'U'});
  const auto liveWithPaperAccount = Cc(RunMode::Live, "DU0000001", 7496);
  EXPECT_EQ(CheckManagedAccounts(liveWithPaperAccount, {"DU0000001"}).code(), ErrorCode::ManagedAccountMismatch)
      << "Live 配置 DU 账户：即使 managedAccounts 列出该号也拒绝（账户与模式不符）";
  const auto paperWithLiveAccount = Cc(RunMode::Paper, "U0000001", 7497);
  EXPECT_EQ(CheckManagedAccounts(paperWithLiveAccount, {"U0000001"}).code(), ErrorCode::ManagedAccountMismatch)
      << "Paper 配置 U 账户：即使 managedAccounts 列出该号也拒绝";
  EXPECT_EQ(CheckManagedAccounts(paperWithLiveAccount, {"DU0000009", "U0000001"}).code(), ErrorCode::ManagedAccountMismatch);
}

TEST(Unit_CON_04, T12_PreConnectReplaySkipsAccountAndPortChecks) {
  // A4-19（M:CON-08、06 Q-21）：Replay 不连接券商，CheckPreConnect 直接成功——账户号为空、端口 7496（Live 默认端口）都不检查
  Trace({.req = "CON-04,ARC-06", .ac = "CON-04.AC1", .type = 'U'});
  EXPECT_TRUE(CheckPreConnect(Cc(RunMode::Replay, "", 7496)).ok());
  EXPECT_TRUE(CheckPreConnect(Cc(RunMode::Replay, "", 7497)).ok());
}

TEST(Unit_CON_04, T13_PaperPrefixIsExactlyDuNotJustD) {
  // A4-20（M:CON-09、CON-04①"Paper 须以 DU 开头，Live 不得以 DU 开头"）：以 D 开头但不是 DU 的账户
  Trace({.req = "CON-04", .ac = "CON-04.AC1", .type = 'U'});
  EXPECT_EQ(CheckPreConnect(Cc(RunMode::Paper, "D0000001", 7497)).code(), ErrorCode::ModeAccountPrefixMismatch)
      << "Paper + D 开头（非 DU）→ 拒绝";
  EXPECT_TRUE(CheckPreConnect(Cc(RunMode::Live, "D0000001", 7496)).ok()) << "Live + D 开头（非 DU）→ 通过前缀检查";
  EXPECT_EQ(CheckManagedAccounts(Cc(RunMode::Paper, "D0000001", 7497), {"D0000001"}).code(), ErrorCode::ManagedAccountMismatch);
  EXPECT_TRUE(CheckManagedAccounts(Cc(RunMode::Live, "D0000001", 7496), {"D0000001"}).ok());
}
