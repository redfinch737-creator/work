/// @file ARC_03_SupplementTest.cpp
/// @brief P0 实现阶段补充（TST-01①）：日历 CSV 与 ISO 8601 解析的格式错误分支、时间差运算。

#include <gtest/gtest.h>

#include <string>

#include "TestHelpers.h"
#include "Trace.h"
#include "domain/calendar/TradingCalendar.h"
#include "domain/time/Time.h"

using namespace ts;
using namespace ts::testing;

TEST(Unit_ARC_03, T90_CalendarCsvMalformedDateTimeAndCoverageRejected) {
  Trace({.req = "ARC-03", .ac = "ARC-03.AC1", .type = 'U'});
  const std::string head = "# nyse-calendar test, coverage 2026-01-01..2026-12-31, reviewed-by t\ndate,kind,close_et,note\n";
  const struct { std::string text; ErrorCode code; } bad[] = {
      {head + "2026-12-2x,HOLIDAY,,x\n", ErrorCode::ParseError},                    // 日期数字非法
      {head + "2026/12/25,HOLIDAY,,x\n", ErrorCode::ParseError},                    // 分隔符非法
      {head + "2026-11-27,EARLY_CLOSE,1x:00,x\n", ErrorCode::ParseError},           // close_et 数字非法
      {head + "2026-11-27,EARLY_CLOSE,13:60,x\n", ErrorCode::ParseError},           // 分钟越界
      {head + "2026-11-27,EARLY_CLOSE,24:00,x\n", ErrorCode::ParseError},           // 小时越界
      {head + "2026-11-27,EARLY_CLOSE,1300,x\n", ErrorCode::ParseError},            // 格式非 HH:MM
      {"# coverage 2026-01-01..2026-1x-31\ndate,kind,close_et,note\n", ErrorCode::ParseError},  // coverage 日期非法
      {"# coverage 2026-12-31..2026-01-01\ndate,kind,close_et,note\n", ErrorCode::ParseError},  // coverage 倒序
      {"# coverage 2026-01-01--2026-12-31\ndate,kind,close_et,note\n", ErrorCode::ParseError},  // 缺 ".."
      {"# coverage 2026-01-01..\ndate,kind,close_et,note\n", ErrorCode::ParseError},            // 太短
      {"# coverage 2026-01-01..2026-12-31\ndate,kind,close\n", ErrorCode::ParseError},          // 表头不对
  };
  for (const auto& b : bad) {
    const auto r = ParseCalendarCsv(b.text);
    ASSERT_FALSE(r.ok()) << b.text;
    EXPECT_EQ(r.error().code, b.code) << b.text;
  }
}

TEST(Unit_ARC_03, T91_ParseIso8601RejectsNonDigitFields) {
  Trace({.req = "ARC-03", .type = 'U'});
  for (const char* text : {"2026-03-09T1a:00:00Z", "2026-0x-09T10:00:00Z", "2026-03-09T10:00:00.1x3Z", "2026-03-09T10:00:00,123Z",
                           "2026-03-09 10:00:00Z", "2026-03-09T10:00:00", "2026-02-30T10:00:00Z"}) {
    const auto r = ParseIso8601Utc(text);
    EXPECT_FALSE(r.ok()) << text;
  }
  const auto ok = ParseIso8601Utc("2026-03-09T10:00:00.123Z");
  ASSERT_TRUE(ok.ok());
  EXPECT_EQ(ok.value(), Utc(2026, 3, 9, 10, 0, 0, 123));
}

TEST(Unit_ARC_03, T92_TimestampDifferenceIsDuration) {
  Trace({.req = "ARC-03", .type = 'U'});
  EXPECT_EQ(Utc(2026, 3, 9, 10, 30) - Utc(2026, 3, 9, 10, 0), Minutes(30));
  EXPECT_EQ(Utc(2026, 3, 9, 10, 0) - Utc(2026, 3, 9, 10, 30), Minutes(-30));
}

TEST(Unit_ARC_03, T93_ParseIso8601RejectsEveryMisplacedSeparatorAndField) {
  Trace({.req = "ARC-03", .type = 'U'});
  for (const char* text : {"2026x03-09T10:00:00Z", "2026-03x09T10:00:00Z", "2026-03-09T10x00:00Z", "2026-03-09T10:00x00Z",
                           "2026-03-09T10:00:00X", "20a6-03-09T10:00:00Z", "2026-03-0aT10:00:00Z", "2026-03-09T10:0a:00Z",
                           "2026-03-09T10:00:0aZ", "2026-03-09T24:00:00Z", "2026-03-09T10:60:00Z", "2026-03-09T10:00:60Z"}) {
    EXPECT_FALSE(ParseIso8601Utc(text).ok()) << text;
  }
}

TEST(Unit_ARC_03, T94_MakeUtcRejectsInvalidClockFields) {
  Trace({.req = "ARC-03", .type = 'U'});
  EXPECT_FALSE(MakeUtc(2026, 3, 9, 24).ok());
  EXPECT_FALSE(MakeUtc(2026, 3, 9, 10, 60).ok());
  EXPECT_FALSE(MakeUtc(2026, 3, 9, 10, 0, 60).ok());
  EXPECT_FALSE(MakeUtc(2026, 3, 9, 10, 0, 0, 1000).ok());
  EXPECT_TRUE(MakeUtc(2026, 3, 9, 23, 59, 59, 999).ok());
}

TEST(Unit_ARC_03, T95_CalendarCsvToleratesBlankLinesCommentsAndMissingFinalNewline) {
  Trace({.req = "ARC-03", .ac = "ARC-03.AC1", .type = 'U'});
  const auto ok = ParseCalendarCsv("# v1\n# coverage 2026-01-01..2026-12-31\n\n# 普通注释\ndate,kind,close_et,note\n\n2026-12-25,HOLIDAY,,Christmas");
  ASSERT_TRUE(ok.ok()) << ok.error().message;
  EXPECT_EQ(ok.value().versionLine, "# v1");
  ASSERT_EQ(ok.value().exceptions.size(), 1u);
  EXPECT_EQ(ok.value().exceptions[0].note, "Christmas");
  const std::string head = "# coverage 2026-01-01..2026-12-31\ndate,kind,close_et,note\n";
  const struct { std::string text; ErrorCode code; } bad[] = {
      {head + "garbage\n", ErrorCode::ParseError},                         // 没有逗号
      {head + "2026-12,25,HOLIDAY,,x\n", ErrorCode::ParseError},          // 日期长度不对
      {head + "2026-12/25,HOLIDAY,,x\n", ErrorCode::ParseError},          // 第二个分隔符
      {head + "2a26-12-25,HOLIDAY,,x\n", ErrorCode::ParseError},          // 年份非数字
      {head + "2026-11-27,EARLY_CLOSE,13-00,x\n", ErrorCode::ParseError}, // close_et 分隔符
      {head + "2026-11-27,EARLY_CLOSE,13:6x,x\n", ErrorCode::ParseError}, // close_et 分钟非数字
      {head + "2025-12-31,HOLIDAY,,x\n", ErrorCode::InvalidArgument},     // 早于 coverage
  };
  for (const auto& b : bad) {
    const auto r = ParseCalendarCsv(b.text);
    ASSERT_FALSE(r.ok()) << b.text;
    EXPECT_EQ(r.error().code, b.code) << b.text;
  }
}

TEST(Unit_ARC_03, T96_SessionOnInvalidDateRejected) {
  Trace({.req = "ARC-03", .type = 'U'});
  const auto cal = LoadTdCalendar();
  ASSERT_NE(cal, nullptr);
  const auto r = cal->SessionOn(CivilDate{std::chrono::year{2026}, std::chrono::month{2}, std::chrono::day{30}});
  ASSERT_FALSE(r.ok());
  EXPECT_EQ(r.error().code, ErrorCode::InvalidArgument);
}
