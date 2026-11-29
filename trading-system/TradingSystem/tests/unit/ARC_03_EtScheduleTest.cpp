/// @file ARC_03_EtScheduleTest.cpp
/// @brief ARC-03.AC2：Fake 时钟跨越 2026-03-08 02:00 ET 与 2026-11-01 02:00 ET 时，美东固定时刻定时器不丢失、不重复（EX-TM-01、§4.5 j）。
///        时间只用 FakeClock 推进（NFR-08）。

#include <gtest/gtest.h>

#include <vector>

#include "FakeClock.h"
#include "TestHelpers.h"
#include "Trace.h"
#include "domain/calendar/EtSchedule.h"

using namespace ts;
using namespace ts::testing;

namespace {

struct Fire {
  TimestampUtc at;
  CivilDate etDate;
  friend bool operator==(const Fire&, const Fire&) = default;
};

std::vector<Fire> RunDailyTimer(TimestampUtc start, TimestampUtc end, EtTimeOfDay tod, bool tradingDaysOnly,
                                const ITradingCalendar* cal, fakes::FakeClock& clock) {
  std::vector<Fire> fires;
  EtDailyTimer timer(clock, cal, tod, tradingDaysOnly, [&](TimestampUtc t, CivilDate d) { fires.push_back({t, d}); });
  EXPECT_TRUE(timer.Start().ok());
  EXPECT_EQ(clock.NowUtc(), start);
  // 每次推进 1 小时（模拟程序跨夜运行），不真实等待
  for (TimestampUtc t = start; t < end; t = t + Hours(1)) EXPECT_TRUE(clock.AdvanceTo(t + Hours(1)).ok());
  return fires;
}

}  // namespace

TEST(Unit_ARC_03, T14_NextEtOccurrenceAcrossSpringForward) {
  Trace({.req = "ARC-03", .ac = "ARC-03.AC2", .ex = "EX-TM-01", .rule = "§4.5 j", .type = 'U'});
  // 每日 09:15：3/7（周六，EST）14:15Z → 3/8（周日，已切到 EDT）13:15Z
  auto r = NextEtOccurrence({9, 15, 0}, Utc(2026, 3, 6, 15, 0), false, nullptr);
  ASSERT_TRUE(r.ok());
  EXPECT_EQ(r.value(), Utc(2026, 3, 7, 14, 15));
  r = NextEtOccurrence({9, 15, 0}, Utc(2026, 3, 7, 14, 15), false, nullptr);  // 严格晚于
  ASSERT_TRUE(r.ok());
  EXPECT_EQ(r.value(), Utc(2026, 3, 8, 13, 15));
}

TEST(Unit_ARC_03, T15_NextEtOccurrenceTradingDaysOnlyAndFallBack) {
  Trace({.req = "ARC-03", .ac = "ARC-03.AC2", .ex = "EX-TM-01", .dataset = "TD-CAL-01", .type = 'U'});
  const auto cal = LoadTdCalendar();
  ASSERT_NE(cal, nullptr);
  auto r = NextEtOccurrence({9, 15, 0}, Utc(2026, 3, 6, 15, 0), true, cal.get());  // 周五 → 下周一（EDT）
  ASSERT_TRUE(r.ok());
  EXPECT_EQ(r.value(), Utc(2026, 3, 9, 13, 15));
  r = NextEtOccurrence({9, 15, 0}, Utc(2026, 10, 31, 13, 15), false, nullptr);  // 10/31 EDT → 11/1 EST
  ASSERT_TRUE(r.ok());
  EXPECT_EQ(r.value(), Utc(2026, 11, 1, 14, 15));
  r = NextEtOccurrence({9, 15, 0}, Utc(2026, 10, 30, 14, 0), true, cal.get());  // 周五 10:00 EDT → 下周一 09:15 EST
  ASSERT_TRUE(r.ok());
  EXPECT_EQ(r.value(), Utc(2026, 11, 2, 14, 15));
  r = NextEtOccurrence({9, 15, 0}, Utc(2025, 1, 8, 15, 0), true, cal.get());  // 跳过临时休市 2025-01-09
  ASSERT_TRUE(r.ok());
  EXPECT_EQ(r.value(), Utc(2025, 1, 10, 14, 15));
}

TEST(Unit_ARC_03, T16_NextEtOccurrenceErrors) {
  Trace({.req = "ARC-03", .ac = "ARC-03.AC2", .ex = "EX-TM-01", .type = 'U'});
  auto r = NextEtOccurrence({9, 15, 0}, Utc(2026, 3, 6, 15, 0), true, nullptr);
  ASSERT_FALSE(r.ok());
  EXPECT_EQ(r.error().code, ErrorCode::InvalidArgument);
  r = NextEtOccurrence({2, 30, 0}, Utc(2026, 3, 7, 8, 0), false, nullptr);  // 3/8 02:30 不存在
  ASSERT_FALSE(r.ok());
  EXPECT_EQ(r.error().code, ErrorCode::NonexistentLocalTime);
}

TEST(Unit_ARC_03, T17_DailyTimerAcrossSpringForwardNoLossNoDuplicate) {
  Trace({.req = "ARC-03,NFR-08", .ac = "ARC-03.AC2", .ex = "EX-TM-01", .rule = "§4.5 j", .type = 'U'});
  fakes::FakeClock clock(Utc(2026, 3, 5, 0, 0));
  const auto fires = RunDailyTimer(Utc(2026, 3, 5, 0, 0), Utc(2026, 3, 12, 0, 0), {9, 15, 0}, false, nullptr, clock);
  const std::vector<Fire> expected = {
      {Utc(2026, 3, 5, 14, 15), Day(2026, 3, 5)},  {Utc(2026, 3, 6, 14, 15), Day(2026, 3, 6)},
      {Utc(2026, 3, 7, 14, 15), Day(2026, 3, 7)},  {Utc(2026, 3, 8, 13, 15), Day(2026, 3, 8)},
      {Utc(2026, 3, 9, 13, 15), Day(2026, 3, 9)},  {Utc(2026, 3, 10, 13, 15), Day(2026, 3, 10)},
      {Utc(2026, 3, 11, 13, 15), Day(2026, 3, 11)},
  };
  EXPECT_EQ(fires, expected);
  EXPECT_EQ(clock.FiredCount(), 7u);
}

TEST(Unit_ARC_03, T18_DailyTimerAcrossFallBackNoLossNoDuplicate) {
  Trace({.req = "ARC-03,NFR-08", .ac = "ARC-03.AC2", .ex = "EX-TM-01", .rule = "§4.5 j", .type = 'U'});
  fakes::FakeClock clock(Utc(2026, 10, 29, 0, 0));
  const auto fires = RunDailyTimer(Utc(2026, 10, 29, 0, 0), Utc(2026, 11, 4, 0, 0), {9, 15, 0}, false, nullptr, clock);
  const std::vector<Fire> expected = {
      {Utc(2026, 10, 29, 13, 15), Day(2026, 10, 29)}, {Utc(2026, 10, 30, 13, 15), Day(2026, 10, 30)},
      {Utc(2026, 10, 31, 13, 15), Day(2026, 10, 31)}, {Utc(2026, 11, 1, 14, 15), Day(2026, 11, 1)},
      {Utc(2026, 11, 2, 14, 15), Day(2026, 11, 2)},   {Utc(2026, 11, 3, 14, 15), Day(2026, 11, 3)},
  };
  EXPECT_EQ(fires, expected);
}

TEST(Unit_ARC_03, T19_TradingDayTimerAt0400BoundaryAcrossDstSkipsWeekend) {
  // 04:00 ET（交易日切换时刻）也在两个切换日附近正确：交易日 3/5、3/6、3/9、3/10、3/11 各一次
  Trace({.req = "ARC-03", .ac = "ARC-03.AC2", .ex = "EX-TM-01", .dataset = "TD-CAL-01", .rule = "§4.5 h,§4.5 j", .type = 'U'});
  const auto cal = LoadTdCalendar();
  ASSERT_NE(cal, nullptr);
  fakes::FakeClock clock(Utc(2026, 3, 5, 0, 0));
  const auto fires = RunDailyTimer(Utc(2026, 3, 5, 0, 0), Utc(2026, 3, 12, 0, 0), {4, 0, 0}, true, cal.get(), clock);
  const std::vector<Fire> expected = {
      {Utc(2026, 3, 5, 9, 0), Day(2026, 3, 5)},  {Utc(2026, 3, 6, 9, 0), Day(2026, 3, 6)},
      {Utc(2026, 3, 9, 8, 0), Day(2026, 3, 9)},  {Utc(2026, 3, 10, 8, 0), Day(2026, 3, 10)},
      {Utc(2026, 3, 11, 8, 0), Day(2026, 3, 11)},
  };
  EXPECT_EQ(fires, expected);
}

TEST(Unit_ARC_03, T20_DailyTimerStopCancelsPendingFire) {
  Trace({.req = "ARC-03", .ac = "ARC-03.AC2", .type = 'U'});
  fakes::FakeClock clock(Utc(2026, 3, 5, 0, 0));
  int count = 0;
  EtDailyTimer timer(clock, nullptr, {9, 15, 0}, false, [&](TimestampUtc, CivilDate) { ++count; });
  EXPECT_FALSE(timer.NextFireUtc().has_value());
  ASSERT_TRUE(timer.Start().ok());
  ASSERT_TRUE(timer.NextFireUtc().has_value());
  EXPECT_EQ(*timer.NextFireUtc(), Utc(2026, 3, 5, 14, 15));
  ASSERT_TRUE(clock.AdvanceTo(Utc(2026, 3, 5, 15, 0)).ok());
  EXPECT_EQ(count, 1);
  ASSERT_TRUE(timer.NextFireUtc().has_value());
  EXPECT_EQ(*timer.NextFireUtc(), Utc(2026, 3, 6, 14, 15));
  timer.Stop();
  EXPECT_FALSE(timer.NextFireUtc().has_value());
  ASSERT_TRUE(clock.AdvanceTo(Utc(2026, 3, 8, 0, 0)).ok());
  EXPECT_EQ(count, 1);
  EXPECT_EQ(clock.PendingTimers(), 0u);
}
