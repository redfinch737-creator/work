#pragma once
/// @file TestHelpers.h
/// @brief Agent4 测试辅助：构造期望值的**独立**手段（不经过被测函数，p0-worklist §10 第 2 条）。
///   - 时间：UtcMs 用 std::chrono::sys_days 直接换算毫秒（不调用被测的 MakeUtc / eastern::ToUtc）；
///   - 定点：Usd / Px / Shares / Pp 等全部用 FromRaw 常量构造（不调用被测的 Parse / FromUnits）；
///   - 十进制文本 → raw：DecimalToRaw 是测试自带的严格解析（只用于读取测试数据，位数超过精度即失败，不做取整）。
/// 读文件只用 ReadTestDataFile（TST-02③）。

#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "domain/calendar/TradingCalendar.h"
#include "domain/numeric/FixedPoint.h"
#include "domain/portfolio/PortfolioTypes.h"
#include "domain/time/Time.h"

namespace ts::testing {

/// @brief UTC 毫秒（独立计算）。
constexpr std::int64_t UtcMs(int y, unsigned mo, unsigned d, unsigned h = 0, unsigned mi = 0, unsigned s = 0,
                             unsigned ms = 0) {
  const std::chrono::sys_days days{std::chrono::year{y} / std::chrono::month{mo} / std::chrono::day{d}};
  const std::int64_t dayCount = static_cast<std::int64_t>(days.time_since_epoch().count());
  return ((dayCount * 86'400 + static_cast<std::int64_t>(h) * 3'600 + static_cast<std::int64_t>(mi) * 60 +
           static_cast<std::int64_t>(s)) *
          1'000) +
         static_cast<std::int64_t>(ms);
}

constexpr TimestampUtc Utc(int y, unsigned mo, unsigned d, unsigned h = 0, unsigned mi = 0, unsigned s = 0,
                           unsigned ms = 0) {
  return TimestampUtc::FromMs(UtcMs(y, mo, d, h, mi, s, ms));
}

constexpr CivilDate Day(int y, unsigned mo, unsigned d) {
  return CivilDate{std::chrono::year{y}, std::chrono::month{mo}, std::chrono::day{d}};
}

constexpr Duration Minutes(std::int64_t m) { return Duration{m * 60'000}; }
constexpr Duration Seconds(std::int64_t s) { return Duration{s * 1'000}; }
constexpr Duration Hours(std::int64_t h) { return Duration{h * 3'600'000}; }

// ---- 定点常量（raw 直接构造）----
constexpr Money Usd(std::int64_t dollars) { return Money::FromRaw(dollars * 10'000); }
constexpr Money UsdRaw(std::int64_t raw) { return Money::FromRaw(raw); }
constexpr Price Px(std::int64_t dollars) { return Price::FromRaw(dollars * 10'000); }
constexpr Price PxRaw(std::int64_t raw) { return Price::FromRaw(raw); }
constexpr Quantity Shares(std::int64_t n) { return Quantity::FromRaw(n * 10'000); }
constexpr Quantity SharesRaw(std::int64_t raw) { return Quantity::FromRaw(raw); }
/// @brief 百分点 → Ratio（5 → 0.05 = raw 50'000）。
constexpr Ratio Pp(std::int64_t pp) { return Ratio::FromRaw(pp * 10'000); }
constexpr Ratio RatioRaw(std::int64_t raw) { return Ratio::FromRaw(raw); }
constexpr InstrumentId Con(std::int64_t conId) { return InstrumentId{conId}; }

/// @brief 测试数据中的十进制文本 → raw（scaleDigits = 4 或 6）。不做取整：小数位多于 scaleDigits、格式错误时返回空。
std::optional<std::int64_t> DecimalToRaw(std::string_view text, int scaleDigits);

/// @brief 解析测试数据中的 "YYYY-MM-DDTHH:MM:SSZ"（独立实现，不调用被测的 ParseIso8601Utc）。
std::optional<TimestampUtc> IsoToUtc(std::string_view text);

/// @brief 读取 testdata/TD-CAL-01/nyse-exceptions-2020-2027.v1.csv 并用被测的 ParseCalendarCsv 构造 DataTradingCalendar。
/// @return 解析失败时返回 nullptr（调用方 ASSERT_NE，失败即说明 ParseCalendarCsv 未实现或有缺陷）。
std::unique_ptr<DataTradingCalendar> LoadTdCalendar();

/// @brief TD-CAL-01 v2 逐日预期表的一行。
struct TdCalRow {
  CivilDate date{};
  SessionKind kind{SessionKind::Regular};
  std::optional<TimestampUtc> openUtc;
  std::optional<TimestampUtc> closeUtc;
  bool dst{false};
};

/// @brief 读取 testdata/TD-CAL-01/td-cal-01.v2.csv（测试自带解析）。失败返回空列表。
std::vector<TdCalRow> LoadTdCalExpected();

}  // namespace ts::testing
