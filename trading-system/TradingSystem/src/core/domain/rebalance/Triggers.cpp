#include "domain/rebalance/Triggers.h"

#include <algorithm>
#include <utility>

#include "domain/numeric/Int128.h"

namespace ts {

// ---- WeightDeviationTrigger ----
WeightDeviationTrigger::WeightDeviationTrigger(std::string id, Ratio thresholdPp, bool enabled)
    : id_(std::move(id)), threshold_(thresholdPp), enabled_(enabled) {}
std::string_view WeightDeviationTrigger::Id() const { return id_; }
TriggerKind WeightDeviationTrigger::Kind() const { return TriggerKind::WeightDeviation; }
bool WeightDeviationTrigger::Enabled() const { return enabled_; }
Result<std::vector<TriggerHit>> WeightDeviationTrigger::Evaluate(const TriggerContext& ctx) {
  std::vector<TriggerHit> hits;
  if (!enabled_) return hits;
  for (const auto cls : kAllClasses) {
    if (!ctx.classEvaluable[cls]) continue;  // PF-06 / 06 Q-13：含过期行情标的的类别本次不评估
    const Ratio deviation = (ctx.actual[cls] - ctx.effectiveTarget[cls]).Abs();
    if (deviation < threshold_) continue;  // ≥ 含等于（PF-06.AC1）
    TriggerHit h;
    h.triggerId = id_;
    h.kind = TriggerKind::WeightDeviation;
    h.assetClass = cls;
    h.magnitude = deviation;
    h.description = "类别 " + std::string(ToString(cls)) + " 权重偏离 " + deviation.ToString() + "（实际 " + ctx.actual[cls].ToString() +
                    "，目标 " + ctx.effectiveTarget[cls].ToString() + "）≥ 阈值 " + threshold_.ToString();
    hits.push_back(std::move(h));
  }
  return hits;
}

// ---- ClassPnLTrigger ----
ClassPnLTrigger::ClassPnLTrigger(std::string id, Ratio thresholdPctOfClassValue, bool enabled)
    : id_(std::move(id)), threshold_(thresholdPctOfClassValue), enabled_(enabled) {}
std::string_view ClassPnLTrigger::Id() const { return id_; }
TriggerKind ClassPnLTrigger::Kind() const { return TriggerKind::ClassPnL; }
bool ClassPnLTrigger::Enabled() const { return enabled_; }
Result<std::vector<TriggerHit>> ClassPnLTrigger::Evaluate(const TriggerContext& ctx) {
  std::vector<TriggerHit> hits;
  if (!enabled_) return hits;
  for (const auto cls : kAllClasses) {
    // 06 Q-11：当前市值 ≤ 0 的类别盈亏触发器不评估
    if (!ctx.classEvaluable[cls] || ctx.classValue[cls] <= Money{}) continue;
    const Money absPnL = ctx.classPnL[cls].Abs();
    // 06 C-01：阈值 = 当前市值 × Y；精确整数比较 |盈亏 raw| × 10⁶ ≥ Y raw × 当前市值 raw（不先算比值）
    if (int128::CompareProducts(absPnL.raw(), Ratio::kScale, threshold_.raw(), ctx.classValue[cls].raw()) < 0) continue;
    TriggerHit h;
    h.triggerId = id_;
    h.kind = TriggerKind::ClassPnL;
    h.assetClass = cls;
    h.magnitude = RatioOf(absPnL, ctx.classValue[cls]).value();  // 仅显示与冷却基准（Q-14），四舍五入到 10⁻⁶
    h.pnl = ctx.classPnL[cls];
    h.description = "类别 " + std::string(ToString(cls)) + " 自上次再平衡以来盈亏 " + ctx.classPnL[cls].ToString() + "，占当前市值 " +
                    h.magnitude.ToString() + " ≥ 阈值 " + threshold_.ToString();
    hits.push_back(std::move(h));
  }
  return hits;
}

// ---- PeriodicTrigger ----
PeriodicTrigger::PeriodicTrigger(std::string id, PeriodicInterval interval, EtTimeOfDay evalTime, bool enabled)
    : id_(std::move(id)), interval_(interval), evalTime_(evalTime), enabled_(enabled) {}
std::string_view PeriodicTrigger::Id() const { return id_; }
TriggerKind PeriodicTrigger::Kind() const { return TriggerKind::Periodic; }
bool PeriodicTrigger::Enabled() const { return enabled_; }
namespace {

/// 本期第一天（美东日期）与期标识（"YYYY-MM" / "YYYY-Qn"）。
CivilDate PeriodStart(PeriodicInterval interval, CivilDate d) {
  const unsigned month = static_cast<unsigned>(d.month());
  const unsigned first = interval == PeriodicInterval::Monthly ? month : (month - 1) / 3 * 3 + 1;
  return CivilDate{d.year(), std::chrono::month{first}, std::chrono::day{1}};
}

std::string PeriodKey(PeriodicInterval interval, CivilDate d) {
  const unsigned month = static_cast<unsigned>(d.month());
  const std::string year = std::to_string(static_cast<int>(d.year()));
  if (interval == PeriodicInterval::Monthly) return year + "-" + (month < 10 ? "0" : "") + std::to_string(month);
  return year + "-Q" + std::to_string((month - 1) / 3 + 1);
}

}  // namespace

Result<std::vector<TriggerHit>> PeriodicTrigger::Evaluate(const TriggerContext& ctx) {
  std::vector<TriggerHit> hits;
  if (!enabled_) return hits;
  if (ctx.calendar == nullptr) return MakeError(ErrorCode::InvalidArgument, "PeriodicTrigger: context has no calendar");
  // 06 Q-12：整体一个命中；本期评估时刻起、RTH 内、本期尚未命中的第一次评估命中一次（晚启动在本期内补评估，跨期不补）
  const CivilDate today = eastern::FromUtc(ctx.now).date;
  const std::string key = PeriodKey(interval_, today);
  if (std::find(firedPeriods_.begin(), firedPeriods_.end(), key) != firedPeriods_.end()) return hits;
  const auto evalAt = PeriodEvaluationTime(today, *ctx.calendar);
  if (!evalAt) return evalAt.error();
  if (ctx.now < evalAt.value()) return hits;
  const auto rth = ctx.calendar->IsWithinRth(ctx.now);
  if (!rth) return rth.error();
  if (!rth.value()) return hits;
  firedPeriods_.push_back(key);
  TriggerHit h;
  h.triggerId = id_;
  h.kind = TriggerKind::Periodic;
  h.description = "定期再平衡（" + key + "）";
  hits.push_back(std::move(h));
  return hits;
}

Result<TimestampUtc> PeriodicTrigger::PeriodEvaluationTime(CivilDate anyEtDateInPeriod, const ITradingCalendar& cal) const {
  // 本期第一个交易日（当天休市顺延，§4.5 i）的 evalTime
  const CivilDate first = PeriodStart(interval_, anyEtDateInPeriod);
  const auto open = cal.IsTradingDay(first);
  if (!open) return open.error();
  CivilDate day = first;
  if (!open.value()) {
    const auto next = cal.NextTradingSession(first);
    if (!next) return next.error();
    day = next.value().etDate;
  }
  return eastern::ToUtc(day, evalTime_);
}
void PeriodicTrigger::RestoreFiredPeriods(std::vector<std::string> periods) { firedPeriods_ = std::move(periods); }

// ---- TriggerSet ----
Status TriggerSet::Add(std::unique_ptr<IRebalanceTrigger> trigger) {
  if (!trigger) return MakeError(ErrorCode::InvalidArgument, "TriggerSet::Add: null trigger");
  if (Find(trigger->Id()) != nullptr) return MakeError(ErrorCode::AlreadyExists, "TriggerSet::Add: duplicate id " + std::string(trigger->Id()));
  triggers_.push_back(std::move(trigger));
  return OkStatus();
}

Result<std::vector<TriggerHit>> TriggerSet::EvaluateAll(const TriggerContext& ctx) {
  // 按加入顺序评估；每个触发器内部按 A → B → C 输出，因此合并结果的顺序确定（ARC-04、NFR-04）
  std::vector<TriggerHit> all;
  for (const auto& t : triggers_) {
    if (!t->Enabled()) continue;
    auto hits = t->Evaluate(ctx);
    if (!hits) return hits.error();
    for (auto& h : hits.value()) all.push_back(std::move(h));
  }
  return all;
}

std::size_t TriggerSet::Size() const noexcept { return triggers_.size(); }

IRebalanceTrigger* TriggerSet::Find(std::string_view id) {
  for (const auto& t : triggers_) {
    if (t->Id() == id) return t.get();
  }
  return nullptr;
}

}  // namespace ts
