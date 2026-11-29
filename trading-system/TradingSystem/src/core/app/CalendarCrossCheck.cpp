#include "app/CalendarCrossCheck.h"

namespace ts::app {

CalendarCrossCheck::CalendarCrossCheck(const ITradingCalendar& calendar, INotifier& notifier, IAppEventSink& events, IClock& clock)
    : calendar_(calendar), notifier_(notifier), events_(events), clock_(clock) {}

std::vector<CalendarMismatch> CalendarCrossCheck::Run(const std::vector<ContractSessionHours>& /*contractHours*/) { return {}; }

}  // namespace ts::app
