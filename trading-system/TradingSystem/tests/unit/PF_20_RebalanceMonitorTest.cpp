/// @file PF_20_RebalanceMonitorTest.cpp
/// @brief PF-20 在监控编排层（app::RebalanceMonitor）的验收：规则 4（EX-PF-07 计划为空 → 事件 0、基准重置；Q-16b 空计划后冷却）、
///        规则 1/2/3/6/7/8 的端到端表现；PF-08⑤（净值偏差告警）与 ARC-05.AC2（溢出 → 计算错误事件 + 自动交易暂停）。

#include <gtest/gtest.h>

#include "MonitorFixture.h"
#include "Trace.h"

using namespace ts;
using namespace ts::testing;

namespace {

const PerClass<Money> kPf05Values = Values(400'000'000, 0, 600'000'000);

const app::AppEvent* FirstOf(const fakes::FakeAppEventSink& s, app::AppEventKind k) {
  for (const auto& e : s.Events()) {
    if (e.kind == k) return &e;
  }
  return nullptr;
}

/// EX-PF-07（v1.2.3，06 C-01：三类同涨 12%）：40,000/30,000/30,000 → 44,800/33,600/33,600；Actual 仍 40/30/30、各成员都在目标 → 计划为空。
/// 盈亏 4,800 ÷ 当前 44,800 = 10.71% ≥ 10%（规格书 PF-06② 口径：相对**当前**市值）→ 三类盈亏触发器都命中。
void LoadUp12Percent(TestStateProvider& st) {
  PortfolioSnapshot& s = st.snapshot;
  s = PortfolioSnapshot{};
  s.asOf = Utc(2026, 3, 10, 15, 0);
  auto add = [&](std::int64_t con, AssetClass cls, std::int64_t shares, std::int64_t priceRaw) {
    InstrumentPosition p;
    p.instrument = Con(con);
    p.assetClass = cls;
    p.core = Shares(shares);
    s.positions.push_back(p);
    ResolvedPrice rp;
    rp.price = PxRaw(priceRaw);
    s.prices[p.instrument] = rp;
  };
  add(900002001, AssetClass::A, 112, 4'000'000);  // SPY* 112 × 400 = 44,800
  add(900002002, AssetClass::B, 40, 3'360'000);   // TSLA* 40 × 336 = 13,440
  add(900002003, AssetClass::B, 120, 1'680'000);  // NVDA* 120 × 168 = 20,160
  add(900002004, AssetClass::C, 300, 1'008'000);  // TLT* 300 × 100.8 = 30,240
  s.accountCash = Usd(3'360);
  s.brokerNetLiquidation = Usd(112'000);
  EffectiveTarget& t = st.target;
  t = EffectiveTarget{};
  t.targetVersion = 1;
  t.classShare[AssetClass::A] = RatioRaw(400'000);
  t.classShare[AssetClass::B] = RatioRaw(300'000);
  t.classShare[AssetClass::C] = RatioRaw(300'000);
  t.memberWeights[AssetClass::A] = {MemberWeight{ClassMember::Of(Con(900002001)), RatioRaw(1'000'000)}};
  t.memberWeights[AssetClass::B] = {MemberWeight{ClassMember::Of(Con(900002002)), RatioRaw(400'000)},
                                    MemberWeight{ClassMember::Of(Con(900002003)), RatioRaw(600'000)}};
  t.memberWeights[AssetClass::C] = {MemberWeight{ClassMember::Of(Con(900002004)), RatioRaw(900'000)},
                                    MemberWeight{ClassMember::Cash(), RatioRaw(100'000)}};
  st.baseline = RebalanceBaseline{Utc(2026, 3, 2, 21, 0), Values(400'000'000, 300'000'000, 300'000'000)};
}

/// Q-16b 算例：A 类只有 ETF-X Core 4 股 @8,500 = 34,000；B 30,000 达标；C = 自由现金 36,000 → A、C 偏离 6 个百分点，计划为空。
void LoadQ16b(TestStateProvider& st) {
  PortfolioSnapshot& s = st.snapshot;
  s = PortfolioSnapshot{};
  auto add = [&](std::int64_t con, AssetClass cls, std::int64_t shares, std::int64_t priceDollars) {
    InstrumentPosition p;
    p.instrument = Con(con);
    p.assetClass = cls;
    p.core = Shares(shares);
    s.positions.push_back(p);
    ResolvedPrice rp;
    rp.price = Px(priceDollars);
    s.prices[p.instrument] = rp;
  };
  add(900003001, AssetClass::A, 4, 8'500);
  add(900003002, AssetClass::B, 100, 300);
  s.accountCash = Usd(36'000);
  s.brokerNetLiquidation = Usd(100'000);
  EffectiveTarget& t = st.target;
  t = EffectiveTarget{};
  t.targetVersion = 1;
  t.classShare[AssetClass::A] = RatioRaw(400'000);
  t.classShare[AssetClass::B] = RatioRaw(300'000);
  t.classShare[AssetClass::C] = RatioRaw(300'000);
  t.memberWeights[AssetClass::A] = {MemberWeight{ClassMember::Of(Con(900003001)), RatioRaw(1'000'000)}};
  t.memberWeights[AssetClass::B] = {MemberWeight{ClassMember::Of(Con(900003002)), RatioRaw(1'000'000)}};
  t.memberWeights[AssetClass::C] = {MemberWeight{ClassMember::Cash(), RatioRaw(1'000'000)}};
  st.baseline = RebalanceBaseline{Utc(2026, 3, 2, 21, 0), Values(340'000'000, 300'000'000, 360'000'000)};  // 盈亏 0
}

}  // namespace

TEST(Unit_PF_20, T15_ExPf07TenPercentRiseDoesNotTrigger) {
  // 需复核（06 C-01 需求变更）：EX-PF-07 的反例——三类同涨 10%（TD-PF-08，基准 40,000/30,000/30,000）：盈亏 4,000 < 当前 44,000 × 10%
  // = 4,400 → 盈亏触发器不命中；Actual 仍 40/30/30 → 权重偏离不命中 → 不计算计划、事件 0、日志 0、基准不变
  Trace({.req = "PF-20,PF-06", .ac = "PF-20.AC4", .ex = "EX-PF-07", .dataset = "TD-CAL-01,TD-PF-08", .rule = "§4.3#4", .type = 'U'});
  MonitorFixture f(Utc(2026, 3, 10, 14, 59));
  ASSERT_NE(f.calendar, nullptr);
  ASSERT_TRUE(f.LoadSample("TD-PF/td-pf-08-all-classes-up.json", Values(400'000'000, 300'000'000, 300'000'000)));
  ASSERT_TRUE(f.BarClose(Utc(2026, 3, 10, 15, 0)).ok());
  EXPECT_EQ(f.state.resetCount, 0);
  EXPECT_EQ(f.events.Count(app::AppEventKind::EmptyPlanBaselineReset), 0u);
  EXPECT_EQ(f.monitor->ProposalsPublished(), 0u);
}

TEST(Unit_PF_20, T16_EmptyPlanAfterPnLTriggerResetsBaselineAndEmitsNoEvent) {
  Trace({.req = "PF-20,PF-06,PF-08", .ac = "PF-20.AC4,PF-08.AC2", .ex = "EX-PF-07", .dataset = "TD-CAL-01", .rule = "§4.3#4", .type = 'U'});
  MonitorFixture f(Utc(2026, 3, 10, 14, 59));
  ASSERT_NE(f.calendar, nullptr);
  LoadUp12Percent(f.state);
  const auto t = Utc(2026, 3, 10, 15, 0);
  ASSERT_TRUE(f.BarClose(t).ok());
  EXPECT_EQ(f.monitor->ProposalsPublished(), 0u);
  EXPECT_EQ(f.events.Count(app::AppEventKind::RebalanceProposal), 0u);
  EXPECT_EQ(f.events.Count(app::AppEventKind::EmptyPlanBaselineReset), 1u) << "只写 1 条日志";
  ASSERT_EQ(f.state.resetCount, 1);
  ASSERT_TRUE(f.state.lastReset.has_value());
  EXPECT_EQ(f.state.lastReset->at, t);
  EXPECT_EQ(f.state.lastReset->classValue, Values(448'000'000, 336'000'000, 336'000'000));
  // 06 Q-16b / IR-02：触发本次计算的三个盈亏键进入冷却
  for (const auto cls : kAllClasses) EXPECT_TRUE(f.suppressor->InCooldown(SuppressionKey{"pnl", cls}, t + Minutes(1))) << ToString(cls);
  ASSERT_TRUE(f.BarClose(t + Minutes(1)).ok());
  EXPECT_EQ(f.state.resetCount, 1) << "重置后盈亏归零，不再触发";
  EXPECT_EQ(f.monitor->ProposalsPublished(), 0u);
}

TEST(Unit_PF_20, T17_EmptyPlanFromDeviationCoolsDownUntilNextOpen) {
  // Q-16b：10:15 命中 → 空计划 → 重置 + 冷却；10:16 起偏离不变 → 冷却、不再计算计划；次日 09:31 再命中 → 再空计划（每天最多 1 次）
  Trace({.req = "PF-20", .ac = "PF-20.AC4,PF-20.AC2", .dataset = "TD-CAL-01", .rule = "§4.3#4,§4.3#2", .type = 'U'});
  MonitorFixture f(Utc(2026, 3, 10, 14, 14));
  ASSERT_NE(f.calendar, nullptr);
  LoadQ16b(f.state);
  ASSERT_TRUE(f.BarClose(Utc(2026, 3, 10, 14, 15)).ok());
  EXPECT_EQ(f.state.resetCount, 1);
  EXPECT_EQ(f.events.Count(app::AppEventKind::EmptyPlanBaselineReset), 1u);
  for (int m = 1; m <= 30; ++m) ASSERT_TRUE(f.BarClose(Utc(2026, 3, 10, 14, 15) + Minutes(m)).ok());
  EXPECT_EQ(f.state.resetCount, 1) << "冷却期间不再计算计划";
  EXPECT_EQ(f.events.Count(app::AppEventKind::EmptyPlanBaselineReset), 1u);
  EXPECT_GE(f.SuppressedLogs(SuppressionDecision::SuppressedCooldown), 30u);
  EXPECT_EQ(f.monitor->ProposalsPublished(), 0u);
  ASSERT_TRUE(f.BarClose(Utc(2026, 3, 11, 13, 31)).ok());
  EXPECT_EQ(f.state.resetCount, 2);
  EXPECT_EQ(f.monitor->ProposalsPublished(), 0u);
}

TEST(Unit_PF_20, T18_PersistentDeviationKeepsAtMostOnePendingEvent) {
  Trace({.req = "PF-20", .ac = "PF-20.AC1", .dataset = "TD-CAL-01,TD-PF-05", .rule = "§4.3#1", .type = 'U'});
  MonitorFixture f(Utc(2026, 3, 9, 14, 59));
  ASSERT_NE(f.calendar, nullptr);
  ASSERT_TRUE(f.LoadSample("TD-PF/td-pf-05-empty-class.json", kPf05Values));
  for (int m = 0; m < 30; ++m) ASSERT_TRUE(f.BarClose(Utc(2026, 3, 9, 15, 0) + Minutes(m)).ok());
  EXPECT_EQ(f.monitor->ProposalsPublished(), 1u);
  EXPECT_EQ(f.events.Count(app::AppEventKind::RebalanceProposal), 1u);
  EXPECT_GE(f.SuppressedLogs(SuppressionDecision::SuppressedPendingEvent), 29u);
  EXPECT_EQ(f.suppressor->PendingCount(SuppressionKey{"wd", AssetClass::B}), 1u);
}

TEST(Unit_PF_20, T19_RejectedProposalCoolsDownThenReturnsNextDay) {
  Trace({.req = "PF-20", .ac = "PF-20.AC2", .ex = "EX-PF-05", .dataset = "TD-CAL-01,TD-PF-05", .rule = "§4.3#2", .type = 'U'});
  MonitorFixture f(Utc(2026, 3, 9, 14, 59));
  ASSERT_NE(f.calendar, nullptr);
  ASSERT_TRUE(f.LoadSample("TD-PF/td-pf-05-empty-class.json", kPf05Values));
  ASSERT_TRUE(f.BarClose(Utc(2026, 3, 9, 15, 0)).ok());
  const auto* p = FirstOf(f.events, app::AppEventKind::RebalanceProposal);
  ASSERT_NE(p, nullptr);
  const EventId id = p->eventId;
  ASSERT_TRUE(f.monitor->OnEventClosed(id, EventOutcome::Rejected, Utc(2026, 3, 9, 15, 5)).ok());
  for (int m = 6; m < 60; ++m) ASSERT_TRUE(f.BarClose(Utc(2026, 3, 9, 15, 0) + Minutes(m)).ok());
  EXPECT_EQ(f.monitor->ProposalsPublished(), 1u);
  EXPECT_GE(f.SuppressedLogs(SuppressionDecision::SuppressedCooldown), 54u);
  ASSERT_TRUE(f.BarClose(Utc(2026, 3, 10, 13, 31)).ok());
  EXPECT_EQ(f.monitor->ProposalsPublished(), 2u);
}

TEST(Unit_PF_20, T20_TriggerAt1535DeferredAndReevaluatedNextMorning) {
  Trace({.req = "PF-20", .ac = "PF-20.AC3", .dataset = "TD-CAL-01,TD-PF-05", .rule = "§4.3#3", .type = 'U'});
  MonitorFixture f(Utc(2026, 3, 9, 19, 34));
  ASSERT_NE(f.calendar, nullptr);
  ASSERT_TRUE(f.LoadSample("TD-PF/td-pf-05-empty-class.json", kPf05Values));
  ASSERT_TRUE(f.BarClose(Utc(2026, 3, 9, 19, 35)).ok());  // 15:35 EDT
  EXPECT_EQ(f.monitor->ProposalsPublished(), 0u);
  EXPECT_GE(f.SuppressedLogs(SuppressionDecision::DeferredToNextOpen), 1u);
  ASSERT_TRUE(f.BarClose(Utc(2026, 3, 10, 13, 31)).ok());  // 次日 09:31 EDT
  EXPECT_EQ(f.monitor->ProposalsPublished(), 1u);
}

TEST(Unit_PF_20, T21_PlanExecutingClassesProduceNoNewEvents) {
  Trace({.req = "PF-20", .ac = "PF-20.AC6", .dataset = "TD-CAL-01,TD-PF-05", .rule = "§4.3#6", .type = 'U'});
  MonitorFixture f(Utc(2026, 3, 9, 14, 59));
  ASSERT_NE(f.calendar, nullptr);
  ASSERT_TRUE(f.LoadSample("TD-PF/td-pf-05-empty-class.json", kPf05Values));
  f.state.suppression.classPlanExecuting[AssetClass::B] = true;
  f.state.suppression.classPlanExecuting[AssetClass::C] = true;
  for (int m = 0; m < 10; ++m) ASSERT_TRUE(f.BarClose(Utc(2026, 3, 9, 15, 0) + Minutes(m)).ok());
  EXPECT_EQ(f.monitor->ProposalsPublished(), 0u);
  EXPECT_GE(f.SuppressedLogs(SuppressionDecision::SuppressedPlanExecuting), 10u);
}

TEST(Unit_PF_20, T22_UnreachableClassPausesItsTriggers) {
  // PF-10③ / §4.3#7：TD-PF-09（Target 0/0/100）B 类 unreachable → ClassUnreachable、PauseClass(B)；之后 B 类事件 0 个
  Trace({.req = "PF-20,PF-10", .ac = "PF-20.AC7", .ex = "EX-NM-04", .dataset = "TD-CAL-01,TD-PF-09", .rule = "§4.3#7", .type = 'U'});
  MonitorFixture f(Utc(2026, 3, 9, 14, 59));
  ASSERT_NE(f.calendar, nullptr);
  ASSERT_TRUE(f.LoadSample("TD-PF/td-pf-09-target-0-0-100.json", Values(200'000'000, 46'500'000, 753'500'000)));
  ASSERT_TRUE(f.BarClose(Utc(2026, 3, 9, 15, 0)).ok());
  EXPECT_EQ(f.events.Count(app::AppEventKind::ClassUnreachable), 1u);
  EXPECT_TRUE(f.suppressor->IsClassPaused(AssetClass::B));
  EXPECT_EQ(f.monitor->ProposalsPublished(), 1u);
  const auto* u = FirstOf(f.events, app::AppEventKind::ClassUnreachable);
  ASSERT_NE(u, nullptr);
  EXPECT_EQ(u->assetClass, std::optional<AssetClass>(AssetClass::B));
}

TEST(Unit_PF_20, T23_ReadOnlyLogsSuppressedAndEmitsNothing) {
  Trace({.req = "PF-20", .ac = "PF-20.AC8", .dataset = "TD-CAL-01,TD-PF-05", .rule = "§4.3#8", .type = 'U'});
  MonitorFixture f(Utc(2026, 3, 9, 14, 59));
  ASSERT_NE(f.calendar, nullptr);
  ASSERT_TRUE(f.LoadSample("TD-PF/td-pf-05-empty-class.json", kPf05Values));
  f.state.suppression.readOnly = true;
  ASSERT_TRUE(f.BarClose(Utc(2026, 3, 9, 15, 0)).ok());
  EXPECT_EQ(f.monitor->ProposalsPublished(), 0u);
  EXPECT_EQ(f.events.Count(app::AppEventKind::RebalanceProposal), 0u);
  EXPECT_GE(f.SuppressedLogs(SuppressionDecision::SuppressedReadOnly), 1u) << "日志有'已抑制'";
}

TEST(Unit_PF_20, T24_NetLiqDeviationAlertsAndSkipsPlan) {
  Trace({.req = "PF-08,PF-20", .ac = "PF-08.AC4", .dataset = "TD-CAL-01,TD-PF-05", .type = 'U'});
  MonitorFixture f(Utc(2026, 3, 9, 14, 59));
  ASSERT_NE(f.calendar, nullptr);
  ASSERT_TRUE(f.LoadSample("TD-PF/td-pf-05-empty-class.json", kPf05Values));
  f.state.snapshot.brokerNetLiquidation = Usd(99'400);  // 本地 100,000：偏差 0.6036% > 0.5%
  ASSERT_TRUE(f.BarClose(Utc(2026, 3, 9, 15, 0)).ok());
  EXPECT_EQ(f.events.Count(app::AppEventKind::NetLiqDeviationAlert), 1u);
  EXPECT_EQ(f.monitor->ProposalsPublished(), 0u);
}

TEST(Unit_PF_20, T25_OverflowDuringEvaluationAbortsAndPausesAutoTrading) {
  Trace({.req = "ARC-05,PF-06", .ac = "ARC-05.AC2", .ex = "EX-NM-01", .dataset = "TD-CAL-01,TD-PF-05", .type = 'U'});
  MonitorFixture f(Utc(2026, 3, 9, 14, 59));
  ASSERT_NE(f.calendar, nullptr);
  ASSERT_TRUE(f.LoadSample("TD-PF/td-pf-05-empty-class.json", kPf05Values));
  f.state.snapshot.prices[Con(900000501)].price = PxRaw(900'000'000'000'000'000);  // × 100 股 → 溢出
  const Status s = f.BarClose(Utc(2026, 3, 9, 15, 0));
  ASSERT_FALSE(s.ok());
  EXPECT_EQ(s.error().code, ErrorCode::CalculationAborted);
  EXPECT_EQ(f.events.Count(app::AppEventKind::CalculationError), 1u);
  EXPECT_FALSE(f.autoTrading.IsActive());
  EXPECT_EQ(f.monitor->ProposalsPublished(), 0u);
}
