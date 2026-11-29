#pragma once
/// @file RebalanceMonitor.h
/// @brief 再平衡监控编排：评估时机（PF-06）→ 触发器（PF-06）→ 抑制与冷却（PF-20）→ 计划（PF-10）→ 事件草稿。
///
/// 每次 OnMinuteBarClose(t) 的处理顺序（P0 定义，实现须照此顺序，测试可据此断言）：
/// 1. 若 t 不在 RTH 内（ITradingCalendar::IsWithinRth）→ 什么都不做，返回（PF-06 "休市时不评估"，PF-06.AC5、EX-TM-03）。
/// 2. 从 IPortfolioStateProvider 取快照、基准、资金流、有效目标；ValuePortfolio（PF-07）；ComputeClassPnL（PF-06②）。
///    classEvaluable[cls] = 估值中该类全部标的价格可用于触发（PF-06：含过期行情标的的类别本次不评估）。
/// 3. TriggerSet::EvaluateAll → 命中列表（不可评估类别的命中丢弃）。
/// 4. 对每个命中 TriggerSuppressor::Decide；非 Emit 的发布 TriggerSuppressedLog（规则 8 = "已抑制"）。
/// 5. 若有 Emit 的命中：本分钟内**合并为一个事件**（EVT-08①；P0 只在本次评估内合并）——
///    CheckNetLiquidationDeviation（PF-08⑤，失败 → NetLiqDeviationAlert，不生成计划）→ RebalancePlanner::Compute
///    （经 CalculationGuard，ARC-05）→
///    a. 计划为空（PF-20 规则 4）→ 发布 EmptyPlanBaselineReset，调用 provider.ResetBaseline（基准 = 当前类别市值、时刻 = 本次评估）；
///       不生成事件；并调用 suppressor.OnEmptyPlan 让各 Emit 命中的键进入冷却（06 Q-16b、IR-02）；
///    b. 计划中有 unreachable 类别（PF-10③）→ 每类发布 1 条 ClassUnreachable，suppressor.PauseClass（规则 7；可与 a 叠加）；
///    c. 计划非空 → 分配事件编号，发布 RebalanceProposal，对每个 Emit 命中调用 suppressor.OnEventRaised。
/// 事件结束（同意 / 否决 / 超时 / 作废）由调用方转给 OnEventClosed（P3b 起由 EVT 模块调用）。

#include <cstdint>
#include <set>

#include "app/AppEvents.h"
#include "app/CalculationGuard.h"
#include "domain/common/Result.h"
#include "domain/config/TradingConfig.h"
#include "domain/portfolio/Valuation.h"
#include "domain/ports/IClock.h"
#include "domain/ports/ITradingCalendar.h"
#include "domain/rebalance/Baseline.h"
#include "domain/rebalance/EffectiveTarget.h"
#include "domain/rebalance/RebalancePlanner.h"
#include "domain/rebalance/TriggerSuppressor.h"
#include "domain/rebalance/Triggers.h"

namespace ts::app {

/// @brief 监控所需的组合状态来源（P0 由测试实现；P1a 起由组合服务实现）。
class IPortfolioStateProvider {
 public:
  virtual ~IPortfolioStateProvider() = default;
  /// @return 当前快照（含各标的 ResolvedPrice 与券商净值）；失败：任意（原样返回）
  virtual Result<PortfolioSnapshot> Snapshot() = 0;
  [[nodiscard]] virtual RebalanceBaseline Baseline() const = 0;
  [[nodiscard]] virtual const ClassFlowAccumulator& Flows() const = 0;
  /// @return 当前有效目标（RSK-12 现金占位后）
  virtual Result<EffectiveTarget> CurrentEffectiveTarget() = 0;
  /// @brief 规则 6：各类是否有执行中的再平衡计划；规则 8：是否 Kill Switch 只读
  [[nodiscard]] virtual SuppressionContext Suppression() const = 0;
  /// @brief PF-20 规则 4：计划为空时重置基准（流入累计同时清零）。
  virtual void ResetBaseline(const RebalanceBaseline& baseline) = 0;
};

/// @req PF-06（评估时机、PF-06.AC5）, PF-20（规则 1–4、6–8 的编排）, PF-10（调用）, PF-08⑤, ARC-05.AC2
/// @ex EX-PF-03, EX-PF-05, EX-PF-07, EX-TM-03
class RebalanceMonitor {
 public:
  RebalanceMonitor(const ITradingCalendar& calendar, IClock& clock, IAppEventSink& events, CalculationGuard& guard,
                   TriggerSet& triggers, TriggerSuppressor& suppressor, const RebalancePlanner& planner,
                   IPortfolioStateProvider& state, Ratio netLiqTolerance);

  /// @brief RTH 内每根 1 分钟 K 线收盘时调用（由 K 线合成或回放驱动，ARC-04 EventCategory::BarClose）。
  /// @param barCloseTime K 线收盘时刻
  /// @return 失败：CalculationAborted（ARC-05）、CalendarOutOfRange、快照错误
  Status OnMinuteBarClose(TimestampUtc barCloseTime);

  /// @brief 事件结束（转给 TriggerSuppressor::OnEventClosed）。
  Status OnEventClosed(EventId eventId, EventOutcome outcome, TimestampUtc at);

  /// @brief 已发布的事件数（RebalanceProposal），测试用。
  [[nodiscard]] std::uint64_t ProposalsPublished() const noexcept;

 private:
  const ITradingCalendar& calendar_;
  [[maybe_unused]] IClock& clock_;  // 构造参数按 P0 接口保留；P0 逻辑一律以 barCloseTime / 事件时刻为准（ARC-04 回放一致）
  IAppEventSink& events_;
  CalculationGuard& guard_;
  TriggerSet& triggers_;
  TriggerSuppressor& suppressor_;
  const RebalancePlanner& planner_;
  IPortfolioStateProvider& state_;
  Ratio netLiqTolerance_;
  EventId nextEventId_{1};
  std::uint64_t proposals_{0};
};

}  // namespace ts::app
