/// @file ARC_05_CalculationGuardTest.cpp
/// @brief ARC-05.AC2：价格 × 股数接近 int64 上限 → 异常被 CalculationGuard 捕获、计算作废、产生"计算错误"事件、自动交易暂停（EX-NM-01）；
///        暂停只能手动解除（06-p0-clarifications Q-32）。

#include <gtest/gtest.h>

#include <stdexcept>

#include "FakeClock.h"
#include "FakeMiscPorts.h"
#include "FakeNotifier.h"
#include "TestHelpers.h"
#include "Trace.h"
#include "app/AutoTradingController.h"
#include "app/CalculationGuard.h"
#include "domain/common/NumericError.h"
#include "domain/numeric/FixedPoint.h"

using namespace ts;
using namespace ts::testing;

namespace {

struct GuardFixture {
  fakes::FakeClock clock{Utc(2026, 3, 9, 15, 0)};
  fakes::FakeAppEventSink events;
  fakes::FakeNotifier notifier;
  app::AutoTradingController autoTrading{true};
  app::CalculationGuard guard{clock, events, notifier, autoTrading};
};

Status OverflowingComputation() {
  // EX-NM-01：价格 9×10¹³ × 100 股 → raw 9e19 > INT64_MAX
  const Money m = MulPriceQty(Price::FromRaw(900'000'000'000'000'000), Shares(100));
  (void)m;
  return OkStatus();
}

}  // namespace

TEST(Unit_ARC_05, T16_OverflowAbortsCalculationPublishesEventAndPauses) {
  Trace({.req = "ARC-05,RSK-13", .ac = "ARC-05.AC2", .ex = "EX-NM-01", .type = 'U'});
  GuardFixture f;
  ASSERT_TRUE(f.autoTrading.IsActive());
  bool sideEffectAfterOverflow = false;
  const Status s = f.guard.Run("RebalancePlanner::Compute", [&] {
    const Status r = OverflowingComputation();
    sideEffectAfterOverflow = true;  // 不得执行到这里（不截断后继续）
    return r;
  });
  ASSERT_FALSE(s.ok());
  EXPECT_EQ(s.error().code, ErrorCode::CalculationAborted);
  EXPECT_FALSE(sideEffectAfterOverflow);
  EXPECT_EQ(f.events.Count(app::AppEventKind::CalculationError), 1u);
  EXPECT_EQ(f.notifier.Count(NotificationKind::CalculationError), 1u);
  EXPECT_FALSE(f.autoTrading.IsActive());
  EXPECT_EQ(f.autoTrading.PauseReasons(), std::set<app::PauseReason>{app::PauseReason::CalculationError});
  ASSERT_EQ(f.events.Events().size(), 1u);
  EXPECT_EQ(f.events.Events()[0].time, Utc(2026, 3, 9, 15, 0)) << "事件时间取自 IClock";
}

TEST(Unit_ARC_05, T17_DivisionByZeroAlsoAbortsCalculation) {
  Trace({.req = "ARC-05", .ac = "ARC-05.AC2", .type = 'U'});
  GuardFixture f;
  const Status s = f.guard.Run("ctx", [] {
    throw NumericError(NumericErrorKind::DivisionByZero, "x / 0");
    return OkStatus();
  });
  ASSERT_FALSE(s.ok());
  EXPECT_EQ(s.error().code, ErrorCode::CalculationAborted);
  EXPECT_EQ(f.events.Count(app::AppEventKind::CalculationError), 1u);
  EXPECT_FALSE(f.autoTrading.IsActive());
}

TEST(Unit_ARC_05, T18_NonThrowingComputationResultPassesThroughUnchanged) {
  Trace({.req = "ARC-05", .ac = "ARC-05.AC2", .type = 'U'});
  GuardFixture f;
  const Status ok = f.guard.Run("ctx", [] { return OkStatus(); });
  EXPECT_TRUE(ok.ok());
  const Status err = f.guard.Run("ctx", [] { return Status(MakeError(ErrorCode::NetLiqDeviation)); });
  ASSERT_FALSE(err.ok());
  EXPECT_EQ(err.error().code, ErrorCode::NetLiqDeviation);
  EXPECT_EQ(f.events.Count(app::AppEventKind::CalculationError), 0u);
  EXPECT_TRUE(f.autoTrading.IsActive());
}

TEST(Unit_ARC_05, T19_OtherExceptionsAreNotSwallowed) {
  Trace({.req = "ARC-05", .ac = "ARC-05.AC2", .type = 'U'});
  GuardFixture f;
  EXPECT_THROW((void)f.guard.Run("ctx", []() -> Status { throw std::logic_error("bug"); }), std::logic_error);
  EXPECT_TRUE(f.autoTrading.IsActive());
}

TEST(Unit_ARC_05, T20_CalculationErrorPauseOnlyClearedManually) {
  // Q-32：之后 10 次计算成功 → 仍暂停；ClearPause → 恢复；再次 ClearPause → NotFound
  Trace({.req = "ARC-05", .ac = "ARC-05.AC2", .ex = "EX-NM-01", .type = 'U'});
  GuardFixture f;
  ASSERT_FALSE(f.guard.Run("ctx", [] { return OverflowingComputation(); }).ok());
  for (int i = 0; i < 10; ++i) EXPECT_TRUE(f.guard.Run("ctx", [] { return OkStatus(); }).ok());
  EXPECT_FALSE(f.autoTrading.IsActive());
  EXPECT_TRUE(f.autoTrading.ClearPause(app::PauseReason::CalculationError).ok());
  EXPECT_TRUE(f.autoTrading.IsActive());
  const Status again = f.autoTrading.ClearPause(app::PauseReason::CalculationError);
  ASSERT_FALSE(again.ok());
  EXPECT_EQ(again.error().code, ErrorCode::NotFound);
}

TEST(Unit_ARC_05, T21_AutoTradingActiveRequiresSwitchOnAndNoReasons) {
  Trace({.req = "ARC-05", .ac = "ARC-05.AC2", .type = 'U'});
  app::AutoTradingController c(false);
  EXPECT_FALSE(c.SwitchOn());
  EXPECT_FALSE(c.IsActive());
  c.SetSwitch(true);
  EXPECT_TRUE(c.IsActive());
  c.Pause(app::PauseReason::CalculationError, "overflow");
  c.Pause(app::PauseReason::CalculationError, "overflow again");  // 幂等
  c.Pause(app::PauseReason::AbnormalExitRestart, "crash");
  EXPECT_EQ(c.PauseReasons().size(), 2u);
  EXPECT_TRUE(c.SwitchOn());
  EXPECT_FALSE(c.IsActive());
  ASSERT_TRUE(c.ClearPause(app::PauseReason::CalculationError).ok());
  EXPECT_FALSE(c.IsActive()) << "仍有 AbnormalExitRestart";
  ASSERT_TRUE(c.ClearPause(app::PauseReason::AbnormalExitRestart).ok());
  EXPECT_TRUE(c.IsActive());
  c.SetSwitch(false);
  EXPECT_FALSE(c.IsActive());
}
