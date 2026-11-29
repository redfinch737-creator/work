#include "TestHelpers.h"

#include <charconv>
#include <sstream>

#include "TestData.h"

namespace ts::testing {

namespace {

bool ParseUInt(std::string_view s, std::int64_t& out) {
  if (s.empty()) return false;
  std::int64_t v = 0;
  for (char c : s) {
    if (c < '0' || c > '9') return false;
    v = v * 10 + (c - '0');
  }
  out = v;
  return true;
}

std::vector<std::string_view> SplitCsv(std::string_view line) {
  std::vector<std::string_view> cells;
  std::size_t start = 0;
  for (std::size_t i = 0; i <= line.size(); ++i) {
    if (i == line.size() || line[i] == ',') {
      cells.push_back(line.substr(start, i - start));
      start = i + 1;
    }
  }
  return cells;
}

std::optional<CivilDate> ParseDate(std::string_view s) {
  std::int64_t y = 0, m = 0, d = 0;
  if (s.size() != 10 || s[4] != '-' || s[7] != '-') return std::nullopt;
  if (!ParseUInt(s.substr(0, 4), y) || !ParseUInt(s.substr(5, 2), m) || !ParseUInt(s.substr(8, 2), d)) return std::nullopt;
  return Day(static_cast<int>(y), static_cast<unsigned>(m), static_cast<unsigned>(d));
}

}  // namespace

std::optional<std::int64_t> DecimalToRaw(std::string_view text, int scaleDigits) {
  if (text.empty()) return std::nullopt;
  bool negative = false;
  if (text.front() == '-') {
    negative = true;
    text.remove_prefix(1);
  }
  const auto dot = text.find('.');
  const std::string_view intPart = text.substr(0, dot);
  const std::string_view fracPart = dot == std::string_view::npos ? std::string_view{} : text.substr(dot + 1);
  if (fracPart.size() > static_cast<std::size_t>(scaleDigits)) return std::nullopt;
  std::int64_t iv = 0;
  if (!ParseUInt(intPart, iv)) return std::nullopt;
  std::int64_t fv = 0;
  if (!fracPart.empty() && !ParseUInt(fracPart, fv)) return std::nullopt;
  for (std::size_t i = fracPart.size(); i < static_cast<std::size_t>(scaleDigits); ++i) fv *= 10;
  std::int64_t scale = 1;
  for (int i = 0; i < scaleDigits; ++i) scale *= 10;
  const std::int64_t raw = iv * scale + fv;
  return negative ? -raw : raw;
}

std::optional<TimestampUtc> IsoToUtc(std::string_view s) {
  // YYYY-MM-DDTHH:MM:SSZ
  if (s.size() != 20 || s[10] != 'T' || s[13] != ':' || s[16] != ':' || s[19] != 'Z') return std::nullopt;
  const auto date = ParseDate(s.substr(0, 10));
  std::int64_t h = 0, mi = 0, sec = 0;
  if (!date || !ParseUInt(s.substr(11, 2), h) || !ParseUInt(s.substr(14, 2), mi) || !ParseUInt(s.substr(17, 2), sec)) {
    return std::nullopt;
  }
  return Utc(static_cast<int>(date->year()), static_cast<unsigned>(date->month()), static_cast<unsigned>(date->day()),
             static_cast<unsigned>(h), static_cast<unsigned>(mi), static_cast<unsigned>(sec));
}

std::unique_ptr<DataTradingCalendar> LoadTdCalendar() {
  const auto text = ReadTestDataFile("TD-CAL-01/nyse-exceptions-2020-2027.v1.csv");
  if (!text) return nullptr;
  auto data = ParseCalendarCsv(text.value());
  if (!data) return nullptr;
  return std::make_unique<DataTradingCalendar>(std::move(data).value());
}

std::vector<TdCalRow> LoadTdCalExpected() {
  std::vector<TdCalRow> rows;
  const auto text = ReadTestDataFile("TD-CAL-01/td-cal-01.v2.csv");
  if (!text) return rows;
  std::istringstream in(text.value());
  std::string line;
  bool header = true;
  while (std::getline(in, line)) {
    if (line.empty() || line[0] == '#') continue;
    if (header) {
      header = false;
      continue;
    }
    const auto c = SplitCsv(line);
    if (c.size() < 6) return {};
    TdCalRow r;
    const auto d = ParseDate(c[0]);
    if (!d) return {};
    r.date = *d;
    if (c[1] == "REGULAR") r.kind = SessionKind::Regular;
    else if (c[1] == "EARLY_CLOSE") r.kind = SessionKind::EarlyClose;
    else if (c[1] == "HOLIDAY") r.kind = SessionKind::Holiday;
    else if (c[1] == "SPECIAL_CLOSURE") r.kind = SessionKind::SpecialClosure;
    else if (c[1] == "WEEKEND") r.kind = SessionKind::Weekend;
    else return {};
    if (!c[2].empty()) r.openUtc = IsoToUtc(c[2]);
    if (!c[3].empty()) r.closeUtc = IsoToUtc(c[3]);
    r.dst = c[4] == "1";
    rows.push_back(r);
  }
  return rows;
}

}  // namespace ts::testing
