#include "domain/rebalance/TriggerSuppressor.h"

#include <utility>

#include "domain/common/Stub.h"

namespace ts {

std::string_view ToString(SuppressionDecision d) noexcept {
  switch (d) {
    case SuppressionDecision::Emit: return "Emit";
    case SuppressionDecision::SuppressedPendingEvent: return "SuppressedPendingEvent";
    case SuppressionDecision::SuppressedCooldown: return "SuppressedCooldown";
    case SuppressionDecision::DeferredToNextOpen: return "DeferredToNextOpen";
    case SuppressionDecision::SuppressedPlanExecuting: return "SuppressedPlanExecuting";
    case SuppressionDecision::SuppressedClassPaused: return "SuppressedClassPaused";
    case SuppressionDecision::SuppressedReadOnly: return "SuppressedReadOnly";
  }
  return "?";
}

TriggerSuppressor::TriggerSuppressor(SuppressionConfig config, const ITradingCalendar& calendar)
    : config_(std::move(config)), calendar_(calendar) {}

Result<SuppressionDecision> TriggerSuppressor::Decide(const TriggerHit& /*hit*/, TimestampUtc /*now*/,
                                                      const SuppressionContext& /*ctx*/) const {
  TS_NOT_IMPLEMENTED();
}
Status TriggerSuppressor::OnEventRaised(const SuppressionKey& /*key*/, EventId /*eventId*/, Ratio /*magnitudeAtTrigger*/,
                                        TimestampUtc /*at*/) {
  TS_NOT_IMPLEMENTED();
}
Status TriggerSuppressor::OnEventClosed(EventId /*eventId*/, EventOutcome /*outcome*/, TimestampUtc /*at*/) { TS_NOT_IMPLEMENTED(); }
void TriggerSuppressor::PauseClass(AssetClass /*cls*/, std::string /*reason*/) {}
void TriggerSuppressor::ResumeClass(AssetClass /*cls*/) {}
bool TriggerSuppressor::IsClassPaused(AssetClass /*cls*/) const noexcept { return false; }
std::size_t TriggerSuppressor::PendingCount(const SuppressionKey& /*key*/) const noexcept { return 0; }
bool TriggerSuppressor::InCooldown(const SuppressionKey& /*key*/, TimestampUtc /*now*/) const { return false; }

bool StrategyBarDeduper::TryFire(std::string_view /*strategyId*/, InstrumentId /*instrument*/, TimestampUtc /*barOpenTime*/) {
  return false;
}
void StrategyBarDeduper::PurgeBefore(TimestampUtc /*t*/) {}

}  // namespace ts
