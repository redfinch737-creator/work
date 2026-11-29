#include "app/RebalanceMonitor.h"

#include "domain/common/Stub.h"

namespace ts::app {

RebalanceMonitor::RebalanceMonitor(const ITradingCalendar& calendar, IClock& clock, IAppEventSink& events, CalculationGuard& guard,
                                   TriggerSet& triggers, TriggerSuppressor& suppressor, const RebalancePlanner& planner,
                                   IPortfolioStateProvider& state, Ratio netLiqTolerance)
    : calendar_(calendar), clock_(clock), events_(events), guard_(guard), triggers_(triggers), suppressor_(suppressor),
      planner_(planner), state_(state), netLiqTolerance_(netLiqTolerance) {}

Status RebalanceMonitor::OnMinuteBarClose(TimestampUtc /*barCloseTime*/) { TS_NOT_IMPLEMENTED(); }
Status RebalanceMonitor::OnEventClosed(EventId /*eventId*/, EventOutcome /*outcome*/, TimestampUtc /*at*/) { TS_NOT_IMPLEMENTED(); }
std::uint64_t RebalanceMonitor::ProposalsPublished() const noexcept { return proposals_; }

}  // namespace ts::app
