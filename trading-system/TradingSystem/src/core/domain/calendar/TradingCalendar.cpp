#include "domain/calendar/TradingCalendar.h"

#include <algorithm>
#include <utility>

namespace ts {

namespace {

using std::chrono::days;
using std::chrono::sys_days;

constexpr EtTimeOfDay kOpenEt{9, 30, 0};
constexpr EtTimeOfDay kRegularCloseEt{16, 0, 0};

CivilDate AddDays(CivilDate d, int n) { return CivilDate{sys_days(d) + days{n}}; }

std::string DateText(CivilDate d) {
  return std::to_string(static_cast<int>(d.year())) + "-" + std::to_string(static_cast<unsigned>(d.month())) + "-" +
         std::to_string(static_cast<unsigned>(d.day()));
}

bool ParseUnsigned(std::string_view s, unsigned& out) noexcept {
  if (s.empty()) return false;
  unsigned v = 0;
  for (const char c : s) {
    if (c < '0' || c > '9') return false;
    v = v * 10U + static_cast<unsigned>(c - '0');
  }
  out = v;
  return true;
}

/// "YYYY-MM-DD"（严格）。
bool ParseDate(std::string_view s, CivilDate& out) {
  unsigned y = 0, m = 0, d = 0;
  if (s.size() != 10 || s[4] != '-' || s[7] != '-' || !ParseUnsigned(s.substr(0, 4), y) || !ParseUnsigned(s.substr(5, 2), m) ||
      !ParseUnsigned(s.substr(8, 2), d)) {
    return false;
  }
  out = CivilDate{std::chrono::year{static_cast<int>(y)}, std::chrono::month{m}, std::chrono::day{d}};
  return out.ok();
}

/// "HH:MM"（严格）。
bool ParseHhMm(std::string_view s, EtTimeOfDay& out) {
  unsigned h = 0, m = 0;
  if (s.size() != 5 || s[2] != ':' || !ParseUnsigned(s.substr(0, 2), h) || !ParseUnsigned(s.substr(3, 2), m) || h > 23 || m > 59) {
    return false;
  }
  out = EtTimeOfDay{h, m, 0};
  return true;
}

Error LineError(ErrorCode code, std::size_t lineNo, std::string_view what) {
  return MakeError(code, "calendar line " + std::to_string(lineNo) + ": " + std::string(what));
}

}  // namespace

Result<CalendarData> ParseCalendarCsv(std::string_view content) {
  CalendarData data;
  bool haveCoverage = false;
  bool haveHeader = false;
  std::size_t lineNo = 0;
  std::size_t pos = 0;
  while (pos < content.size()) {
    std::size_t eol = content.find('\n', pos);
    if (eol == std::string_view::npos) eol = content.size();
    std::string_view line = content.substr(pos, eol - pos);
    pos = eol + 1;
    ++lineNo;
    if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
    if (line.empty()) continue;
    if (line.front() == '#') {
      if (data.versionLine.empty()) data.versionLine = std::string(line);
      const auto cov = line.find("coverage ");
      if (cov != std::string_view::npos) {
        const std::string_view range = line.substr(cov + 9);
        if (range.size() < 22 || range.substr(10, 2) != ".." || !ParseDate(range.substr(0, 10), data.firstDate) ||
            !ParseDate(range.substr(12, 10), data.lastDate) || data.lastDate < data.firstDate) {
          return LineError(ErrorCode::ParseError, lineNo, "bad coverage A..B");
        }
        haveCoverage = true;
      }
      continue;
    }
    if (!haveHeader) {
      if (line != "date,kind,close_et,note") return LineError(ErrorCode::ParseError, lineNo, "header must be date,kind,close_et,note");
      haveHeader = true;
      continue;
    }
    // date,kind,close_et,note（note 可含逗号：只按前 3 个逗号拆分）
    const auto c1 = line.find(',');
    const auto c2 = c1 == std::string_view::npos ? c1 : line.find(',', c1 + 1);
    const auto c3 = c2 == std::string_view::npos ? c2 : line.find(',', c2 + 1);
    if (c3 == std::string_view::npos) return LineError(ErrorCode::ParseError, lineNo, "expected 4 columns");
    CalendarException ex;
    if (!ParseDate(line.substr(0, c1), ex.etDate)) return LineError(ErrorCode::ParseError, lineNo, "bad date");
    const std::string_view kind = line.substr(c1 + 1, c2 - c1 - 1);
    const std::string_view close = line.substr(c2 + 1, c3 - c2 - 1);
    if (kind == "HOLIDAY") {
      ex.kind = SessionKind::Holiday;
    } else if (kind == "SPECIAL_CLOSURE") {
      ex.kind = SessionKind::SpecialClosure;
    } else if (kind == "EARLY_CLOSE") {
      ex.kind = SessionKind::EarlyClose;
    } else {
      return LineError(ErrorCode::ParseError, lineNo, "unknown kind");
    }
    if (ex.kind == SessionKind::EarlyClose) {
      if (close.empty()) return LineError(ErrorCode::InvalidArgument, lineNo, "EARLY_CLOSE requires close_et");
      EtTimeOfDay tod;
      if (!ParseHhMm(close, tod)) return LineError(ErrorCode::ParseError, lineNo, "bad close_et");
      ex.closeEt = tod;
    } else if (!close.empty()) {
      return LineError(ErrorCode::InvalidArgument, lineNo, "close_et only allowed for EARLY_CLOSE");
    }
    ex.note = std::string(line.substr(c3 + 1));
    data.exceptions.push_back(std::move(ex));
  }
  if (!haveCoverage) return MakeError(ErrorCode::InvalidArgument, "calendar: missing 'coverage A..B' comment");
  std::stable_sort(data.exceptions.begin(), data.exceptions.end(),
                   [](const CalendarException& a, const CalendarException& b) { return a.etDate < b.etDate; });
  for (std::size_t i = 0; i < data.exceptions.size(); ++i) {
    const CivilDate d = data.exceptions[i].etDate;
    if (d < data.firstDate || d > data.lastDate) {
      return MakeError(ErrorCode::InvalidArgument, "calendar: date outside coverage: " + DateText(d));
    }
    if (i > 0 && data.exceptions[i - 1].etDate == d) {
      return MakeError(ErrorCode::InvalidArgument, "calendar: duplicate date: " + DateText(d));
    }
  }
  return data;
}

DataTradingCalendar::DataTradingCalendar(CalendarData data) : data_(std::move(data)) {}
CivilDate DataTradingCalendar::FirstDate() const { return data_.firstDate; }
CivilDate DataTradingCalendar::LastDate() const { return data_.lastDate; }

Result<TradingSession> DataTradingCalendar::SessionOn(CivilDate etDate) const {
  if (!etDate.ok()) return MakeError(ErrorCode::InvalidArgument, "SessionOn: invalid date");
  if (etDate < data_.firstDate || etDate > data_.lastDate) {
    return MakeError(ErrorCode::CalendarOutOfRange, "SessionOn: outside calendar coverage: " + DateText(etDate));
  }
  TradingSession s;
  s.etDate = etDate;
  std::optional<EtTimeOfDay> closeEt;
  const auto it = std::lower_bound(data_.exceptions.begin(), data_.exceptions.end(), etDate,
                                   [](const CalendarException& e, CivilDate d) { return e.etDate < d; });
  if (it != data_.exceptions.end() && it->etDate == etDate) {
    s.kind = it->kind;
    s.note = it->note;
    closeEt = it->closeEt;
  } else {
    const std::chrono::weekday wd{sys_days(etDate)};
    s.kind = (wd == std::chrono::Saturday || wd == std::chrono::Sunday) ? SessionKind::Weekend : SessionKind::Regular;
  }
  if (s.IsOpenDay()) {
    // 09:30 / 收盘时刻不落在夏令时切换的 01:00–03:00，换算必然成功
    s.openUtc = eastern::ToUtc(etDate, kOpenEt).value();
    s.closeUtc = eastern::ToUtc(etDate, closeEt.value_or(kRegularCloseEt)).value();
  }
  return s;
}

Result<bool> DataTradingCalendar::IsTradingDay(CivilDate etDate) const {
  const auto s = SessionOn(etDate);
  if (!s) return s.error();
  return s.value().IsOpenDay();
}

Result<TradingSession> DataTradingCalendar::NextTradingSession(CivilDate etDate) const {
  for (CivilDate d = AddDays(etDate, 1);; d = AddDays(d, 1)) {
    auto s = SessionOn(d);
    if (!s || s.value().IsOpenDay()) return s;
  }
}

Result<TradingSession> DataTradingCalendar::PreviousTradingSession(CivilDate etDate) const {
  for (CivilDate d = AddDays(etDate, -1);; d = AddDays(d, -1)) {
    auto s = SessionOn(d);
    if (!s || s.value().IsOpenDay()) return s;
  }
}

Result<bool> DataTradingCalendar::IsWithinRth(TimestampUtc t) const {
  const auto s = SessionContaining(t);
  if (!s) return s.error();
  return s.value().IsOpenDay() && s.value().openUtc <= t && t < s.value().closeUtc;
}

Result<TradingSession> DataTradingCalendar::SessionContaining(TimestampUtc t) const { return SessionOn(eastern::FromUtc(t).date); }

Result<TradingSession> DataTradingCalendar::NextOpenAfter(TimestampUtc t) const {
  auto s = SessionContaining(t);
  if (!s || (s.value().IsOpenDay() && t < s.value().openUtc)) return s;
  return NextTradingSession(s.value().etDate);
}

std::vector<CalendarMismatch> CompareWithContractHours(const ITradingCalendar& calendar,
                                                       const std::vector<ContractSessionHours>& contractHours) {
  std::vector<CalendarMismatch> out;
  for (const auto& c : contractHours) {
    const auto s = calendar.SessionOn(c.etDate);
    if (!s) {
      out.push_back(CalendarMismatch{c.etDate, std::nullopt, c, "calendar has no data for this date: " + s.error().message});
      continue;
    }
    const TradingSession& cal = s.value();
    std::string why;
    if (cal.IsOpenDay() == c.closed) {
      why = c.closed ? "contract says closed, calendar says open" : "contract says open, calendar says closed";
    } else if (!c.closed && (cal.openUtc != c.openUtc || cal.closeUtc != c.closeUtc)) {
      why = "open/close differ: calendar " + ToIso8601(cal.openUtc) + ".." + ToIso8601(cal.closeUtc) + ", contract " +
            ToIso8601(c.openUtc) + ".." + ToIso8601(c.closeUtc);
    }
    if (!why.empty()) out.push_back(CalendarMismatch{c.etDate, cal, c, DateText(c.etDate) + ": " + why});
  }
  return out;
}

}  // namespace ts
