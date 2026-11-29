#include "domain/calendar/EtSchedule.h"

#include <utility>

#include "domain/common/Stub.h"

namespace ts {

Result<TimestampUtc> NextEtOccurrence(EtTimeOfDay /*tod*/, TimestampUtc /*after*/, bool /*tradingDaysOnly*/,
                                      const ITradingCalendar* /*calendar*/) {
  TS_NOT_IMPLEMENTED();
}

EtDailyTimer::EtDailyTimer(IClock& clock, const ITradingCalendar* calendar, EtTimeOfDay tod, bool tradingDaysOnly, Callback cb)
    : clock_(clock), calendar_(calendar), tod_(tod), tradingDaysOnly_(tradingDaysOnly), cb_(std::move(cb)) {}
EtDailyTimer::~EtDailyTimer() { Stop(); }
Status EtDailyTimer::Start() { TS_NOT_IMPLEMENTED(); }
void EtDailyTimer::Stop() {}
std::optional<TimestampUtc> EtDailyTimer::NextFireUtc() const { return next_; }

}  // namespace ts
