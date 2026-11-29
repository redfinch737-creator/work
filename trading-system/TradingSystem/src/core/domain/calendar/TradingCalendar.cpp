#include "domain/calendar/TradingCalendar.h"

#include <utility>

#include "domain/common/Stub.h"

namespace ts {

Result<CalendarData> ParseCalendarCsv(std::string_view /*content*/) { TS_NOT_IMPLEMENTED(); }

DataTradingCalendar::DataTradingCalendar(CalendarData data) : data_(std::move(data)) {}
CivilDate DataTradingCalendar::FirstDate() const { return data_.firstDate; }
CivilDate DataTradingCalendar::LastDate() const { return data_.lastDate; }
Result<TradingSession> DataTradingCalendar::SessionOn(CivilDate /*etDate*/) const { TS_NOT_IMPLEMENTED(); }
Result<bool> DataTradingCalendar::IsTradingDay(CivilDate /*etDate*/) const { TS_NOT_IMPLEMENTED(); }
Result<TradingSession> DataTradingCalendar::NextTradingSession(CivilDate /*etDate*/) const { TS_NOT_IMPLEMENTED(); }
Result<TradingSession> DataTradingCalendar::PreviousTradingSession(CivilDate /*etDate*/) const { TS_NOT_IMPLEMENTED(); }
Result<bool> DataTradingCalendar::IsWithinRth(TimestampUtc /*t*/) const { TS_NOT_IMPLEMENTED(); }
Result<TradingSession> DataTradingCalendar::SessionContaining(TimestampUtc /*t*/) const { TS_NOT_IMPLEMENTED(); }
Result<TradingSession> DataTradingCalendar::NextOpenAfter(TimestampUtc /*t*/) const { TS_NOT_IMPLEMENTED(); }

std::vector<CalendarMismatch> CompareWithContractHours(const ITradingCalendar& /*calendar*/,
                                                       const std::vector<ContractSessionHours>& /*contractHours*/) {
  return {};
}

}  // namespace ts
