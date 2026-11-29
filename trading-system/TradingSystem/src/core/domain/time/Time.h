#pragma once
/// @file Time.h
/// @brief 时间类型与美东时间换算（ARC-03、§4.5 h/j）。
///
/// 规则：
/// - 内部一律存 UTC：TimestampUtc = 自 1970-01-01T00:00:00Z 起的毫秒数（ARC-03）。
/// - 交易日按美东时间（America/New_York，含夏令时）。**不依赖操作系统时区库**：美东夏令时规则内置
///   （2007 年起：3 月第 2 个周日 02:00 → 11 月第 1 个周日 02:00；2000–2006：4 月第 1 个周日 → 10 月最后一个周日），
///   这样 Windows / Linux、不同电脑时区（孟军在美中时区）下结果一致（NFR-04 可复现）。
/// - "交易日"边界统一为美东 04:00（ARC-03、§4.5 h）：单日累计额、单日亏损、日志切分都用它。
/// - 业务时长一律由 IClock 驱动（NFR-08），本文件只做纯换算。

#include <chrono>
#include <compare>
#include <cstdint>
#include <string>
#include <string_view>

#include "domain/common/Result.h"

namespace ts {

using Duration = std::chrono::milliseconds;
using CivilDate = std::chrono::year_month_day;  ///< 日历日期（不带时区语义；调用方说明它是美东日期还是 UTC 日期）

/// @brief UTC 时间点，毫秒精度。
struct TimestampUtc {
  std::int64_t msSinceEpoch{0};

  static constexpr TimestampUtc FromMs(std::int64_t ms) noexcept { return TimestampUtc{ms}; }
  friend constexpr auto operator<=>(const TimestampUtc&, const TimestampUtc&) noexcept = default;
  friend constexpr bool operator==(const TimestampUtc&, const TimestampUtc&) noexcept = default;

  friend constexpr TimestampUtc operator+(TimestampUtc t, Duration d) noexcept { return {t.msSinceEpoch + d.count()}; }
  friend constexpr TimestampUtc operator-(TimestampUtc t, Duration d) noexcept { return {t.msSinceEpoch - d.count()}; }
  friend constexpr Duration operator-(TimestampUtc a, TimestampUtc b) noexcept { return Duration{a.msSinceEpoch - b.msSinceEpoch}; }
};

/// @brief 构造 UTC 时间点（测试与数据解析常用）。@return 不检查日期合法性以外的内容；非法日期返回 InvalidArgument。
Result<TimestampUtc> MakeUtc(int year, unsigned month, unsigned day, unsigned hour = 0, unsigned minute = 0,
                             unsigned second = 0, unsigned millisecond = 0);

/// @brief ISO-8601 UTC 文本，固定格式 "YYYY-MM-DDTHH:MM:SS.mmmZ"（NFR-04 规范化导出、日志）。
std::string ToIso8601(TimestampUtc t);

/// @brief 解析 "YYYY-MM-DDTHH:MM:SSZ" 或 "YYYY-MM-DDTHH:MM:SS.mmmZ"（只接受 Z 结尾的 UTC）。@return 失败 ParseError
Result<TimestampUtc> ParseIso8601Utc(std::string_view text);

/// @brief 美东本地时间（墙上时间）。
struct EtDateTime {
  CivilDate date{};
  unsigned hour{0};
  unsigned minute{0};
  unsigned second{0};
  unsigned millisecond{0};
  friend constexpr bool operator==(const EtDateTime&, const EtDateTime&) noexcept = default;
};

/// @brief 美东一天中的时刻（如 10:00 定期触发、09:15 开盘前检查、04:00 交易日切换）。
struct EtTimeOfDay {
  unsigned hour{0};
  unsigned minute{0};
  unsigned second{0};
  friend constexpr auto operator<=>(const EtTimeOfDay&, const EtTimeOfDay&) noexcept = default;
};

/// @brief 本地时间不存在 / 重复时的处理方式。业务定时器（04:00、09:15、10:00、收盘相关时刻）都不落在 01:00–03:00，
///        因此默认 Reject；只有测试与特殊工具会用 Earlier / Later。
enum class LocalTimePolicy { Reject, Earlier, Later };

namespace eastern {

/// @brief 该 UTC 时刻美东是否处于夏令时（EDT, UTC−4）。否则为 EST（UTC−5）。@ex EX-TM-01
bool IsDaylightTime(TimestampUtc t);

/// @brief UTC → 美东墙上时间。@req ARC-03 @ex EX-TM-01
EtDateTime FromUtc(TimestampUtc t);

/// @brief 美东墙上时间 → UTC。
/// @return 失败：NonexistentLocalTime（春季跳过的 02:00–02:59）/ AmbiguousLocalTime（秋季重复的 01:00–01:59，policy=Reject 时）；
///         InvalidArgument（非法日期）
/// @req ARC-03, §4.5 j @ex EX-TM-01
Result<TimestampUtc> ToUtc(const EtDateTime& local, LocalTimePolicy policy = LocalTimePolicy::Reject);

/// @brief 某美东日期的某时刻 → UTC（ToUtc 的便捷形式）。
Result<TimestampUtc> ToUtc(CivilDate etDate, EtTimeOfDay tod, LocalTimePolicy policy = LocalTimePolicy::Reject);

/// @brief UTC 时刻所属的"交易日"日期：美东 04:00 起算（ARC-03、§4.5 h）。
/// @return 例如美东 2026-03-09 03:59 → 2026-03-08；04:00 → 2026-03-09。注意：返回的是日历日期，不代表该日开市。
/// @req ARC-03, §4.5 h @ex EX-TM-04（P3a 使用）
CivilDate TradingDayKeyOf(TimestampUtc t);

/// @brief 交易日切换时刻（美东 04:00，§4.6，不可运行中修改）。
inline constexpr EtTimeOfDay kTradingDayBoundary{4, 0, 0};

}  // namespace eastern

}  // namespace ts
