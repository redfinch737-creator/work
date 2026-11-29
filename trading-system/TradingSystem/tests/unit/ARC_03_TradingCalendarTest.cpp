/// @file ARC_03_TradingCalendarTest.cpp
/// @brief ARC-03.AC1：TD-CAL-01 指定 7 个日期（及 2020–2027 全部日期）的开收盘 UTC 与数据集一致；EX-TM-01（夏令时）、EX-TM-03（节假日 / 临时休市）。
///        被测：ParseCalendarCsv + DataTradingCalendar（输入 = TD-CAL-01/nyse-exceptions-2020-2027.v1.csv）；
///        预期：TD-CAL-01/td-cal-01.v2.csv（逐日 UTC 预期表，生成脚本与两份独立来源核对见 TD-CAL-01/README.md）。

#include <gtest/gtest.h>

#include <map>

#include "TestHelpers.h"
#include "Trace.h"
#include "domain/calendar/TradingCalendar.h"

using namespace ts;
using namespace ts::testing;

namespace {

std::map<std::int64_t, TdCalRow> ExpectedByDay() {
  std::map<std::int64_t, TdCalRow> m;
  for (const auto& r : LoadTdCalExpected()) m[std::chrono::sys_days(r.date).time_since_epoch().count()] = r;
  return m;
}

void ExpectSessionMatches(const ITradingCalendar& cal, const TdCalRow& exp) {
  const auto s = cal.SessionOn(exp.date);
  ASSERT_TRUE(s.ok()) << s.error().message;
  EXPECT_EQ(s.value().etDate, exp.date);
  EXPECT_EQ(s.value().kind, exp.kind) << static_cast<int>(exp.kind);
  if (exp.openUtc) {
    EXPECT_TRUE(s.value().IsOpenDay());
    EXPECT_EQ(s.value().openUtc, *exp.openUtc);
    EXPECT_EQ(s.value().closeUtc, *exp.closeUtc);
  } else {
    EXPECT_FALSE(s.value().IsOpenDay());
  }
}

}  // namespace

TEST(Unit_ARC_03, T06_SevenAcceptanceDatesMatchTdCal01) {
  Trace({.req = "ARC-03", .ac = "ARC-03.AC1", .ex = "EX-TM-01,EX-TM-03", .dataset = "TD-CAL-01", .type = 'U'});
  const auto cal = LoadTdCalendar();
  ASSERT_NE(cal, nullptr) << "ParseCalendarCsv 未能解析 TD-CAL-01 输入";
  const auto expected = ExpectedByDay();
  ASSERT_EQ(expected.size(), 2922u) << "TD-CAL-01 v2 应为 2020-01-01..2027-12-31 每日一行";
  const CivilDate dates[] = {Day(2026, 3, 6), Day(2026, 3, 9), Day(2026, 10, 30), Day(2026, 11, 2),
                             Day(2026, 11, 27), Day(2026, 12, 24), Day(2025, 1, 9)};
  for (const auto& d : dates) {
    SCOPED_TRACE(std::to_string(static_cast<int>(d.year())) + "-" + std::to_string(static_cast<unsigned>(d.month())) +
                 "-" + std::to_string(static_cast<unsigned>(d.day())));
    const auto it = expected.find(std::chrono::sys_days(d).time_since_epoch().count());
    ASSERT_NE(it, expected.end());
    ExpectSessionMatches(*cal, it->second);
  }
  // 再用常量直接核对（不依赖预期表本身）
  const auto nov27 = cal->SessionOn(Day(2026, 11, 27));
  ASSERT_TRUE(nov27.ok());
  EXPECT_EQ(nov27.value().kind, SessionKind::EarlyClose);
  EXPECT_EQ(nov27.value().closeUtc, Utc(2026, 11, 27, 18, 0));
  const auto mar9 = cal->SessionOn(Day(2026, 3, 9));
  ASSERT_TRUE(mar9.ok());
  EXPECT_EQ(mar9.value().openUtc, Utc(2026, 3, 9, 13, 30));
  EXPECT_EQ(mar9.value().closeUtc, Utc(2026, 3, 9, 20, 0));
  const auto jan9 = cal->SessionOn(Day(2025, 1, 9));
  ASSERT_TRUE(jan9.ok());
  EXPECT_EQ(jan9.value().kind, SessionKind::SpecialClosure);
}

TEST(Unit_ARC_03, T07_EveryDay2020To2027MatchesTdCal01) {
  Trace({.req = "ARC-03", .ac = "ARC-03.AC1", .ex = "EX-TM-01,EX-TM-03", .dataset = "TD-CAL-01", .type = 'U'});
  const auto cal = LoadTdCalendar();
  ASSERT_NE(cal, nullptr);
  const auto rows = LoadTdCalExpected();
  ASSERT_EQ(rows.size(), 2922u);
  int mismatches = 0;
  for (const auto& r : rows) {
    const auto s = cal->SessionOn(r.date);
    const bool ok = s.ok() && s.value().kind == r.kind &&
                    (!r.openUtc || (s.value().openUtc == *r.openUtc && s.value().closeUtc == *r.closeUtc));
    if (!ok && ++mismatches <= 5) ADD_FAILURE() << "mismatch at day " << std::chrono::sys_days(r.date).time_since_epoch().count();
  }
  EXPECT_EQ(mismatches, 0);
}

TEST(Unit_ARC_03, T08_IsWithinRthUsesHalfOpenInterval) {
  Trace({.req = "ARC-03,PF-06", .ac = "ARC-03.AC1", .ex = "EX-TM-03", .dataset = "TD-CAL-01", .type = 'U'});
  const auto cal = LoadTdCalendar();
  ASSERT_NE(cal, nullptr);
  const struct { TimestampUtc t; bool rth; } cases[] = {
      {Utc(2026, 3, 9, 13, 29, 59, 999), false}, {Utc(2026, 3, 9, 13, 30), true},  {Utc(2026, 3, 9, 19, 59, 59, 999), true},
      {Utc(2026, 3, 9, 20, 0), false},           {Utc(2026, 11, 27, 17, 59), true}, {Utc(2026, 11, 27, 18, 0), false},
      {Utc(2025, 1, 9, 15, 0), false},           {Utc(2026, 3, 7, 15, 0), false},   {Utc(2026, 11, 26, 15, 0), false},
  };
  for (const auto& c : cases) {
    const auto r = cal->IsWithinRth(c.t);
    ASSERT_TRUE(r.ok()) << ToIso8601(c.t);
    EXPECT_EQ(r.value(), c.rth) << c.t.msSinceEpoch;
  }
  const auto td = cal->IsTradingDay(Day(2025, 1, 9));
  ASSERT_TRUE(td.ok());
  EXPECT_FALSE(td.value());
  const auto td2 = cal->IsTradingDay(Day(2026, 12, 24));
  ASSERT_TRUE(td2.ok());
  EXPECT_TRUE(td2.value());
}

TEST(Unit_ARC_03, T09_NextAndPreviousTradingSessionSkipClosures) {
  Trace({.req = "ARC-03,PF-06", .ac = "ARC-03.AC1", .ex = "EX-TM-03", .dataset = "TD-CAL-01", .rule = "§4.5 i", .type = 'U'});
  const auto cal = LoadTdCalendar();
  ASSERT_NE(cal, nullptr);
  auto n = cal->NextTradingSession(Day(2025, 1, 8));
  ASSERT_TRUE(n.ok());
  EXPECT_EQ(n.value().etDate, Day(2025, 1, 10));
  n = cal->NextTradingSession(Day(2026, 11, 25));
  ASSERT_TRUE(n.ok());
  EXPECT_EQ(n.value().etDate, Day(2026, 11, 27));
  EXPECT_EQ(n.value().closeUtc, Utc(2026, 11, 27, 18, 0));
  n = cal->NextTradingSession(Day(2026, 3, 6));
  ASSERT_TRUE(n.ok());
  EXPECT_EQ(n.value().etDate, Day(2026, 3, 9));
  EXPECT_EQ(n.value().openUtc, Utc(2026, 3, 9, 13, 30));
  auto p = cal->PreviousTradingSession(Day(2026, 3, 9));
  ASSERT_TRUE(p.ok());
  EXPECT_EQ(p.value().etDate, Day(2026, 3, 6));
  p = cal->PreviousTradingSession(Day(2026, 1, 2));
  ASSERT_TRUE(p.ok());
  EXPECT_EQ(p.value().etDate, Day(2025, 12, 31));
}

TEST(Unit_ARC_03, T10_NextOpenAfterIsStrictlyLater) {
  Trace({.req = "ARC-03,PF-20", .ac = "ARC-03.AC1", .dataset = "TD-CAL-01", .type = 'U'});
  const auto cal = LoadTdCalendar();
  ASSERT_NE(cal, nullptr);
  auto o = cal->NextOpenAfter(Utc(2026, 3, 6, 21, 0));
  ASSERT_TRUE(o.ok());
  EXPECT_EQ(o.value().openUtc, Utc(2026, 3, 9, 13, 30));
  o = cal->NextOpenAfter(Utc(2026, 3, 9, 13, 30));
  ASSERT_TRUE(o.ok());
  EXPECT_EQ(o.value().openUtc, Utc(2026, 3, 10, 13, 30));
  o = cal->NextOpenAfter(Utc(2026, 3, 9, 13, 29, 59, 999));
  ASSERT_TRUE(o.ok());
  EXPECT_EQ(o.value().openUtc, Utc(2026, 3, 9, 13, 30));
  o = cal->NextOpenAfter(Utc(2026, 11, 27, 18, 0));
  ASSERT_TRUE(o.ok());
  EXPECT_EQ(o.value().openUtc, Utc(2026, 11, 30, 14, 30));
}

TEST(Unit_ARC_03, T11_SessionContainingUsesEasternCalendarDate) {
  Trace({.req = "ARC-03", .ac = "ARC-03.AC1", .ex = "EX-TM-01", .dataset = "TD-CAL-01", .type = 'U'});
  const auto cal = LoadTdCalendar();
  ASSERT_NE(cal, nullptr);
  auto s = cal->SessionContaining(Utc(2026, 3, 9, 3, 30));  // 23:30 EDT 3/8（周日）
  ASSERT_TRUE(s.ok());
  EXPECT_EQ(s.value().etDate, Day(2026, 3, 8));
  EXPECT_EQ(s.value().kind, SessionKind::Weekend);
  s = cal->SessionContaining(Utc(2026, 3, 9, 15, 0));
  ASSERT_TRUE(s.ok());
  EXPECT_EQ(s.value().etDate, Day(2026, 3, 9));
  EXPECT_EQ(s.value().kind, SessionKind::Regular);
}

TEST(Unit_ARC_03, T12_QueriesOutsideCoverageReturnCalendarOutOfRange) {
  Trace({.req = "ARC-03", .ac = "ARC-03.AC1", .dataset = "TD-CAL-01", .type = 'U'});
  const auto cal = LoadTdCalendar();
  ASSERT_NE(cal, nullptr);
  EXPECT_EQ(cal->FirstDate(), Day(2020, 1, 1));
  EXPECT_EQ(cal->LastDate(), Day(2027, 12, 31));
  auto s = cal->SessionOn(Day(2019, 12, 31));
  ASSERT_FALSE(s.ok());
  EXPECT_EQ(s.error().code, ErrorCode::CalendarOutOfRange);
  s = cal->SessionOn(Day(2028, 1, 3));
  ASSERT_FALSE(s.ok());
  EXPECT_EQ(s.error().code, ErrorCode::CalendarOutOfRange);
  const auto n = cal->NextTradingSession(Day(2027, 12, 31));
  ASSERT_FALSE(n.ok());
  EXPECT_EQ(n.error().code, ErrorCode::CalendarOutOfRange);
  const auto r = cal->IsWithinRth(Utc(2030, 1, 2, 15, 0));
  ASSERT_FALSE(r.ok());
  EXPECT_EQ(r.error().code, ErrorCode::CalendarOutOfRange);
}

TEST(Unit_ARC_03, T13_ParseCalendarCsvValidatesContent) {
  Trace({.req = "ARC-03", .ac = "ARC-03.AC1", .type = 'U'});
  const std::string head = "# nyse-calendar test, coverage 2026-01-01..2026-12-31, reviewed-by t\ndate,kind,close_et,note\n";
  {
    const auto ok = ParseCalendarCsv(head + "2026-11-27,EARLY_CLOSE,13:00,Day after Thanksgiving\r\n2026-12-25,HOLIDAY,,Christmas\n");
    ASSERT_TRUE(ok.ok()) << ok.error().message;
    EXPECT_EQ(ok.value().firstDate, Day(2026, 1, 1));
    EXPECT_EQ(ok.value().lastDate, Day(2026, 12, 31));
    ASSERT_EQ(ok.value().exceptions.size(), 2u);
    EXPECT_EQ(ok.value().exceptions[0].kind, SessionKind::EarlyClose);
    ASSERT_TRUE(ok.value().exceptions[0].closeEt.has_value());
    EXPECT_EQ(*ok.value().exceptions[0].closeEt, (EtTimeOfDay{13, 0, 0}));
  }
  const struct { std::string text; ErrorCode code; } bad[] = {
      {"date,kind,close_et,note\n2026-12-25,HOLIDAY,,x\n", ErrorCode::InvalidArgument},             // 缺 coverage
      {head + "2026-11-27,EARLY_CLOSE,,x\n", ErrorCode::InvalidArgument},                           // 提前收盘缺 close_et
      {head + "2026-12-25,HOLIDAY,13:00,x\n", ErrorCode::InvalidArgument},                          // 非提前收盘却填了 close_et
      {head + "2026-12-25,HOLIDAY,,x\n2026-12-25,HOLIDAY,,y\n", ErrorCode::InvalidArgument},        // 重复日期
      {head + "2027-01-01,HOLIDAY,,x\n", ErrorCode::InvalidArgument},                               // 超出 coverage
      {head + "2026-12-25,HOLIDAY\n", ErrorCode::ParseError},                                       // 列数不对
      {head + "2026-13-25,HOLIDAY,,x\n", ErrorCode::ParseError},                                    // 日期非法
      {head + "2026-12-25,FESTIVAL,,x\n", ErrorCode::ParseError},                                   // 未知 kind
  };
  for (const auto& b : bad) {
    const auto r = ParseCalendarCsv(b.text);
    ASSERT_FALSE(r.ok()) << b.text;
    EXPECT_EQ(r.error().code, b.code) << b.text;
  }
}
