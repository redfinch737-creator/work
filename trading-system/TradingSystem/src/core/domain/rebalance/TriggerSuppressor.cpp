#include "domain/rebalance/TriggerSuppressor.h"

#include <utility>

#include "domain/numeric/Int128.h"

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

Result<TimestampUtc> TriggerSuppressor::CooldownUntil(TimestampUtc at) const {
  const auto next = calendar_.NextTradingSession(eastern::TradingDayKeyOf(at));
  if (!next) return next.error();
  return next.value().openUtc;
}

Result<SuppressionDecision> TriggerSuppressor::Decide(const TriggerHit& hit, TimestampUtc now, const SuppressionContext& ctx) const {
  using D = SuppressionDecision;
  if (ctx.readOnly) return D::SuppressedReadOnly;  // 8
  if (hit.assetClass) {
    if (paused_[*hit.assetClass]) return D::SuppressedClassPaused;              // 7
    if (ctx.classPlanExecuting[*hit.assetClass]) return D::SuppressedPlanExecuting;  // 6
  }
  const SuppressionKey key{hit.triggerId, hit.assetClass};
  if (pendingByKey_.count(key) != 0) return D::SuppressedPendingEvent;  // 1
  const auto cd = cooldowns_.find(key);
  if (cd != cooldowns_.end() && now < cd->second.until) {  // 2
    const Ratio increase = hit.kind == TriggerKind::ClassPnL
                               ? Ratio::FromRaw(int128::MulDiv(config_.pnlThresholdY.raw(), config_.cooldownPnLIncreaseFractionOfY.raw(), Ratio::kScale))
                               : config_.cooldownDeviationIncreasePp;
    if (hit.magnitude.Abs() < cd->second.magnitudeAtLastTrigger + increase) return D::SuppressedCooldown;
  }
  // 3：[当天实际收盘 − 30 分钟, 收盘) 内成立的触发推迟到下一个交易日开盘后重新评估（06 C-05）
  const auto session = calendar_.SessionContaining(now);
  if (!session) return session.error();
  const TradingSession& s = session.value();
  if (s.IsOpenDay() && s.closeUtc - config_.noNewTriggerBeforeClose <= now && now < s.closeUtc) return D::DeferredToNextOpen;
  return D::Emit;
}

Status TriggerSuppressor::OnEventRaised(const SuppressionKey& key, EventId eventId, Ratio magnitudeAtTrigger, TimestampUtc at) {
  if (pendingByKey_.count(key) != 0) return MakeError(ErrorCode::AlreadyExists, "PF-20 rule 1: key already has a pending event");
  pendingByKey_[key] = eventId;
  pendingByEvent_[eventId].push_back(Pending{key, magnitudeAtTrigger, at});
  cooldowns_.erase(key);  // 新事件生成后以新值为基准（Q-14）
  return OkStatus();
}

Status TriggerSuppressor::OnEventClosed(EventId eventId, EventOutcome outcome, TimestampUtc at) {
  const auto it = pendingByEvent_.find(eventId);
  if (it == pendingByEvent_.end()) return MakeError(ErrorCode::NotFound, "PF-20: unknown event " + std::to_string(eventId));
  std::optional<TimestampUtc> until;
  if (outcome != EventOutcome::Approved) {
    const auto u = CooldownUntil(at);  // 先算好，失败时状态不变
    if (!u) return u.error();
    until = u.value();
  }
  for (const auto& p : it->second) {
    pendingByKey_.erase(p.key);
    if (until) cooldowns_[p.key] = Cooldown{p.magnitude, *until};
  }
  pendingByEvent_.erase(it);
  return OkStatus();
}

Status TriggerSuppressor::OnEmptyPlan(const std::vector<SuppressionKey>& keys, const std::vector<Ratio>& magnitudesAtTrigger,
                                      TimestampUtc at) {
  if (keys.size() != magnitudesAtTrigger.size()) return MakeError(ErrorCode::InvalidArgument, "OnEmptyPlan: size mismatch");
  if (keys.empty()) return OkStatus();
  for (std::size_t i = 0; i < keys.size(); ++i) {
    if (pendingByKey_.count(keys[i]) != 0) return MakeError(ErrorCode::AlreadyExists, "OnEmptyPlan: key has a pending event");
    for (std::size_t k = 0; k < i; ++k) {
      if (keys[k] == keys[i]) return MakeError(ErrorCode::InvalidArgument, "OnEmptyPlan: duplicate key");
    }
  }
  const auto until = CooldownUntil(at);
  if (!until) return until.error();
  for (std::size_t i = 0; i < keys.size(); ++i) cooldowns_[keys[i]] = Cooldown{magnitudesAtTrigger[i], until.value()};
  return OkStatus();
}

void TriggerSuppressor::PauseClass(AssetClass cls, std::string reason) {
  paused_[cls] = true;
  pauseReason_[cls] = std::move(reason);
}

void TriggerSuppressor::ResumeClass(AssetClass cls) {
  paused_[cls] = false;
  pauseReason_[cls].clear();
}

bool TriggerSuppressor::IsClassPaused(AssetClass cls) const noexcept { return paused_[cls]; }

std::size_t TriggerSuppressor::PendingCount(const SuppressionKey& key) const noexcept { return pendingByKey_.count(key); }

bool TriggerSuppressor::InCooldown(const SuppressionKey& key, TimestampUtc now) const {
  const auto it = cooldowns_.find(key);
  return it != cooldowns_.end() && now < it->second.until;
}

// ---- StrategyBarDeduper（规则 5）----
bool StrategyBarDeduper::TryFire(std::string_view strategyId, InstrumentId instrument, TimestampUtc barOpenTime) {
  const auto key = std::make_tuple(std::string(strategyId), instrument);
  const auto it = lastFiredBar_.find(key);
  if (it != lastFiredBar_.end() && it->second == barOpenTime) return false;
  lastFiredBar_[key] = barOpenTime;
  return true;
}

void StrategyBarDeduper::PurgeBefore(TimestampUtc t) {
  for (auto it = lastFiredBar_.begin(); it != lastFiredBar_.end();) {
    it = it->second < t ? lastFiredBar_.erase(it) : std::next(it);
  }
}

}  // namespace ts
