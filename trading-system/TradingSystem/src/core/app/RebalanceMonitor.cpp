#include "app/RebalanceMonitor.h"

#include <utility>
#include <vector>

namespace ts::app {

RebalanceMonitor::RebalanceMonitor(const ITradingCalendar& calendar, IClock& clock, IAppEventSink& events, CalculationGuard& guard,
                                   TriggerSet& triggers, TriggerSuppressor& suppressor, const RebalancePlanner& planner,
                                   IPortfolioStateProvider& state, Ratio netLiqTolerance)
    : calendar_(calendar), clock_(clock), events_(events), guard_(guard), triggers_(triggers), suppressor_(suppressor),
      planner_(planner), state_(state), netLiqTolerance_(netLiqTolerance) {}

Status RebalanceMonitor::OnMinuteBarClose(TimestampUtc barCloseTime) {
  const TimestampUtc t = barCloseTime;
  // 1. 休市不评估（PF-06、PF-06.AC5、EX-TM-03）
  const auto rth = calendar_.IsWithinRth(t);
  if (!rth) return rth.error();
  if (!rth.value()) return OkStatus();
  // 2. 快照与有效目标
  auto snapshot = state_.Snapshot();
  if (!snapshot) return snapshot.error();
  auto target = state_.CurrentEffectiveTarget();
  if (!target) return target.error();
  const PortfolioSnapshot& snap = snapshot.value();
  const EffectiveTarget& et = target.value();
  // 2–5 的全部定点运算经 CalculationGuard（ARC-05：溢出 → 计算错误事件 + 自动交易暂停）
  return guard_.Run("RebalanceMonitor::OnMinuteBarClose", [&]() -> Status {
    const auto valuation = ValuePortfolio(snap);
    if (!valuation) return valuation.error();
    const PortfolioValuation& val = valuation.value();
    TriggerContext ctx;
    ctx.now = t;
    ctx.actual = val.actual;
    ctx.effectiveTarget = et.classShare;
    ctx.classValue = val.classValue;
    ctx.classPnL = ComputeClassPnL(val.classValue, state_.Baseline(), state_.Flows());
    ctx.classEvaluable = val.classEvaluable;
    ctx.calendar = &calendar_;
    // 3. 触发器（不可评估类别的命中丢弃，06 Q-13）
    auto hits = triggers_.EvaluateAll(ctx);
    if (!hits) return hits.error();
    // 4. 抑制与冷却（PF-20）；非 Emit 的写 TriggerSuppressedLog（规则 8 = "已抑制"）
    const SuppressionContext sctx = state_.Suppression();
    std::vector<TriggerHit> emitted;
    for (const auto& hit : hits.value()) {
      if (hit.assetClass && !val.classEvaluable[*hit.assetClass]) continue;
      const auto decision = suppressor_.Decide(hit, t, sctx);
      if (!decision) return decision.error();
      if (decision.value() == SuppressionDecision::Emit) {
        emitted.push_back(hit);
        continue;
      }
      AppEvent ev;
      ev.kind = AppEventKind::TriggerSuppressedLog;
      ev.time = t;
      ev.summary = "已抑制（" + std::string(ToString(decision.value())) + "）：" + hit.description;
      ev.hits = {hit};
      ev.suppression = decision.value();
      ev.assetClass = hit.assetClass;
      events_.Publish(ev);
    }
    if (emitted.empty()) return OkStatus();
    // 5. 本分钟内的 Emit 命中合并为一个事件（EVT-08①）。PF-08⑤：净值偏差超限 → 告警、不生成计划
    if (snap.brokerNetLiquidation) {
      const auto nav = ComputeNetLiquidation(snap);
      if (!nav) return nav.error();
      if (auto s = CheckNetLiquidationDeviation(nav.value(), *snap.brokerNetLiquidation, netLiqTolerance_); !s) {
        AppEvent ev;
        ev.kind = AppEventKind::NetLiqDeviationAlert;
        ev.time = t;
        ev.summary = s.error().message;
        ev.hits = emitted;
        events_.Publish(ev);
        return OkStatus();
      }
    }
    const auto plan = planner_.Compute(PlannerInput{snap, et, t});
    if (!plan) return plan.error();
    std::vector<SuppressionKey> keys;
    std::vector<Ratio> magnitudes;
    for (const auto& h : emitted) {
      keys.push_back(SuppressionKey{h.triggerId, h.assetClass});
      magnitudes.push_back(h.magnitude);
    }
    if (plan.value().IsEmpty()) {
      // 5a. PF-20 规则 4：不发事件、写 1 条日志、视为一次再平衡完成（重置基准），并让触发的各键进入冷却（06 Q-16b）
      AppEvent ev;
      ev.kind = AppEventKind::EmptyPlanBaselineReset;
      ev.time = t;
      ev.summary = "计划为空：视为再平衡完成，基准已重置";
      ev.hits = emitted;
      events_.Publish(ev);
      state_.ResetBaseline(MakeBaselineAtCompletion(t, val.classValue));
      if (auto s = suppressor_.OnEmptyPlan(keys, magnitudes, t); !s) return s;
    }
    // 5b. PF-10③ 无法达标的类别 → ClassUnreachable、暂停该类触发器（规则 7；与 5a 可叠加）
    for (const auto cls : kAllClasses) {
      if (!plan.value().classes[cls].unreachable) continue;
      AppEvent ev;
      ev.kind = AppEventKind::ClassUnreachable;
      ev.time = t;
      ev.summary = "类别 " + std::string(ToString(cls)) + " 因 Swing/Intraday 过大无法达标，已暂停该类触发器";
      ev.assetClass = cls;
      events_.Publish(ev);
      suppressor_.PauseClass(cls, ev.summary);
    }
    if (plan.value().IsEmpty()) return OkStatus();
    // 5c. 计划非空 → 再平衡事件草稿（P3b 起成为可确认事件）
    const EventId id = nextEventId_++;
    AppEvent ev;
    ev.kind = AppEventKind::RebalanceProposal;
    ev.time = t;
    ev.summary = "再平衡建议（" + std::to_string(plan.value().items.size()) + " 个条目）";
    ev.hits = emitted;
    ev.plan = plan.value();
    ev.eventId = id;
    events_.Publish(ev);
    ++proposals_;
    for (std::size_t i = 0; i < keys.size(); ++i) {
      if (auto s = suppressor_.OnEventRaised(keys[i], id, magnitudes[i], t); !s) return s;
    }
    return OkStatus();
  });
}

Status RebalanceMonitor::OnEventClosed(EventId eventId, EventOutcome outcome, TimestampUtc at) {
  return suppressor_.OnEventClosed(eventId, outcome, at);
}

std::uint64_t RebalanceMonitor::ProposalsPublished() const noexcept { return proposals_; }

}  // namespace ts::app
