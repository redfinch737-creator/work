#pragma once
/// @file MonitorFixture.h
/// @brief app::RebalanceMonitor 测试的公共装配（PF-06 评估时机、PF-20 编排）：Fake 全家 + TD-CAL-01 日历 + 测试用 IPortfolioStateProvider。

#include <gtest/gtest.h>

#include <memory>

#include "FakeClock.h"
#include "FakeMiscPorts.h"
#include "FakeNotifier.h"
#include "TdPf.h"
#include "TestHelpers.h"
#include "app/AutoTradingController.h"
#include "app/CalculationGuard.h"
#include "app/RebalanceMonitor.h"
#include "domain/rebalance/RebalancePlanner.h"
#include "domain/rebalance/TriggerSuppressor.h"
#include "domain/rebalance/Triggers.h"

namespace ts::testing {

/// 测试用组合状态来源：返回固定快照；记录调用次数与 ResetBaseline 的参数。
class TestStateProvider final : public app::IPortfolioStateProvider {
 public:
  Result<PortfolioSnapshot> Snapshot() override {
    ++snapshotCalls;
    return snapshot;
  }
  [[nodiscard]] RebalanceBaseline Baseline() const override { return baseline; }
  [[nodiscard]] const ClassFlowAccumulator& Flows() const override { return flows; }
  Result<EffectiveTarget> CurrentEffectiveTarget() override { return target; }
  [[nodiscard]] SuppressionContext Suppression() const override { return suppression; }
  void ResetBaseline(const RebalanceBaseline& b) override {
    ++resetCount;
    baseline = b;
    lastReset = b;
    flows.Reset();
  }

  PortfolioSnapshot snapshot;
  RebalanceBaseline baseline;
  ClassFlowAccumulator flows;
  EffectiveTarget target;
  SuppressionContext suppression;
  int snapshotCalls{0};
  int resetCount{0};
  std::optional<RebalanceBaseline> lastReset;
};

struct MonitorFixture {
  std::unique_ptr<DataTradingCalendar> calendar = LoadTdCalendar();
  fakes::FakeClock clock;
  fakes::FakeAppEventSink events;
  fakes::FakeNotifier notifier;
  app::AutoTradingController autoTrading{true};
  app::CalculationGuard guard{clock, events, notifier, autoTrading};
  TriggerSet triggers;
  fakes::FakeFeeEstimator fees;
  RebalancePlanner planner{PlannerConfig{}, fees};
  TestStateProvider state;
  std::unique_ptr<TriggerSuppressor> suppressor;
  std::unique_ptr<app::RebalanceMonitor> monitor;

  explicit MonitorFixture(TimestampUtc start) : clock(start) {
    EXPECT_TRUE(triggers.Add(std::make_unique<WeightDeviationTrigger>("wd", Pp(5))).ok());
    EXPECT_TRUE(triggers.Add(std::make_unique<ClassPnLTrigger>("pnl", Pp(10))).ok());
    if (calendar) {
      suppressor = std::make_unique<TriggerSuppressor>(SuppressionConfig{}, *calendar);
      monitor = std::make_unique<app::RebalanceMonitor>(*calendar, clock, events, guard, triggers, *suppressor, planner, state,
                                                       RatioRaw(5'000));
    }
  }

  /// 从 TD-PF 样本装入快照与有效目标；基准 = 样本当前类别市值（盈亏 0），除非调用方另设。
  bool LoadSample(const char* path, const PerClass<Money>& baselineValues) {
    auto s = LoadTdPf(path);
    EXPECT_TRUE(s.ok()) << (s.ok() ? "" : s.error().message);
    if (!s) return false;
    state.snapshot = s.value().input.snapshot;
    state.target = s.value().input.target;
    state.baseline = RebalanceBaseline{Utc(2026, 3, 2, 21, 0), baselineValues};
    return true;
  }

  /// 推进 FakeClock 到 t 并在 t 调用一次 1 分钟 K 线收盘评估。
  Status BarClose(TimestampUtc t) {
    EXPECT_TRUE(clock.AdvanceTo(t).ok());
    return monitor->OnMinuteBarClose(t);
  }

  std::size_t SuppressedLogs(SuppressionDecision d) const {
    std::size_t n = 0;
    for (const auto& e : events.Events()) {
      if (e.kind == app::AppEventKind::TriggerSuppressedLog && e.suppression == d) ++n;
    }
    return n;
  }
};

inline PerClass<Money> Values(std::int64_t aRaw, std::int64_t bRaw, std::int64_t cRaw) {
  PerClass<Money> v;
  v[AssetClass::A] = UsdRaw(aRaw);
  v[AssetClass::B] = UsdRaw(bRaw);
  v[AssetClass::C] = UsdRaw(cRaw);
  return v;
}

}  // namespace ts::testing
