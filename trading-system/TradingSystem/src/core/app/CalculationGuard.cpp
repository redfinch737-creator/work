#include "app/CalculationGuard.h"

#include "domain/common/Stub.h"

namespace ts::app {

CalculationGuard::CalculationGuard(IClock& clock, IAppEventSink& events, INotifier& notifier, AutoTradingController& autoTrading)
    : clock_(clock), events_(events), notifier_(notifier), autoTrading_(autoTrading) {}

Status CalculationGuard::Run(std::string_view /*context*/, const std::function<Status()>& /*computation*/) { TS_NOT_IMPLEMENTED(); }

}  // namespace ts::app
