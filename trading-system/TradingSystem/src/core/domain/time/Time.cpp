#include "domain/time/Time.h"

#include <string>

namespace ts {

namespace {

using std::chrono::days;
using std::chrono::sys_days;

constexpr std::int64_t kMsPerSecond = 1'000;
constexpr std::int64_t kMsPerMinute = 60 * kMsPerSecond;
constexpr std::int64_t kMsPerHour = 60 * kMsPerMinute;
constexpr std::int64_t kMsPerDay = 24 * kMsPerHour;

/// 向负无穷取整的除法（时间戳可为负）。
constexpr std::int64_t FloorDiv(std::int64_t a, std::int64_t b) noexcept {
  const std::int64_t q = a / b;
  return (a % b != 0 && (a < 0) != (b < 0)) ? q - 1 : q;
}

std::int64_t DaysSinceEpoch(CivilDate d) noexcept { return sys_days(d).time_since_epoch().count(); }
CivilDate DateFromDays(std::int64_t dayCount) noexcept { return CivilDate{sys_days{days{dayCount}}}; }

bool ValidClock(unsigned h, unsigned mi, unsigned s, unsigned ms) noexcept { return h < 24 && mi < 60 && s < 60 && ms < 1000; }

std::int64_t LocalMs(CivilDate d, unsigned h, unsigned mi, unsigned s, unsigned ms) noexcept {
  return DaysSinceEpoch(d) * kMsPerDay + static_cast<std::int64_t>(h) * kMsPerHour + static_cast<std::int64_t>(mi) * kMsPerMinute +
         static_cast<std::int64_t>(s) * kMsPerSecond + static_cast<std::int64_t>(ms);
}

/// 该年美东夏令时的 [开始, 结束) UTC 毫秒（ARC-03：规则内置，不依赖系统时区库）。
/// 2007 年起：3 月第 2 个周日 02:00 EST（= 07:00Z）→ 11 月第 1 个周日 02:00 EDT（= 06:00Z）；
/// 2006 年及以前：4 月第 1 个周日 → 10 月最后一个周日。
void DstBounds(int year, std::int64_t& startMs, std::int64_t& endMs) noexcept {
  using namespace std::chrono;
  const std::chrono::year y{year};
  sys_days start{};
  sys_days end{};
  if (year >= 2007) {
    start = sys_days{y / March / Sunday[2]};
    end = sys_days{y / November / Sunday[1]};
  } else {
    start = sys_days{y / April / Sunday[1]};
    end = sys_days{y / October / Sunday[last]};
  }
  startMs = start.time_since_epoch().count() * kMsPerDay + 7 * kMsPerHour;
  endMs = end.time_since_epoch().count() * kMsPerDay + 6 * kMsPerHour;
}

std::string Pad(std::int64_t v, std::size_t width) {
  std::string s = std::to_string(v);
  if (s.size() < width) s.insert(0, width - s.size(), '0');
  return s;
}

bool ParseFixedDigits(std::string_view s, std::size_t pos, std::size_t len, unsigned& out) noexcept {
  unsigned v = 0;
  for (std::size_t i = pos; i < pos + len; ++i) {
    const char c = s[i];
    if (c < '0' || c > '9') return false;
    v = v * 10U + static_cast<unsigned>(c - '0');
  }
  out = v;
  return true;
}

}  // namespace

Result<TimestampUtc> MakeUtc(int year, unsigned month, unsigned day, unsigned hour, unsigned minute, unsigned second,
                             unsigned millisecond) {
  const CivilDate d{std::chrono::year{year}, std::chrono::month{month}, std::chrono::day{day}};
  if (!d.ok() || !ValidClock(hour, minute, second, millisecond)) {
    return MakeError(ErrorCode::InvalidArgument, "MakeUtc: invalid date or time");
  }
  return TimestampUtc::FromMs(LocalMs(d, hour, minute, second, millisecond));
}

std::string ToIso8601(TimestampUtc t) {
  const std::int64_t dayCount = FloorDiv(t.msSinceEpoch, kMsPerDay);
  const std::int64_t msOfDay = t.msSinceEpoch - dayCount * kMsPerDay;
  const CivilDate d = DateFromDays(dayCount);
  return Pad(static_cast<int>(d.year()), 4) + "-" + Pad(static_cast<unsigned>(d.month()), 2) + "-" +
         Pad(static_cast<unsigned>(d.day()), 2) + "T" + Pad(msOfDay / kMsPerHour, 2) + ":" +
         Pad(msOfDay % kMsPerHour / kMsPerMinute, 2) + ":" + Pad(msOfDay % kMsPerMinute / kMsPerSecond, 2) + "." +
         Pad(msOfDay % kMsPerSecond, 3) + "Z";
}

Result<TimestampUtc> ParseIso8601Utc(std::string_view text) {
  // "YYYY-MM-DDTHH:MM:SSZ"（20）或 "YYYY-MM-DDTHH:MM:SS.mmmZ"（24）
  const auto bad = [&] { return MakeError(ErrorCode::ParseError, "ParseIso8601Utc: " + std::string(text)); };
  const bool withMs = text.size() == 24;
  if (text.size() != 20 && !withMs) return bad();
  if (text[4] != '-' || text[7] != '-' || text[10] != 'T' || text[13] != ':' || text[16] != ':' || text.back() != 'Z') return bad();
  unsigned y = 0, mo = 0, d = 0, h = 0, mi = 0, s = 0, ms = 0;
  if (!ParseFixedDigits(text, 0, 4, y) || !ParseFixedDigits(text, 5, 2, mo) || !ParseFixedDigits(text, 8, 2, d) ||
      !ParseFixedDigits(text, 11, 2, h) || !ParseFixedDigits(text, 14, 2, mi) || !ParseFixedDigits(text, 17, 2, s)) {
    return bad();
  }
  if (withMs && (text[19] != '.' || !ParseFixedDigits(text, 20, 3, ms))) return bad();
  const auto t = MakeUtc(static_cast<int>(y), mo, d, h, mi, s, ms);
  if (!t) return bad();
  return t.value();
}

namespace eastern {

bool IsDaylightTime(TimestampUtc t) {
  const CivilDate utcDate = DateFromDays(FloorDiv(t.msSinceEpoch, kMsPerDay));
  std::int64_t start = 0;
  std::int64_t end = 0;
  DstBounds(static_cast<int>(utcDate.year()), start, end);
  return t.msSinceEpoch >= start && t.msSinceEpoch < end;
}

EtDateTime FromUtc(TimestampUtc t) {
  const std::int64_t offset = IsDaylightTime(t) ? -4 * kMsPerHour : -5 * kMsPerHour;
  const std::int64_t local = t.msSinceEpoch + offset;
  const std::int64_t dayCount = FloorDiv(local, kMsPerDay);
  const std::int64_t msOfDay = local - dayCount * kMsPerDay;
  EtDateTime et;
  et.date = DateFromDays(dayCount);
  et.hour = static_cast<unsigned>(msOfDay / kMsPerHour);
  et.minute = static_cast<unsigned>(msOfDay % kMsPerHour / kMsPerMinute);
  et.second = static_cast<unsigned>(msOfDay % kMsPerMinute / kMsPerSecond);
  et.millisecond = static_cast<unsigned>(msOfDay % kMsPerSecond);
  return et;
}

Result<TimestampUtc> ToUtc(const EtDateTime& local, LocalTimePolicy policy) {
  if (!local.date.ok() || !ValidClock(local.hour, local.minute, local.second, local.millisecond)) {
    return MakeError(ErrorCode::InvalidArgument, "eastern::ToUtc: invalid date or time");
  }
  const std::int64_t ms = LocalMs(local.date, local.hour, local.minute, local.second, local.millisecond);
  const TimestampUtc asEdt = TimestampUtc::FromMs(ms + 4 * kMsPerHour);  // 较早的 UTC 解释
  const TimestampUtc asEst = TimestampUtc::FromMs(ms + 5 * kMsPerHour);  // 较晚的 UTC 解释
  const bool edtValid = IsDaylightTime(asEdt);
  const bool estValid = !IsDaylightTime(asEst);
  if (edtValid != estValid) return edtValid ? asEdt : asEst;
  // 两种解释都成立 = 秋季重复的一小时；都不成立 = 春季跳过的一小时。Earlier / Later 分别取较早 / 较晚的 UTC 解释。
  if (policy == LocalTimePolicy::Earlier) return asEdt;
  if (policy == LocalTimePolicy::Later) return asEst;
  return edtValid ? MakeError(ErrorCode::AmbiguousLocalTime, "eastern::ToUtc: ambiguous local time")
                  : MakeError(ErrorCode::NonexistentLocalTime, "eastern::ToUtc: nonexistent local time");
}

Result<TimestampUtc> ToUtc(CivilDate etDate, EtTimeOfDay tod, LocalTimePolicy policy) {
  return ToUtc(EtDateTime{etDate, tod.hour, tod.minute, tod.second, 0}, policy);
}

CivilDate TradingDayKeyOf(TimestampUtc t) {
  const EtDateTime et = FromUtc(t);
  if (EtTimeOfDay{et.hour, et.minute, et.second} >= kTradingDayBoundary) return et.date;
  return CivilDate{sys_days(et.date) - days{1}};
}

}  // namespace eastern

}  // namespace ts
