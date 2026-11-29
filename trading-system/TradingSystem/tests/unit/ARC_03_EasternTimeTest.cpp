/// @file ARC_03_EasternTimeTest.cpp
/// @brief ARC-03 美东时间换算（内置 DST 规则，不依赖系统时区）、交易日 04:00 边界（§4.5 h）、ISO-8601 文本（NFR-04）。
///        期望 UTC 毫秒由 TestHelpers::UtcMs（std::chrono::sys_days）独立计算。

#include <gtest/gtest.h>

#include "TestHelpers.h"
#include "Trace.h"
#include "domain/time/Time.h"

using namespace ts;
using namespace ts::testing;

namespace {

EtDateTime Et(int y, unsigned mo, unsigned d, unsigned h, unsigned mi, unsigned s = 0, unsigned ms = 0) {
  return EtDateTime{Day(y, mo, d), h, mi, s, ms};
}

}  // namespace

TEST(Unit_ARC_03, T01_DaylightTimeSwitchesAtTwoAmLocal) {
  Trace({.req = "ARC-03", .ac = "ARC-03.AC1", .ex = "EX-TM-01", .type = 'U'});
  // 2026-03-08 02:00 EST = 07:00Z 起为 EDT
  EXPECT_FALSE(eastern::IsDaylightTime(Utc(2026, 3, 8, 6, 59, 59, 999)));
  EXPECT_TRUE(eastern::IsDaylightTime(Utc(2026, 3, 8, 7, 0, 0)));
  // 2026-11-01 02:00 EDT = 06:00Z 起为 EST
  EXPECT_TRUE(eastern::IsDaylightTime(Utc(2026, 11, 1, 5, 59, 59, 999)));
  EXPECT_FALSE(eastern::IsDaylightTime(Utc(2026, 11, 1, 6, 0, 0)));
  // 2000–2006 规则：4 月第 1 个周日 → 10 月最后一个周日
  EXPECT_FALSE(eastern::IsDaylightTime(Utc(2006, 3, 13, 15, 0)));  // 2007 规则下已是 EDT，2006 规则下仍为 EST
  EXPECT_TRUE(eastern::IsDaylightTime(Utc(2006, 4, 3, 15, 0)));
  EXPECT_TRUE(eastern::IsDaylightTime(Utc(2006, 10, 28, 15, 0)));
  EXPECT_FALSE(eastern::IsDaylightTime(Utc(2006, 10, 30, 15, 0)));
}

TEST(Unit_ARC_03, T02_FromUtcGivesEasternWallClock) {
  Trace({.req = "ARC-03", .ac = "ARC-03.AC1", .ex = "EX-TM-01", .type = 'U'});
  EXPECT_EQ(eastern::FromUtc(Utc(2026, 3, 9, 13, 30)), Et(2026, 3, 9, 9, 30));
  EXPECT_EQ(eastern::FromUtc(Utc(2026, 3, 6, 14, 30)), Et(2026, 3, 6, 9, 30));
  EXPECT_EQ(eastern::FromUtc(Utc(2026, 11, 1, 5, 30)), Et(2026, 11, 1, 1, 30));  // 01:30 EDT
  EXPECT_EQ(eastern::FromUtc(Utc(2026, 11, 1, 6, 30)), Et(2026, 11, 1, 1, 30));  // 01:30 EST（重复的一小时）
  EXPECT_EQ(eastern::FromUtc(Utc(2026, 3, 8, 7, 0)), Et(2026, 3, 8, 3, 0));      // 02:00 跳到 03:00
  EXPECT_EQ(eastern::FromUtc(Utc(2026, 1, 1, 4, 59, 59, 999)), Et(2025, 12, 31, 23, 59, 59, 999));
}

TEST(Unit_ARC_03, T03_ToUtcHandlesNonexistentAndAmbiguousLocalTimes) {
  Trace({.req = "ARC-03", .ac = "ARC-03.AC1", .ex = "EX-TM-01", .rule = "§4.5 j", .type = 'U'});
  auto r = eastern::ToUtc(Et(2026, 3, 9, 9, 30));
  ASSERT_TRUE(r.ok());
  EXPECT_EQ(r.value(), Utc(2026, 3, 9, 13, 30));
  r = eastern::ToUtc(Day(2026, 11, 2), EtTimeOfDay{9, 30, 0});
  ASSERT_TRUE(r.ok());
  EXPECT_EQ(r.value(), Utc(2026, 11, 2, 14, 30));

  r = eastern::ToUtc(Et(2026, 3, 8, 2, 30));
  ASSERT_FALSE(r.ok());
  EXPECT_EQ(r.error().code, ErrorCode::NonexistentLocalTime);

  r = eastern::ToUtc(Et(2026, 11, 1, 1, 30));
  ASSERT_FALSE(r.ok());
  EXPECT_EQ(r.error().code, ErrorCode::AmbiguousLocalTime);
  r = eastern::ToUtc(Et(2026, 11, 1, 1, 30), LocalTimePolicy::Earlier);
  ASSERT_TRUE(r.ok());
  EXPECT_EQ(r.value(), Utc(2026, 11, 1, 5, 30));
  r = eastern::ToUtc(Et(2026, 11, 1, 1, 30), LocalTimePolicy::Later);
  ASSERT_TRUE(r.ok());
  EXPECT_EQ(r.value(), Utc(2026, 11, 1, 6, 30));

  r = eastern::ToUtc(Et(2026, 2, 30, 9, 30));
  ASSERT_FALSE(r.ok());
  EXPECT_EQ(r.error().code, ErrorCode::InvalidArgument);

  r = eastern::ToUtc(Et(2006, 4, 3, 9, 30));  // 2006 规则：已是 EDT
  ASSERT_TRUE(r.ok());
  EXPECT_EQ(r.value(), Utc(2006, 4, 3, 13, 30));
}

TEST(Unit_ARC_03, T04_TradingDayBoundaryIsFourAmEastern) {
  Trace({.req = "ARC-03", .ac = "ARC-03.AC1", .rule = "§4.5 h", .type = 'U'});
  EXPECT_EQ(eastern::kTradingDayBoundary, (EtTimeOfDay{4, 0, 0}));
  // 夏令时：04:00 EDT = 08:00Z
  EXPECT_EQ(eastern::TradingDayKeyOf(Utc(2026, 3, 9, 7, 59, 59, 999)), Day(2026, 3, 8));
  EXPECT_EQ(eastern::TradingDayKeyOf(Utc(2026, 3, 9, 8, 0, 0)), Day(2026, 3, 9));
  // 冬令时：04:00 EST = 09:00Z
  EXPECT_EQ(eastern::TradingDayKeyOf(Utc(2026, 11, 2, 8, 59, 59, 999)), Day(2026, 11, 1));
  EXPECT_EQ(eastern::TradingDayKeyOf(Utc(2026, 11, 2, 9, 0, 0)), Day(2026, 11, 2));
  // 收盘后到午夜仍属当日
  EXPECT_EQ(eastern::TradingDayKeyOf(Utc(2026, 3, 10, 3, 30)), Day(2026, 3, 9));  // 23:30 EDT 3/9
}

TEST(Unit_ARC_03, T05_MakeUtcAndIso8601RoundTrip) {
  Trace({.req = "ARC-03,NFR-04", .ac = "ARC-03.AC1,NFR-04.AC1", .type = 'U'});
  auto m = MakeUtc(2026, 3, 9, 13, 30);
  ASSERT_TRUE(m.ok());
  EXPECT_EQ(m.value(), Utc(2026, 3, 9, 13, 30));
  m = MakeUtc(2026, 2, 30);
  ASSERT_FALSE(m.ok());
  EXPECT_EQ(m.error().code, ErrorCode::InvalidArgument);

  EXPECT_EQ(ToIso8601(Utc(2026, 3, 9, 13, 30)), "2026-03-09T13:30:00.000Z");
  EXPECT_EQ(ToIso8601(Utc(2026, 12, 24, 18, 0, 0, 7)), "2026-12-24T18:00:00.007Z");
  EXPECT_EQ(ToIso8601(TimestampUtc::FromMs(0)), "1970-01-01T00:00:00.000Z");

  auto p = ParseIso8601Utc("2026-03-09T13:30:00Z");
  ASSERT_TRUE(p.ok());
  EXPECT_EQ(p.value(), Utc(2026, 3, 9, 13, 30));
  p = ParseIso8601Utc("2026-03-09T13:30:00.250Z");
  ASSERT_TRUE(p.ok());
  EXPECT_EQ(p.value(), Utc(2026, 3, 9, 13, 30, 0, 250));
  for (const char* bad : {"2026-03-09T13:30:00+00:00", "2026-03-09 13:30:00Z", "2026-03-09", "", "2026-13-01T00:00:00Z"}) {
    const auto b = ParseIso8601Utc(bad);
    ASSERT_FALSE(b.ok()) << bad;
    EXPECT_EQ(b.error().code, ErrorCode::ParseError) << bad;
  }
}
