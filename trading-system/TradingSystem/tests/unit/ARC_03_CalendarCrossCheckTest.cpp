/// @file ARC_03_CalendarCrossCheckTest.cpp
/// @brief ARC-03.AC3：日历与合约交易时段不一致时产生 1 条提醒（06-p0-clarifications Q-26：每次核对最多 1 条，列出全部日期；一致时 0 条）。

#include <gtest/gtest.h>

#include "FakeClock.h"
#include "FakeMiscPorts.h"
#include "FakeNotifier.h"
#include "TestHelpers.h"
#include "Trace.h"
#include "app/CalendarCrossCheck.h"
#include "domain/calendar/TradingCalendar.h"

using namespace ts;
using namespace ts::testing;

namespace {

ContractSessionHours SessionHours(CivilDate d, TimestampUtc open, TimestampUtc close) { return ContractSessionHours{d, false, open, close}; }
ContractSessionHours Closed(CivilDate d) { return ContractSessionHours{d, true, {}, {}}; }

std::vector<ContractSessionHours> ConsistentHours() {
  return {SessionHours(Day(2026, 11, 25), Utc(2026, 11, 25, 14, 30), Utc(2026, 11, 25, 21, 0)), Closed(Day(2026, 11, 26)),
          SessionHours(Day(2026, 11, 27), Utc(2026, 11, 27, 14, 30), Utc(2026, 11, 27, 18, 0)),
          SessionHours(Day(2026, 12, 24), Utc(2026, 12, 24, 14, 30), Utc(2026, 12, 24, 18, 0)), Closed(Day(2026, 12, 25))};
}

}  // namespace

TEST(Unit_ARC_03, T21_CompareWithContractHoursFindsEachMismatchedDay) {
  Trace({.req = "ARC-03", .ac = "ARC-03.AC3", .dataset = "TD-CAL-01", .type = 'U'});
  const auto cal = LoadTdCalendar();
  ASSERT_NE(cal, nullptr);
  EXPECT_TRUE(CompareWithContractHours(*cal, ConsistentHours()).empty());

  auto hours = ConsistentHours();
  hours[2] = SessionHours(Day(2026, 11, 27), Utc(2026, 11, 27, 14, 30), Utc(2026, 11, 27, 21, 0));  // 合约说 16:00 收盘
  hours[3] = Closed(Day(2026, 12, 24));                                                       // 合约说休市
  const auto m = CompareWithContractHours(*cal, hours);
  ASSERT_EQ(m.size(), 2u);
  EXPECT_EQ(m[0].etDate, Day(2026, 11, 27));
  EXPECT_EQ(m[1].etDate, Day(2026, 12, 24));
  ASSERT_TRUE(m[0].calendar.has_value());
  EXPECT_EQ(m[0].calendar->closeUtc, Utc(2026, 11, 27, 18, 0));

  const auto outOfRange = CompareWithContractHours(*cal, {SessionHours(Day(2030, 1, 2), Utc(2030, 1, 2, 14, 30), Utc(2030, 1, 2, 21, 0))});
  ASSERT_EQ(outOfRange.size(), 1u);
  EXPECT_FALSE(outOfRange[0].calendar.has_value());
}

TEST(Unit_ARC_03, T22_CrossCheckWithTwoMismatchedDaysSendsExactlyOneReminder) {
  Trace({.req = "ARC-03", .ac = "ARC-03.AC3", .dataset = "TD-CAL-01", .type = 'U'});
  const auto cal = LoadTdCalendar();
  ASSERT_NE(cal, nullptr);
  fakes::FakeClock clock(Utc(2026, 11, 20, 13, 0));
  fakes::FakeNotifier notifier;
  fakes::FakeAppEventSink events;
  app::CalendarCrossCheck check(*cal, notifier, events, clock);
  auto hours = ConsistentHours();
  hours[2] = SessionHours(Day(2026, 11, 27), Utc(2026, 11, 27, 14, 30), Utc(2026, 11, 27, 21, 0));
  hours[3] = SessionHours(Day(2026, 12, 24), Utc(2026, 12, 24, 14, 30), Utc(2026, 12, 24, 21, 0));
  const auto mismatches = check.Run(hours);
  EXPECT_EQ(mismatches.size(), 2u);
  EXPECT_EQ(notifier.Count(NotificationKind::CalendarMismatch), 1u);
  EXPECT_EQ(notifier.Sent().size(), 1u);
  EXPECT_EQ(events.Count(app::AppEventKind::CalendarMismatch), 1u);
}

TEST(Unit_ARC_03, T23_CrossCheckAllConsistentSendsNothing) {
  Trace({.req = "ARC-03", .ac = "ARC-03.AC3", .dataset = "TD-CAL-01", .type = 'U'});
  const auto cal = LoadTdCalendar();
  ASSERT_NE(cal, nullptr);
  fakes::FakeClock clock(Utc(2026, 11, 20, 13, 0));
  fakes::FakeNotifier notifier;
  fakes::FakeAppEventSink events;
  app::CalendarCrossCheck check(*cal, notifier, events, clock);
  EXPECT_TRUE(check.Run(ConsistentHours()).empty());
  EXPECT_EQ(notifier.Sent().size(), 0u);
  EXPECT_EQ(events.Events().size(), 0u);
}

TEST(Unit_ARC_03, T24_EachStartupCheckSendsItsOwnSingleReminder) {
  Trace({.req = "ARC-03", .ac = "ARC-03.AC3", .dataset = "TD-CAL-01", .type = 'U'});
  const auto cal = LoadTdCalendar();
  ASSERT_NE(cal, nullptr);
  fakes::FakeClock clock(Utc(2026, 11, 20, 13, 0));
  fakes::FakeNotifier notifier;
  fakes::FakeAppEventSink events;
  app::CalendarCrossCheck check(*cal, notifier, events, clock);
  auto hours = ConsistentHours();
  hours[1] = SessionHours(Day(2026, 11, 26), Utc(2026, 11, 26, 14, 30), Utc(2026, 11, 26, 21, 0));  // 合约说感恩节开市
  EXPECT_EQ(check.Run(hours).size(), 1u);
  EXPECT_EQ(check.Run(hours).size(), 1u);  // 再次启动仍不一致 → 再 1 条
  EXPECT_EQ(notifier.Count(NotificationKind::CalendarMismatch), 2u);
  EXPECT_EQ(events.Count(app::AppEventKind::CalendarMismatch), 2u);
}
