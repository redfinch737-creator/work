/// @file ARC_08_StartupSequenceTest.cpp
/// @brief 启动顺序（集成，Fake 全家）：ARC-08.AC1（第二个实例退出且不连接券商，EX-AD-01）、ARC-08.AC3（强杀后重启识别非正常退出）、
///        ARC-06.AC1（Live 确认）、CON-04.AC1（错配配置不发起连接）、06-p0-clarifications Q-21（Replay 跳过 CON-04）。
///        StartupSequence 本身不持有 IBroker：任何一步失败都不会走到连接；这里仍构造 FakeBroker 并断言 Connect 次数 = 0。

#include <gtest/gtest.h>

#include "FakeBroker.h"
#include "FakeClock.h"
#include "FakeMiscPorts.h"
#include "FakeNotifier.h"
#include "FakeStorage.h"
#include "TestData.h"
#include "TestHelpers.h"
#include "Trace.h"
#include "app/StartupSequence.h"
#include "domain/config/ConfigCodec.h"

using namespace ts;
using namespace ts::testing;

namespace {

struct StartupFixture {
  fakes::FakeClock clock{Utc(2026, 3, 9, 12, 0)};
  fakes::FakeSingleInstanceLock lock;
  fakes::FakeStorage storage;
  fakes::FakeNotifier notifier;
  fakes::FakeAppEventSink events;
  fakes::FakeBroker broker{clock};
  app::StartupSequence startup{lock, storage, notifier, events, clock};

  std::optional<std::string> Marker() {
    const auto m = storage.GetMeta(kShutdownMarkerKey);
    EXPECT_TRUE(m.ok());
    return m.ok() ? m.value() : std::optional<std::string>{"<io error>"};
  }
};

TradingConfig Config(RunMode mode, std::string account, int port) {
  TradingConfig c;
  c.mode = mode;
  c.connection.mode = mode;
  c.connection.accountId = std::move(account);
  c.connection.port = port;
  return c;
}

}  // namespace

TEST(Int_ARC_08, T01_SecondInstanceExitsWithoutConnecting) {
  Trace({.req = "ARC-08", .ac = "ARC-08.AC1", .ex = "EX-AD-01", .type = 'I'});
  StartupFixture f;
  f.lock.SetHeldByOtherInstance(true);
  const auto r = f.startup.Run(Config(RunMode::Paper, "DU0000001", 7497), std::nullopt);
  ASSERT_FALSE(r.ok());
  EXPECT_EQ(r.error().code, ErrorCode::InstanceAlreadyRunning);
  EXPECT_EQ(f.notifier.Count(NotificationKind::InstanceAlreadyRunning), 1u);
  EXPECT_EQ(f.broker.CountRequests(fakes::BrokerRequestKind::Connect), 0u);
  EXPECT_FALSE(f.lock.Held());
  EXPECT_EQ(f.storage.WriteCount(), 0u) << "失败即停止：不得写入运行标记";
  EXPECT_FALSE(f.Marker().has_value());
}

TEST(Int_ARC_08, T02_FirstCleanStartWritesRunningMarker) {
  Trace({.req = "ARC-08", .ac = "ARC-08.AC3", .type = 'I'});
  StartupFixture f;
  const auto r = f.startup.Run(Config(RunMode::Paper, "DU0000001", 7497), std::nullopt);
  ASSERT_TRUE(r.ok()) << r.error().message;
  EXPECT_FALSE(r.value().abnormalExitDetected);
  EXPECT_TRUE(r.value().autoTradingAllowedAtStart) << "CON-01：Paper 默认启动后自动交易";
  EXPECT_EQ(r.value().mode, RunMode::Paper);
  EXPECT_TRUE(f.lock.Held());
  EXPECT_EQ(f.Marker(), std::optional<std::string>("running"));
  EXPECT_EQ(f.events.Count(app::AppEventKind::AbnormalExitDetected), 0u);
}

TEST(Int_ARC_08, T03_RestartAfterKillDetectsAbnormalExit) {
  Trace({.req = "ARC-08,CON-01", .ac = "ARC-08.AC3", .type = 'I'});
  StartupFixture f;
  f.storage.SeedMeta(std::string(kShutdownMarkerKey), "running");  // 上次被强杀：标记仍为 running
  const auto r = f.startup.Run(Config(RunMode::Paper, "DU0000001", 7497), std::nullopt);
  ASSERT_TRUE(r.ok()) << r.error().message;
  EXPECT_TRUE(r.value().abnormalExitDetected);
  EXPECT_FALSE(r.value().autoTradingAllowedAtStart) << "CON-01③：非正常退出后一律先关";
  EXPECT_EQ(f.events.Count(app::AppEventKind::AbnormalExitDetected), 1u);
  EXPECT_EQ(f.Marker(), std::optional<std::string>("running"));
}

TEST(Int_ARC_08, T04_CleanShutdownThenRestartIsNormal) {
  Trace({.req = "ARC-08", .ac = "ARC-08.AC3", .type = 'I'});
  StartupFixture f;
  ASSERT_TRUE(f.startup.Run(Config(RunMode::Paper, "DU0000001", 7497), std::nullopt).ok());
  ASSERT_TRUE(f.startup.MarkCleanShutdown().ok());
  EXPECT_EQ(f.Marker(), std::optional<std::string>("clean"));
  EXPECT_FALSE(f.lock.Held());
  app::StartupSequence second(f.lock, f.storage, f.notifier, f.events, f.clock);
  const auto r = second.Run(Config(RunMode::Paper, "DU0000001", 7497), std::nullopt);
  ASSERT_TRUE(r.ok()) << r.error().message;
  EXPECT_FALSE(r.value().abnormalExitDetected);
  EXPECT_EQ(f.events.Count(app::AppEventKind::AbnormalExitDetected), 0u);
}

TEST(Int_ARC_08, T05_MismatchedConfigSampleFailsBeforeAnyConnect) {
  Trace({.req = "CON-04,ARC-08", .ac = "CON-04.AC1", .dataset = "TD-CFG-01", .type = 'I'});
  const auto text = ReadTestDataFile("TD-CFG-01/paper-account-live-prefix.tscfg");
  ASSERT_TRUE(text.ok());
  const auto cfg = ParseConfig(text.value());
  ASSERT_TRUE(cfg.ok()) << cfg.error().message;
  StartupFixture f;
  const auto r = f.startup.Run(cfg.value(), std::nullopt);
  ASSERT_FALSE(r.ok());
  EXPECT_EQ(r.error().code, ErrorCode::ModeAccountPrefixMismatch);
  EXPECT_EQ(f.events.Count(app::AppEventKind::AccountModeMismatch), 1u);
  EXPECT_EQ(f.broker.CountRequests(fakes::BrokerRequestKind::Connect), 0u);
}

TEST(Int_ARC_08, T06_LiveStartupRequiresConfirmation) {
  Trace({.req = "ARC-06,CON-04", .ac = "ARC-06.AC1", .type = 'I'});
  {
    StartupFixture f;
    const auto r = f.startup.Run(Config(RunMode::Live, "U0000001", 7496), std::nullopt);
    ASSERT_FALSE(r.ok());
    EXPECT_EQ(r.error().code, ErrorCode::LiveConfirmationRequired);
  }
  {
    StartupFixture f;
    const auto r = f.startup.Run(Config(RunMode::Live, "U0000001", 7496), std::string_view("0009"));
    ASSERT_FALSE(r.ok());
    EXPECT_EQ(r.error().code, ErrorCode::LiveConfirmationMismatch);
    EXPECT_EQ(f.broker.CountRequests(fakes::BrokerRequestKind::Connect), 0u);
  }
  {
    StartupFixture f;
    const auto r = f.startup.Run(Config(RunMode::Live, "U0000001", 7496), std::string_view("0001"));
    ASSERT_TRUE(r.ok()) << r.error().message;
    EXPECT_EQ(r.value().mode, RunMode::Live);
    EXPECT_FALSE(r.value().autoTradingAllowedAtStart) << "CON-01：Live 默认启动后不自动交易";
  }
}

TEST(Int_ARC_08, T07_ReplaySkipsCon04AndLiveConfirmation) {
  // Q-21：mode = replay、账户号为空、端口 7496 → 成功；不发布 AccountModeMismatch；单实例锁与运行标记照常
  Trace({.req = "ARC-06,CON-04,ARC-08", .ac = "CON-04.AC1", .dataset = "TD-CFG-01", .type = 'I'});
  StartupFixture f;
  const auto r = f.startup.Run(Config(RunMode::Replay, "", 7496), std::nullopt);
  ASSERT_TRUE(r.ok()) << r.error().message;
  EXPECT_EQ(r.value().mode, RunMode::Replay);
  EXPECT_EQ(f.events.Count(app::AppEventKind::AccountModeMismatch), 0u);
  EXPECT_EQ(f.broker.CountRequests(fakes::BrokerRequestKind::Connect), 0u);
  EXPECT_TRUE(f.lock.Held());
  EXPECT_EQ(f.Marker(), std::optional<std::string>("running"));
}

TEST(Int_ARC_08, T08_ModeConflictUsesTradingConfigMode) {
  // 06 C-04 算例：c.mode = Live、c.connection.mode = Paper、U0000001、7496 → 按 Live 处理（要求后 4 位确认，CON-04① 用 Live 校验）
  Trace({.req = "ARC-06,CON-04", .ac = "ARC-06.AC1,CON-04.AC1", .type = 'I'});
  TradingConfig c = Config(RunMode::Live, "U0000001", 7496);
  c.connection.mode = RunMode::Paper;
  {
    StartupFixture f;
    const auto r = f.startup.Run(c, std::nullopt);
    ASSERT_FALSE(r.ok());
    EXPECT_EQ(r.error().code, ErrorCode::LiveConfirmationRequired);
  }
  {
    StartupFixture f;
    const auto r = f.startup.Run(c, std::string_view("0001"));
    ASSERT_TRUE(r.ok()) << r.error().message;
    EXPECT_EQ(r.value().mode, RunMode::Live);
    EXPECT_EQ(f.events.Count(app::AppEventKind::AccountModeMismatch), 0u);
  }
  // 反方向：c.mode = Paper、connection.mode = Live、DU0000001、7497 → 按 Paper 校验通过，不要求确认
  TradingConfig p = Config(RunMode::Paper, "DU0000001", 7497);
  p.connection.mode = RunMode::Live;
  StartupFixture f;
  const auto r = f.startup.Run(p, std::nullopt);
  ASSERT_TRUE(r.ok()) << r.error().message;
  EXPECT_EQ(r.value().mode, RunMode::Paper);
}
