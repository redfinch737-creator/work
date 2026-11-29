/// @file PF_10_SupplementTest.cpp
/// @brief P0 实现阶段补充（TST-01①）：有效目标的输入校验与"C 类无 CASH 成员时的现金占位"（RSK-12②、06 Q-16）、
///        计划器拒绝"持仓类别与权重列表类别不一致"、计划原因码英文名。

#include <gtest/gtest.h>

#include "EnumNames.h"
#include "FakeMiscPorts.h"
#include "TestHelpers.h"
#include "Trace.h"
#include "domain/rebalance/EffectiveTarget.h"
#include "domain/rebalance/RebalancePlanner.h"

using namespace ts;
using namespace ts::testing;

namespace {

IntraClassWeight W(std::int64_t conId, int percent) { return IntraClassWeight{ClassMember::Of(Con(conId)), percent}; }

Ratio WeightOf(const EffectiveTarget& et, AssetClass cls, ClassMember m) {
  for (const auto& w : et.memberWeights[cls]) {
    if (w.member == m) return w.weight;
  }
  return RatioRaw(-1);
}

}  // namespace

TEST(Unit_PF_10, T90_EffectiveTargetRejectsInvalidIntraClassWeights) {
  Trace({.req = "PF-10,PF-05", .type = 'U'});
  TargetVersion t;
  t.version = 1;
  t.abc.percent[AssetClass::A] = 50;
  t.abc.percent[AssetClass::C] = 50;
  t.weights[AssetClass::A] = {W(1, 60), W(2, 30)};  // 和 = 90
  t.weights[AssetClass::C] = {IntraClassWeight{ClassMember::Cash(), 100}};
  const auto r = ComputeEffectiveTarget(t, {}, FrozenAllocationMode::CashPlaceholder);
  ASSERT_FALSE(r.ok());
  EXPECT_EQ(r.error().code, ErrorCode::InvalidArgument);
}

TEST(Unit_PF_10, T91_CashPlaceholderAddsCashMemberWhenClassCHasNone) {
  Trace({.req = "PF-10,RSK-12", .type = 'U'});
  // A 50% {X 100}，C 50% {GLD 100}（C 类没有 CASH 成员）；X 冻结 → A 的 50% 移到 C，由新增的 CASH 吸收
  TargetVersion t;
  t.version = 3;
  t.abc.percent[AssetClass::A] = 50;
  t.abc.percent[AssetClass::C] = 50;
  t.weights[AssetClass::A] = {W(1, 100)};
  t.weights[AssetClass::C] = {W(4, 100)};
  const auto r = ComputeEffectiveTarget(t, {Con(1)}, FrozenAllocationMode::CashPlaceholder);
  ASSERT_TRUE(r.ok()) << r.error().message;
  const EffectiveTarget& et = r.value();
  EXPECT_EQ(et.classShare[AssetClass::A], RatioRaw(0));
  EXPECT_EQ(et.classShare[AssetClass::C], RatioRaw(1'000'000));
  EXPECT_EQ(WeightOf(et, AssetClass::A, ClassMember::Of(Con(1))), RatioRaw(0));
  EXPECT_EQ(WeightOf(et, AssetClass::C, ClassMember::Of(Con(4))), RatioRaw(500'000));
  EXPECT_EQ(WeightOf(et, AssetClass::C, ClassMember::Cash()), RatioRaw(500'000));
}

TEST(Unit_PF_10, T92_PlannerRejectsInstrumentHeldInAnotherClass) {
  Trace({.req = "PF-10", .type = 'U'});
  PlannerInput in;
  PortfolioSnapshot& s = in.snapshot;
  s.asOf = Utc(2026, 3, 9, 15, 0);
  in.now = s.asOf;
  InstrumentPosition p;
  p.instrument = Con(900009001);
  p.assetClass = AssetClass::B;  // 持仓记在 B 类，但权重列表把它放在 A 类
  p.core = Shares(10);
  s.positions.push_back(p);
  ResolvedPrice rp;
  rp.price = Px(100);
  s.prices[p.instrument] = rp;
  s.accountCash = Usd(9'000);
  s.brokerNetLiquidation = Usd(10'000);
  in.target.targetVersion = 1;
  in.target.classShare[AssetClass::A] = RatioRaw(100'000);
  in.target.classShare[AssetClass::C] = RatioRaw(900'000);
  in.target.memberWeights[AssetClass::A] = {MemberWeight{ClassMember::Of(p.instrument), RatioRaw(1'000'000)}};
  in.target.memberWeights[AssetClass::C] = {MemberWeight{ClassMember::Cash(), RatioRaw(1'000'000)}};
  fakes::FakeFeeEstimator fees;
  RebalancePlanner planner(PlannerConfig{}, fees);
  const auto plan = planner.Compute(in);
  ASSERT_FALSE(plan.ok());
  EXPECT_EQ(plan.error().code, ErrorCode::InvalidArgument);
}

TEST(Unit_PF_10, T93_PlanReasonNames) {
  Trace({.req = "PF-10", .type = 'U'});
  const auto names = AllEnumNames<PlanReason>([](PlanReason r) { return ToString(r); });
  const std::map<long long, std::string> expected = {{0, "CORE_INSUFFICIENT"}, {1, "LAYER_OVERWEIGHT"}, {2, "INTEGER_SHARES"},
                                                     {3, "CASH_INSUFFICIENT"}, {4, "BELOW_MIN_TRADE"},  {5, "STALE_PRICE"},
                                                     {6, "FROZEN_SYMBOL"}};
  EXPECT_EQ(names, expected);
}
