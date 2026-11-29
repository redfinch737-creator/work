/// @file PF_06_RebalanceMonitorTest.cpp
/// @brief PF-06.AC5：休市时 Fake 时钟前进 1 小时，事件 0 个（EX-TM-03：周末、临时休市 2025-01-09、收盘后）；
///        对照组：同一组合在 RTH 内产生 1 个再平衡事件；Q-13：含过期行情标的的类别不评估、其他类照常。

#include <gtest/gtest.h>

#include "MonitorFixture.h"
#include "Trace.h"

using namespace ts;
using namespace ts::testing;

namespace {

// TD-PF-05：A 40,000、B 0（目标 30%）、C 60,000 → B、C 偏离 30 个百分点；基准 = 当前市值（盈亏 0）
const PerClass<Money> kPf05Values = Values(400'000'000, 0, 600'000'000);

void RunHourExpectNothing(TimestampUtc start) {
  MonitorFixture f(start);
  ASSERT_NE(f.calendar, nullptr);
  ASSERT_TRUE(f.LoadSample("TD-PF/td-pf-05-empty-class.json", kPf05Values));
  for (int m = 1; m <= 60; ++m) {
    const Status s = f.BarClose(start + Minutes(m));
    EXPECT_TRUE(s.ok()) << m << ": " << (s.ok() ? "" : s.error().message);
  }
  EXPECT_TRUE(f.events.Events().empty());
  EXPECT_EQ(f.monitor->ProposalsPublished(), 0u);
  EXPECT_EQ(f.state.snapshotCalls, 0) << "步骤 1：休市直接返回，不取快照";
  EXPECT_EQ(f.clock.NowUtc(), start + Hours(1));
}

}  // namespace

TEST(Unit_PF_06, T17_WeekendHourProducesNoEvents) {
  Trace({.req = "PF-06", .ac = "PF-06.AC5", .ex = "EX-TM-03", .dataset = "TD-CAL-01,TD-PF-05", .type = 'U'});
  RunHourExpectNothing(Utc(2026, 3, 7, 15, 0));  // 周六
}

TEST(Unit_PF_06, T18_SpecialClosureHourProducesNoEvents) {
  Trace({.req = "PF-06", .ac = "PF-06.AC5", .ex = "EX-TM-03", .dataset = "TD-CAL-01,TD-PF-05", .type = 'U'});
  RunHourExpectNothing(Utc(2025, 1, 9, 15, 0));  // 临时休市
}

TEST(Unit_PF_06, T19_AfterCloseHourProducesNoEvents) {
  Trace({.req = "PF-06", .ac = "PF-06.AC5", .ex = "EX-TM-03", .dataset = "TD-CAL-01,TD-PF-05", .type = 'U'});
  RunHourExpectNothing(Utc(2026, 3, 9, 20, 0));  // 16:00 EDT 收盘后
}

TEST(Unit_PF_06, T20_SamePortfolioDuringRthProducesOneProposal) {
  // 对照组：证明上面的 0 个事件来自"休市不评估"，而不是组合本身不触发
  Trace({.req = "PF-06,PF-10", .ac = "PF-06.AC5,PF-06.AC1", .dataset = "TD-CAL-01,TD-PF-05", .type = 'U'});
  MonitorFixture f(Utc(2026, 3, 9, 14, 59));
  ASSERT_NE(f.calendar, nullptr);
  ASSERT_TRUE(f.LoadSample("TD-PF/td-pf-05-empty-class.json", kPf05Values));
  const Status s = f.BarClose(Utc(2026, 3, 9, 15, 0));
  ASSERT_TRUE(s.ok()) << s.error().message;
  EXPECT_EQ(f.monitor->ProposalsPublished(), 1u);
  ASSERT_EQ(f.events.Count(app::AppEventKind::RebalanceProposal), 1u);
  const app::AppEvent* proposal = nullptr;
  for (const auto& e : f.events.Events()) {
    if (e.kind == app::AppEventKind::RebalanceProposal) proposal = &e;
  }
  ASSERT_NE(proposal, nullptr);
  ASSERT_TRUE(proposal->plan.has_value());
  EXPECT_EQ(proposal->plan->items.size(), 2u);
  ASSERT_EQ(proposal->hits.size(), 2u) << "本分钟内的命中合并为一个事件（EVT-08①）";
  EXPECT_EQ(proposal->hits[0].assetClass, std::optional<AssetClass>(AssetClass::B));
  EXPECT_EQ(proposal->hits[1].assetClass, std::optional<AssetClass>(AssetClass::C));
  EXPECT_NE(proposal->eventId, 0u);
  EXPECT_EQ(proposal->time, Utc(2026, 3, 9, 15, 0));
}

TEST(Unit_PF_06, T21_StalePriceClassIsNotEvaluatedOthersAre) {
  // Q-13：B 类 TSLA 行情过期 → B 的命中丢弃；C 类照常命中 → 事件只含 C 的命中
  Trace({.req = "PF-06,PF-08", .ac = "PF-06.AC1,PF-08.AC3", .dataset = "TD-CAL-01,TD-PF-05", .type = 'U'});
  MonitorFixture f(Utc(2026, 3, 9, 14, 59));
  ASSERT_NE(f.calendar, nullptr);
  ASSERT_TRUE(f.LoadSample("TD-PF/td-pf-05-empty-class.json", kPf05Values));
  auto& rp = f.state.snapshot.prices[Con(900000502)];
  rp.stale = true;
  rp.basis = PriceBasis::LastValidStale;
  rp.usableForTriggers = false;
  rp.usableForOrders = false;
  ASSERT_TRUE(f.BarClose(Utc(2026, 3, 9, 15, 0)).ok());
  ASSERT_EQ(f.events.Count(app::AppEventKind::RebalanceProposal), 1u);
  for (const auto& e : f.events.Events()) {
    if (e.kind != app::AppEventKind::RebalanceProposal) continue;
    ASSERT_FALSE(e.hits.empty());
    for (const auto& h : e.hits) EXPECT_EQ(h.assetClass, std::optional<AssetClass>(AssetClass::C));
  }
}
