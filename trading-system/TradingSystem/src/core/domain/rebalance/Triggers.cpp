#include "domain/rebalance/Triggers.h"

#include <utility>

#include "domain/common/Stub.h"

namespace ts {

// ---- WeightDeviationTrigger ----
WeightDeviationTrigger::WeightDeviationTrigger(std::string id, Ratio thresholdPp, bool enabled)
    : id_(std::move(id)), threshold_(thresholdPp), enabled_(enabled) {}
std::string_view WeightDeviationTrigger::Id() const { return id_; }
TriggerKind WeightDeviationTrigger::Kind() const { return TriggerKind::WeightDeviation; }
bool WeightDeviationTrigger::Enabled() const { return enabled_; }
Result<std::vector<TriggerHit>> WeightDeviationTrigger::Evaluate(const TriggerContext& /*ctx*/) { TS_NOT_IMPLEMENTED(); }

// ---- ClassPnLTrigger ----
ClassPnLTrigger::ClassPnLTrigger(std::string id, Ratio thresholdPctOfClassValue, bool enabled)
    : id_(std::move(id)), threshold_(thresholdPctOfClassValue), enabled_(enabled) {}
std::string_view ClassPnLTrigger::Id() const { return id_; }
TriggerKind ClassPnLTrigger::Kind() const { return TriggerKind::ClassPnL; }
bool ClassPnLTrigger::Enabled() const { return enabled_; }
Result<std::vector<TriggerHit>> ClassPnLTrigger::Evaluate(const TriggerContext& /*ctx*/) { TS_NOT_IMPLEMENTED(); }

// ---- PeriodicTrigger ----
PeriodicTrigger::PeriodicTrigger(std::string id, PeriodicInterval interval, EtTimeOfDay evalTime, bool enabled)
    : id_(std::move(id)), interval_(interval), evalTime_(evalTime), enabled_(enabled) {}
std::string_view PeriodicTrigger::Id() const { return id_; }
TriggerKind PeriodicTrigger::Kind() const { return TriggerKind::Periodic; }
bool PeriodicTrigger::Enabled() const { return enabled_; }
Result<std::vector<TriggerHit>> PeriodicTrigger::Evaluate(const TriggerContext& /*ctx*/) { TS_NOT_IMPLEMENTED(); }
Result<TimestampUtc> PeriodicTrigger::PeriodEvaluationTime(CivilDate /*anyEtDateInPeriod*/,
                                                           const ITradingCalendar& /*cal*/) const {
  TS_NOT_IMPLEMENTED();
}
void PeriodicTrigger::RestoreFiredPeriods(std::vector<std::string> periods) { firedPeriods_ = std::move(periods); }

// ---- TriggerSet ----
Status TriggerSet::Add(std::unique_ptr<IRebalanceTrigger> /*trigger*/) { TS_NOT_IMPLEMENTED(); }
Result<std::vector<TriggerHit>> TriggerSet::EvaluateAll(const TriggerContext& /*ctx*/) { TS_NOT_IMPLEMENTED(); }
std::size_t TriggerSet::Size() const noexcept { return triggers_.size(); }
IRebalanceTrigger* TriggerSet::Find(std::string_view /*id*/) { return nullptr; }

}  // namespace ts
