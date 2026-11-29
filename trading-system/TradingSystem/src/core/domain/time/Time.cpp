#include "domain/time/Time.h"

#include "domain/common/Stub.h"

namespace ts {

Result<TimestampUtc> MakeUtc(int /*year*/, unsigned /*month*/, unsigned /*day*/, unsigned /*hour*/, unsigned /*minute*/,
                             unsigned /*second*/, unsigned /*millisecond*/) {
  TS_NOT_IMPLEMENTED();
}
std::string ToIso8601(TimestampUtc /*t*/) { return {}; }
Result<TimestampUtc> ParseIso8601Utc(std::string_view /*text*/) { TS_NOT_IMPLEMENTED(); }

namespace eastern {
bool IsDaylightTime(TimestampUtc /*t*/) { return false; }
EtDateTime FromUtc(TimestampUtc /*t*/) { return EtDateTime{}; }
Result<TimestampUtc> ToUtc(const EtDateTime& /*local*/, LocalTimePolicy /*policy*/) { TS_NOT_IMPLEMENTED(); }
Result<TimestampUtc> ToUtc(CivilDate /*etDate*/, EtTimeOfDay /*tod*/, LocalTimePolicy /*policy*/) { TS_NOT_IMPLEMENTED(); }
CivilDate TradingDayKeyOf(TimestampUtc /*t*/) { return CivilDate{}; }
}  // namespace eastern

}  // namespace ts
