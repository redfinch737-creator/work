/// @file PF_10_RebalancePlannerTest.cpp
/// @brief PF-10 再平衡计划（PF-10.AC1..AC3）、PF-03（某类为 0）、EX-PF-06/07/13/15、有效目标（RSK-12② 的 P0 计算部分）。
///        预期值全部来自 testdata/TD-PF（Agent4 手算，计算过程写在每个 JSON 的 calculation 中）与 06-p0-clarifications 的算例。

#include <gtest/gtest.h>

#include <algorithm>
#include <string>

#include "FakeMiscPorts.h"
#include "TdPf.h"
#include "TestHelpers.h"
#include "Trace.h"
#include "domain/rebalance/EffectiveTarget.h"
#include "domain/rebalance/RebalancePlanner.h"

namespace {

using namespace ts;
using namespace ts::testing;

std::string Join(const std::vector<std::string>& v) {
  std::string s;
  for (const auto& x : v) s += "\n  " + x;
  return s;
}

/// 读取样本 → 计算 → 与 expected 逐字段比较（PF-10.AC1）。
void RunTdPf(const char* path) {
  auto loaded = LoadTdPf(path);
  ASSERT_TRUE(loaded.ok()) << loaded.error().message;
  const TdPfSample& s = loaded.value();
  ASSERT_EQ(s.reviewedBy, "Agent4") << "未复核的样本不得作为 PF-10.AC1 的依据（§6.3）";
  fakes::FakeFeeEstimator fees(s.feePerOrder, s.feePerShare);
  RebalancePlanner planner(PlannerConfig{}, fees);
  const auto plan = planner.Compute(s.input);
  const std::string expectedError = ExpectedErrorName(s);
  if (!expectedError.empty()) {
    ASSERT_FALSE(plan.ok()) << s.id << " 期望失败 " << expectedError;
    EXPECT_EQ(ErrorCodeName(plan.error().code), expectedError) << s.id;
    return;
  }
  ASSERT_TRUE(plan.ok()) << s.id << ": " << plan.error().message;
  const auto diffs = ComparePlan(s.json.at("expected").at("plan"), plan.value());
  EXPECT_TRUE(diffs.empty()) << s.id << " 与预期不一致：" << Join(diffs);
}

}  // namespace

// ---------------------------------------------------------------- PF-10.AC1：每个 TD-PF 样本一个测试
TEST(Unit_PF_10, T01_TdPf01RegularPlanMatchesExpected) {
  Trace({.req = "PF-10", .ac = "PF-10.AC1,PF-10.AC3", .dataset = "TD-PF-01", .type = 'U'});
  RunTdPf("TD-PF/td-pf-01-regular.json");
}

TEST(Unit_PF_10, T02_TdPf02OneSharePosition) {
  Trace({.req = "PF-10", .ac = "PF-10.AC1", .ex = "EX-PF-13", .dataset = "TD-PF-02", .type = 'U'});
  RunTdPf("TD-PF/td-pf-02-one-share.json");
}

TEST(Unit_PF_10, T03_TdPf03HighPriceBrkaIntegerSharesResidual) {
  Trace({.req = "PF-10", .ac = "PF-10.AC1,PF-10.AC3", .ex = "EX-PF-13", .dataset = "TD-PF-03", .type = 'U'});
  RunTdPf("TD-PF/td-pf-03-high-price-brka.json");
}

TEST(Unit_PF_10, T04_TdPf04ZeroCashFundedBySellsWithFees) {
  Trace({.req = "PF-10", .ac = "PF-10.AC1", .ex = "EX-PF-13", .dataset = "TD-PF-04", .type = 'U'});
  RunTdPf("TD-PF/td-pf-04-zero-cash-with-fees.json");
}

TEST(Unit_PF_10, T05_TdPf05EmptyClassFullyBought) {
  Trace({.req = "PF-10", .ac = "PF-10.AC1", .ex = "EX-PF-13", .dataset = "TD-PF-05", .type = 'U'});
  RunTdPf("TD-PF/td-pf-05-empty-class.json");
}

TEST(Unit_PF_10, T06_TdPf06CoreInsufficientSellCappedAtWholeShares) {
  Trace({.req = "PF-10", .ac = "PF-10.AC1,PF-10.AC3", .dataset = "TD-PF-06", .type = 'U'});
  RunTdPf("TD-PF/td-pf-06-core-insufficient.json");
}

TEST(Unit_PF_10, T07_TdPf07CoreTargetNegativeRedistributed) {
  Trace({.req = "PF-10", .ac = "PF-10.AC1,PF-10.AC2", .ex = "EX-PF-06", .dataset = "TD-PF-07", .type = 'U'});
  RunTdPf("TD-PF/td-pf-07-core-target-negative.v2.json");
}

TEST(Unit_PF_10, T08_TdPf08AllClassesUpPlanEmpty) {
  Trace({.req = "PF-10,PF-20", .ac = "PF-10.AC1", .ex = "EX-PF-07", .dataset = "TD-PF-08", .type = 'U'});
  RunTdPf("TD-PF/td-pf-08-all-classes-up.json");
}

TEST(Unit_PF_10, T09_TdPf09Target0_0_100SellsCoreOnly) {
  // 需复核（需求变更 Q-03）
  Trace({.req = "PF-10,PF-03", .ac = "PF-10.AC1,PF-10.AC3", .ex = "EX-NM-04", .dataset = "TD-PF-09", .type = 'U'});
  RunTdPf("TD-PF/td-pf-09-target-0-0-100.json");
}

TEST(Unit_PF_10, T10_TdPf10FractionalSharesStayInCore) {
  Trace({.req = "PF-10", .ac = "PF-10.AC1", .ex = "EX-PF-15", .dataset = "TD-PF-10", .rule = "§4.1 小数股", .type = 'U'});
  RunTdPf("TD-PF/td-pf-10-fractional-shares.json");
}

TEST(Unit_PF_10, T11_TdPf11FrozenSymbolNotBought) {
  Trace({.req = "PF-10", .ac = "PF-10.AC1,PF-10.AC3", .dataset = "TD-PF-11", .rule = "§4.2#13", .type = 'U'});
  RunTdPf("TD-PF/td-pf-11-frozen-symbol.json");
}

TEST(Unit_PF_10, T12_TdPf12SwingLayerCashPlanEmpty) {
  Trace({.req = "PF-10,PF-07", .ac = "PF-10.AC1", .ex = "EX-PF-01", .dataset = "TD-PF-12", .type = 'U'});
  RunTdPf("TD-PF/td-pf-12-swing-sold-layer-cash.json");
}

TEST(Unit_PF_10, T13_TdPf13IntradaySoldPlanEmpty) {
  Trace({.req = "PF-10,PF-07", .ac = "PF-10.AC1", .ex = "EX-PF-02", .dataset = "TD-PF-13", .type = 'U'});
  // 06 IR-03：LoadTdPf 把 positions[].intraday_unsettled_cash 写入 InstrumentPosition::intradayUnsettledCash
  RunTdPf("TD-PF/td-pf-13-intraday-quota-sold.json");
}

TEST(Unit_PF_10, T14_TdPf14NetLiqDeviationNoPlan) {
  Trace({.req = "PF-10,PF-08", .ac = "PF-10.AC1,PF-08.AC4", .dataset = "TD-PF-14", .type = 'U'});
  RunTdPf("TD-PF/td-pf-14-net-liq-deviation.json");
}

TEST(Unit_PF_10, T15_TdPf15CashInsufficientBuyNotScaled) {
  Trace({.req = "PF-10", .ac = "PF-10.AC1,PF-10.AC3", .dataset = "TD-PF-15", .type = 'U'});
  RunTdPf("TD-PF/td-pf-15-cash-insufficient.json");
}

TEST(Unit_PF_10, T16_TdPf16CashBufferRaiseDeductedInClass) {
  Trace({.req = "PF-10,PF-05", .ac = "PF-10.AC1,PF-05.AC3", .dataset = "TD-PF-16", .type = 'U'});
  RunTdPf("TD-PF/td-pf-16-cash-buffer-raise.json");
}

// ---------------------------------------------------------------- PF-10.AC2（EX-PF-06）显式断言
TEST(Unit_PF_10, T17_ExPf06NoTslaOrderAndNvdaTargetReducedTo15000) {
  Trace({.req = "PF-10", .ac = "PF-10.AC2", .ex = "EX-PF-06", .dataset = "TD-PF-07", .type = 'U'});
  auto s = LoadTdPf("TD-PF/td-pf-07-core-target-negative.v2.json");
  ASSERT_TRUE(s.ok()) << s.error().message;
  fakes::FakeFeeEstimator fees;
  RebalancePlanner planner(PlannerConfig{}, fees);
  const auto plan = planner.Compute(s.value().input);
  ASSERT_TRUE(plan.ok()) << plan.error().message;
  for (const auto& item : plan.value().items) EXPECT_NE(item.instrument, Con(900000102)) << "不得下 TSLA 单";
  bool sawNvda = false;
  for (const auto& m : plan.value().members) {
    if (m.member == ClassMember::Of(Con(900000103))) {
      sawNvda = true;
      EXPECT_EQ(m.coreTargetFinal, Usd(15'000));
    }
    if (m.member == ClassMember::Of(Con(900000102))) {
      EXPECT_EQ(m.coreTargetRaw, Usd(-3'000));
      EXPECT_EQ(m.coreTargetFinal, Usd(0));
      EXPECT_EQ(m.plannedShares, 0);
    }
  }
  EXPECT_TRUE(sawNvda);
}

// ---------------------------------------------------------------- PF-10.AC3：偏离 ≥ 1 个百分点的类别都带原因
TEST(Unit_PF_10, T18_EveryClassDeviatingAtLeast1ppHasReason) {
  // 修复轮（07 A4-05）：加入 TD-PF-20（A、C 偏离恰好 1.000000pp，"≥ 1 个百分点"含等于）
  Trace({.req = "PF-10", .ac = "PF-10.AC3", .dataset = "TD-PF-03,TD-PF-09,TD-PF-20", .type = 'U'});
  for (const char* path : {"TD-PF/td-pf-03-high-price-brka.json", "TD-PF/td-pf-09-target-0-0-100.json",
                           "TD-PF/td-pf-20-deviation-exactly-1pp.json"}) {
    auto s = LoadTdPf(path);
    ASSERT_TRUE(s.ok()) << s.error().message;
    fakes::FakeFeeEstimator fees;
    RebalancePlanner planner(PlannerConfig{}, fees);
    const auto plan = planner.Compute(s.value().input);
    ASSERT_TRUE(plan.ok()) << path << ": " << plan.error().message;
    int deviating = 0;
    for (const auto cls : kAllClasses) {
      const auto& c = plan.value().classes[cls];
      if (c.projectedDeviationPp >= Pp(1)) {
        ++deviating;
        EXPECT_FALSE(c.reasons.empty()) << path << " 类 " << ToString(cls);
      }
    }
    EXPECT_GE(deviating, 1) << path << " 应至少有一类偏离 ≥ 1 个百分点（样本设计）";
  }
}

// ---------------------------------------------------------------- Q-07：精确有理数一次取整
namespace {

/// 单标的小样本：A 类只有 X（Core core 股 @100），B 为空，C 只有 CASH；A 份额 1%、C 99%。
PlannerInput OneInstrumentInput(std::int64_t netLiqRaw, Quantity core, Price price) {
  PlannerInput in;
  PortfolioSnapshot& s = in.snapshot;
  s.asOf = Utc(2026, 3, 9, 15, 0);
  in.now = s.asOf;
  InstrumentPosition p;
  p.instrument = Con(900009001);
  p.assetClass = AssetClass::A;
  p.core = core;
  s.positions.push_back(p);
  ResolvedPrice rp;
  rp.price = price;
  s.prices[p.instrument] = rp;
  const std::int64_t holdingRaw = core.raw() * price.raw() / 10'000;  // 样本中均为整数结果
  s.accountCash = Money::FromRaw(netLiqRaw - holdingRaw);
  s.brokerNetLiquidation = Money::FromRaw(netLiqRaw);
  in.target.targetVersion = 1;
  in.target.classShare[AssetClass::A] = RatioRaw(10'000);   // 1%
  in.target.classShare[AssetClass::C] = RatioRaw(990'000);  // 99%
  in.target.memberWeights[AssetClass::A] = {MemberWeight{ClassMember::Of(p.instrument), RatioRaw(1'000'000)}};
  in.target.memberWeights[AssetClass::C] = {MemberWeight{ClassMember::Cash(), RatioRaw(1'000'000)}};
  return in;
}

std::int64_t PlannedSharesOf(const RebalancePlan& plan, InstrumentId id) {
  for (const auto& m : plan.members) {
    if (m.member == ClassMember::Of(id)) return m.plannedShares;
  }
  return 999'999;
}

}  // namespace

TEST(Unit_PF_10, T19_BuyFloorUsesExactRationalNotPreRounded) {
  // NAV 49,999.96 × 1% = 499.9996；d = 4.999996 → floor 4（先舍入到 10⁻⁴ 会得 5）
  Trace({.req = "PF-10,ARC-05", .ac = "PF-10.AC1", .type = 'U'});
  fakes::FakeFeeEstimator fees;
  RebalancePlanner planner(PlannerConfig{}, fees);
  const auto plan = planner.Compute(OneInstrumentInput(499'999'600, Shares(0), Px(100)));
  ASSERT_TRUE(plan.ok()) << plan.error().message;
  EXPECT_EQ(PlannedSharesOf(plan.value(), Con(900009001)), 4);
  ASSERT_EQ(plan.value().items.size(), 1u);
  EXPECT_EQ(plan.value().items[0].shares, 4);
  EXPECT_EQ(plan.value().items[0].side, Side::Buy);
  EXPECT_EQ(plan.value().items[0].estimatedAmount, Usd(400));
}

TEST(Unit_PF_10, T20_SellCeilUsesExactRationalNotPreRounded) {
  // Core 10 股 @100，Core 目标 499.9996 → d = −5.000004 → ceil 6（先舍入会得 5）
  Trace({.req = "PF-10,ARC-05", .ac = "PF-10.AC1", .type = 'U'});
  fakes::FakeFeeEstimator fees;
  RebalancePlanner planner(PlannerConfig{}, fees);
  const auto plan = planner.Compute(OneInstrumentInput(499'999'600, Shares(10), Px(100)));
  ASSERT_TRUE(plan.ok()) << plan.error().message;
  EXPECT_EQ(PlannedSharesOf(plan.value(), Con(900009001)), -6);
  ASSERT_EQ(plan.value().items.size(), 1u);
  EXPECT_EQ(plan.value().items[0].side, Side::Sell);
  EXPECT_EQ(plan.value().items[0].shares, 6);
}

TEST(Unit_PF_10, T21_MinTradeStrictlyLessSkipsEqualPlaces) {
  // Q-07：最小交易额 200；金额 < 200 不下单（BELOW_MIN_TRADE），= 200 下单。
  Trace({.req = "PF-10", .ac = "PF-10.AC1,PF-10.AC3", .type = 'U'});
  fakes::FakeFeeEstimator fees;
  RebalancePlanner planner(PlannerConfig{}, fees);
  {  // 价格 150：NAV 27,000 × 1% = 270 → d = 1.8 → floor 1 → 150 < 200
    const auto plan = planner.Compute(OneInstrumentInput(270'000'000, Shares(0), Px(150)));
    ASSERT_TRUE(plan.ok()) << plan.error().message;
    EXPECT_TRUE(plan.value().items.empty());
    ASSERT_EQ(plan.value().members.size(), 2u);
    EXPECT_EQ(plan.value().members[0].plannedShares, 0);
    EXPECT_EQ(plan.value().members[0].reasons, std::vector<PlanReason>{PlanReason::BELOW_MIN_TRADE});
  }
  {  // 价格 200：NAV 30,000 × 1% = 300 → d = 1.5 → floor 1 → 200 = 200 → 下单
    const auto plan = planner.Compute(OneInstrumentInput(300'000'000, Shares(0), Px(200)));
    ASSERT_TRUE(plan.ok()) << plan.error().message;
    ASSERT_EQ(plan.value().items.size(), 1u);
    EXPECT_EQ(plan.value().items[0].shares, 1);
    EXPECT_EQ(plan.value().items[0].estimatedAmount, Usd(200));
  }
}

TEST(Unit_PF_10, T22_StalePriceMemberNotOrderedReasonStalePrice) {
  // PF-08④：过期标的不生成订单，原因 STALE_PRICE（TD-PF-01 中把 TSLA 标为过期；其余不断言）
  Trace({.req = "PF-10,PF-08", .ac = "PF-10.AC3,PF-08.AC3", .dataset = "TD-PF-01", .type = 'U'});
  auto s = LoadTdPf("TD-PF/td-pf-01-regular.json");
  ASSERT_TRUE(s.ok()) << s.error().message;
  PlannerInput in = s.value().input;
  auto& rp = in.snapshot.prices[Con(900000103)];
  rp.stale = true;
  rp.basis = PriceBasis::LastValidStale;
  rp.usableForOrders = false;
  rp.usableForTriggers = false;
  fakes::FakeFeeEstimator fees;
  RebalancePlanner planner(PlannerConfig{}, fees);
  const auto plan = planner.Compute(in);
  ASSERT_TRUE(plan.ok()) << plan.error().message;
  for (const auto& item : plan.value().items) EXPECT_NE(item.instrument, Con(900000103));
  bool found = false;
  for (const auto& m : plan.value().members) {
    if (m.member == ClassMember::Of(Con(900000103))) {
      found = true;
      EXPECT_EQ(m.plannedShares, 0);
      EXPECT_NE(std::find(m.reasons.begin(), m.reasons.end(), PlanReason::STALE_PRICE), m.reasons.end());
    }
  }
  EXPECT_TRUE(found);
}

TEST(Unit_PF_10, T23_NetLiqDeviationExactlyHalfPercentStillPlans) {
  // Q-10：本地 100,500 vs 券商 100,000 = 0.5%，严格大于才失败 → 计划照常生成
  Trace({.req = "PF-10,PF-08", .ac = "PF-08.AC4", .dataset = "TD-PF-14", .type = 'U'});
  auto s = LoadTdPf("TD-PF/td-pf-14-net-liq-deviation.json");
  ASSERT_TRUE(s.ok()) << s.error().message;
  PlannerInput in = s.value().input;
  in.snapshot.accountCash = Usd(30'500);
  fakes::FakeFeeEstimator fees;
  RebalancePlanner planner(PlannerConfig{}, fees);
  const auto plan = planner.Compute(in);
  EXPECT_TRUE(plan.ok()) << plan.error().message;
}

TEST(Unit_PF_10, T24_MissingBrokerNetLiqIsInvalidArgument) {
  Trace({.req = "PF-10,PF-08", .ac = "PF-08.AC4", .dataset = "TD-PF-01", .type = 'U'});
  auto s = LoadTdPf("TD-PF/td-pf-01-regular.json");
  ASSERT_TRUE(s.ok()) << s.error().message;
  PlannerInput in = s.value().input;
  in.snapshot.brokerNetLiquidation.reset();
  fakes::FakeFeeEstimator fees;
  RebalancePlanner planner(PlannerConfig{}, fees);
  const auto plan = planner.Compute(in);
  ASSERT_FALSE(plan.ok());
  EXPECT_EQ(plan.error().code, ErrorCode::InvalidArgument);
}

TEST(Unit_PF_10, T25_HeldInstrumentMissingFromNonZeroClassWeightsIsInvalid) {
  // Q-03 第 1 条：有效目标 > 0 的类若有持仓标的不在权重列表中 → InvalidArgument
  Trace({.req = "PF-10,PF-03", .ac = "PF-10.AC1", .dataset = "TD-PF-01", .type = 'U'});
  auto s = LoadTdPf("TD-PF/td-pf-01-regular.json");
  ASSERT_TRUE(s.ok()) << s.error().message;
  PlannerInput in = s.value().input;
  in.target.memberWeights[AssetClass::A] = {MemberWeight{ClassMember::Of(Con(900000101)), RatioRaw(1'000'000)}};  // 去掉 QQQ
  fakes::FakeFeeEstimator fees;
  RebalancePlanner planner(PlannerConfig{}, fees);
  const auto plan = planner.Compute(in);
  ASSERT_FALSE(plan.ok());
  EXPECT_EQ(plan.error().code, ErrorCode::InvalidArgument);
}

// ---------------------------------------------------------------- 有效目标（PF-10① 的输入；Q-16）
TEST(Unit_PF_10, T26_EffectiveTargetCashPlaceholderMatchesTdPf11) {
  Trace({.req = "PF-10,RSK-12", .ac = "PF-10.AC1", .dataset = "TD-PF-11", .type = 'U'});
  auto s = LoadTdPf("TD-PF/td-pf-11-frozen-symbol.json");
  ASSERT_TRUE(s.ok()) << s.error().message;
  const auto et = ComputeEffectiveTarget(s.value().target, s.value().frozen, FrozenAllocationMode::CashPlaceholder);
  ASSERT_TRUE(et.ok()) << et.error().message;
  const auto diffs = CompareEffectiveTarget(s.value().json.at("input").at("effective_target"), et.value());
  EXPECT_TRUE(diffs.empty()) << Join(diffs);
  EXPECT_EQ(et.value().frozen, s.value().frozen);
  EXPECT_EQ(et.value().targetVersion, 1);
}

namespace {

TargetVersion MakeTarget(int a, int b, int c, std::vector<IntraClassWeight> wa, std::vector<IntraClassWeight> wb,
                         std::vector<IntraClassWeight> wc) {
  TargetVersion t;
  t.version = 3;
  t.abc.percent[AssetClass::A] = a;
  t.abc.percent[AssetClass::B] = b;
  t.abc.percent[AssetClass::C] = c;
  t.weights[AssetClass::A] = std::move(wa);
  t.weights[AssetClass::B] = std::move(wb);
  t.weights[AssetClass::C] = std::move(wc);
  return t;
}

IntraClassWeight W(std::int64_t con, int pct) { return IntraClassWeight{ClassMember::Of(Con(con)), pct}; }
IntraClassWeight WCash(int pct) { return IntraClassWeight{ClassMember::Cash(), pct}; }

}  // namespace

TEST(Unit_PF_10, T27_EffectiveTargetWithoutFrozenEqualsTarget) {
  Trace({.req = "PF-10", .ac = "PF-10.AC1", .type = 'U'});
  const auto t = MakeTarget(40, 30, 30, {W(1, 100)}, {W(2, 40), W(3, 60)}, {W(4, 50), WCash(50)});
  const auto et = ComputeEffectiveTarget(t, {}, FrozenAllocationMode::CashPlaceholder);
  ASSERT_TRUE(et.ok()) << et.error().message;
  EXPECT_EQ(et.value().classShare[AssetClass::A], RatioRaw(400'000));
  EXPECT_EQ(et.value().classShare[AssetClass::B], RatioRaw(300'000));
  EXPECT_EQ(et.value().classShare[AssetClass::C], RatioRaw(300'000));
  ASSERT_EQ(et.value().memberWeights[AssetClass::B].size(), 2u);
  EXPECT_EQ(et.value().memberWeights[AssetClass::B][0].weight, RatioRaw(400'000));
  EXPECT_EQ(et.value().memberWeights[AssetClass::B][1].weight, RatioRaw(600'000));
  ASSERT_EQ(et.value().memberWeights[AssetClass::C].size(), 2u);
  EXPECT_TRUE(et.value().memberWeights[AssetClass::C][1].member.IsCash());
  EXPECT_EQ(et.value().memberWeights[AssetClass::C][1].weight, RatioRaw(500'000));
  EXPECT_EQ(et.value().targetVersion, 3);
}

TEST(Unit_PF_10, T28_EffectiveTargetRedistributeInClass) {
  // Q-16 算例：B：TSLA 50（冻结）/ NVDA 30 / QCOM 20 → NVDA 0.600000、QCOM 0.400000；类别比例不变
  Trace({.req = "PF-10,RSK-12", .ac = "PF-10.AC1", .type = 'U'});
  const auto t = MakeTarget(40, 30, 30, {W(1, 100)}, {W(2, 50), W(3, 30), W(5, 20)}, {W(4, 50), WCash(50)});
  const auto et = ComputeEffectiveTarget(t, {Con(2)}, FrozenAllocationMode::RedistributeInClass);
  ASSERT_TRUE(et.ok()) << et.error().message;
  EXPECT_EQ(et.value().classShare[AssetClass::B], RatioRaw(300'000));
  EXPECT_EQ(et.value().classShare[AssetClass::C], RatioRaw(300'000));
  const auto& b = et.value().memberWeights[AssetClass::B];
  ASSERT_EQ(b.size(), 3u);
  EXPECT_EQ(b[0].member, ClassMember::Of(Con(2)));
  EXPECT_EQ(b[0].weight, RatioRaw(0));
  EXPECT_EQ(b[1].weight, RatioRaw(600'000));
  EXPECT_EQ(b[2].weight, RatioRaw(400'000));
}

TEST(Unit_PF_10, T29_EffectiveTargetRedistributeFallsBackToCashPlaceholder) {
  // EX-RS-03 / Q-16：B 类只有 TSLA，选"自动分给同类" → 无可分对象 → 现金占位 → 40/0/60；C：TLT 0.250000、CASH 0.750000
  Trace({.req = "PF-10,RSK-12", .ac = "PF-10.AC1", .type = 'U'});
  const auto t = MakeTarget(40, 30, 30, {W(1, 100)}, {W(2, 100)}, {W(4, 50), WCash(50)});
  const auto et = ComputeEffectiveTarget(t, {Con(2)}, FrozenAllocationMode::RedistributeInClass);
  ASSERT_TRUE(et.ok()) << et.error().message;
  EXPECT_EQ(et.value().classShare[AssetClass::A], RatioRaw(400'000));
  EXPECT_EQ(et.value().classShare[AssetClass::B], RatioRaw(0));
  EXPECT_EQ(et.value().classShare[AssetClass::C], RatioRaw(600'000));
  const auto& c = et.value().memberWeights[AssetClass::C];
  ASSERT_EQ(c.size(), 2u);
  EXPECT_EQ(c[0].weight, RatioRaw(250'000));
  EXPECT_EQ(c[1].weight, RatioRaw(750'000));
}

TEST(Unit_PF_10, T30_EffectiveTargetFrozenNotInAnyClassIsInvalid) {
  Trace({.req = "PF-10,RSK-12", .ac = "PF-10.AC1", .type = 'U'});
  const auto t = MakeTarget(40, 30, 30, {W(1, 100)}, {W(2, 100)}, {WCash(100)});
  const auto et = ComputeEffectiveTarget(t, {Con(77)}, FrozenAllocationMode::CashPlaceholder);
  ASSERT_FALSE(et.ok());
  EXPECT_EQ(et.error().code, ErrorCode::InvalidArgument);
}

// ================================================================ P0 修复轮（07-p0-fix-round-decisions §2.3 / §7，Agent4 A4-01..A4-08）
// 预期值来自 07 §1.4 的算例 A / B 与 TD-PF-17..21（Agent4 手算，计算过程写在各 JSON 的 calculation 中），不取被测代码的输出。
namespace {

const MemberPlanDetail* MemberOf(const RebalancePlan& plan, ClassMember m) {
  for (const auto& d : plan.members) {
    if (d.member == m) return &d;
  }
  return nullptr;
}

bool HasReason(const std::vector<PlanReason>& rs, PlanReason r) { return std::find(rs.begin(), rs.end(), r) != rs.end(); }

/// 直接构造 PlannerInput 的一个持仓（Core / Swing 股数、价格），并登记可下单的当前价。
void AddPosition(PlannerInput& in, std::int64_t con, AssetClass cls, Quantity core, Quantity swing, Price price) {
  InstrumentPosition p;
  p.instrument = Con(con);
  p.assetClass = cls;
  p.core = core;
  p.swing = swing;
  in.snapshot.positions.push_back(p);
  ResolvedPrice rp;
  rp.price = price;
  in.snapshot.prices[p.instrument] = rp;
}

MemberWeight Mw(std::int64_t con, std::int64_t raw) { return MemberWeight{ClassMember::Of(Con(con)), RatioRaw(raw)}; }

}  // namespace

TEST(Unit_PF_10, T32_TdPf17MultiRoundNegativeDeductionRoundsOnce) {
  // A4-01 / 07 §1.4 算例 A：X 先为负；按剩余权重扣减后 Y 也为负 → S = {Z, W}，D = 1,500 → Z、W 各 8,250.0000、各买 100 股。
  // 每轮取整的旧实现得 8,249.9999、买 99 股；Y 不退出承担集合（变异 M:PF10-10）得 8,333.3333、买 101 股。
  Trace({.req = "PF-10", .ac = "PF-10.AC1,PF-10.AC2,PF-10.AC3", .ex = "EX-PF-06", .dataset = "TD-PF-17", .type = 'U'});
  RunTdPf("TD-PF/td-pf-17-multi-round-negative-deduction.json");
  auto s = LoadTdPf("TD-PF/td-pf-17-multi-round-negative-deduction.json");
  ASSERT_TRUE(s.ok()) << s.error().message;
  fakes::FakeFeeEstimator fees;
  RebalancePlanner planner(PlannerConfig{}, fees);
  const auto plan = planner.Compute(s.value().input);
  ASSERT_TRUE(plan.ok()) << plan.error().message;
  const auto* x = MemberOf(plan.value(), ClassMember::Of(Con(900001702)));
  const auto* y = MemberOf(plan.value(), ClassMember::Of(Con(900001703)));
  const auto* z = MemberOf(plan.value(), ClassMember::Of(Con(900001704)));
  const auto* w = MemberOf(plan.value(), ClassMember::Of(Con(900001705)));
  ASSERT_TRUE(x && y && z && w);
  EXPECT_EQ(x->coreTargetFinal, Usd(0));
  EXPECT_EQ(y->coreTargetRaw, Usd(500));
  EXPECT_EQ(y->coreTargetFinal, Usd(0)) << "第 1 轮才取 0 的成员 final = 0";
  EXPECT_FALSE(HasReason(y->reasons, PlanReason::LAYER_OVERWEIGHT)) << "Q-27：LAYER_OVERWEIGHT 只看 core_target_raw < 0";
  EXPECT_EQ(z->coreTargetFinal, Usd(8'250));
  EXPECT_EQ(w->coreTargetFinal, Usd(8'250));
  EXPECT_EQ(z->plannedShares, 100);
  EXPECT_EQ(w->plannedShares, 100);
  EXPECT_FALSE(plan.value().classes[AssetClass::B].unreachable);
  EXPECT_EQ(plan.value().classes[AssetClass::B].projectedValue, Usd(30'000));
}

TEST(Unit_PF_10, T33_TwoNegativesInOneRoundOnlySurvivorAbsorbs) {
  // A4-02 / 07 §1.4 算例 B（验收报告 M:PF10-10 的反例）：B 类目标 30,000，X 20 / Y 40 / Z 40；
  // 非 Core：X 15,000（Swing 150 股 @100）、Y 13,000（Swing 130 股 @100）、Z 0 → raw：X −9,000、Y −1,000、Z 12,000
  // → Z₀ = {X, Y}，A₀ = {Z}，D = 10,000 → Z final = 12,000 − 10,000 = 2,000.0000、X / Y = 0；买 Z 20 股 @100。
  // 若被取 0 的成员仍按权重参与承担：Z 只扣 10,000 × 0.4 = 4,000 → 8,000（错）。
  Trace({.req = "PF-10", .ac = "PF-10.AC2", .ex = "EX-PF-06", .type = 'U'});
  PlannerInput in;
  in.snapshot.asOf = Utc(2026, 3, 9, 15, 0);
  in.now = in.snapshot.asOf;
  AddPosition(in, 900009101, AssetClass::A, Shares(80), Shares(0), Px(500));    // 40,000
  AddPosition(in, 900009102, AssetClass::B, Shares(0), Shares(150), Px(100));   // X：非 Core 15,000
  AddPosition(in, 900009103, AssetClass::B, Shares(0), Shares(130), Px(100));   // Y：非 Core 13,000
  AddPosition(in, 900009104, AssetClass::B, Shares(0), Shares(0), Px(100));     // Z：无持仓
  in.snapshot.accountCash = Usd(32'000);  // NAV = 40,000 + 15,000 + 13,000 + 32,000 = 100,000
  in.snapshot.brokerNetLiquidation = Usd(100'000);
  in.target.targetVersion = 1;
  in.target.classShare[AssetClass::A] = RatioRaw(400'000);
  in.target.classShare[AssetClass::B] = RatioRaw(300'000);
  in.target.classShare[AssetClass::C] = RatioRaw(300'000);
  in.target.memberWeights[AssetClass::A] = {Mw(900009101, 1'000'000)};
  in.target.memberWeights[AssetClass::B] = {Mw(900009102, 200'000), Mw(900009103, 400'000), Mw(900009104, 400'000)};
  in.target.memberWeights[AssetClass::C] = {MemberWeight{ClassMember::Cash(), RatioRaw(1'000'000)}};
  fakes::FakeFeeEstimator fees;
  RebalancePlanner planner(PlannerConfig{}, fees);
  const auto plan = planner.Compute(in);
  ASSERT_TRUE(plan.ok()) << plan.error().message;
  const auto* x = MemberOf(plan.value(), ClassMember::Of(Con(900009102)));
  const auto* y = MemberOf(plan.value(), ClassMember::Of(Con(900009103)));
  const auto* z = MemberOf(plan.value(), ClassMember::Of(Con(900009104)));
  ASSERT_TRUE(x && y && z);
  EXPECT_EQ(x->memberTarget, Usd(6'000));
  EXPECT_EQ(x->coreTargetRaw, Usd(-9'000));
  EXPECT_EQ(y->coreTargetRaw, Usd(-1'000));
  EXPECT_EQ(z->coreTargetRaw, Usd(12'000));
  EXPECT_EQ(x->coreTargetFinal, Usd(0));
  EXPECT_EQ(y->coreTargetFinal, Usd(0));
  EXPECT_EQ(z->coreTargetFinal, Usd(2'000));
  EXPECT_EQ(x->reasons, std::vector<PlanReason>{PlanReason::LAYER_OVERWEIGHT});
  EXPECT_EQ(y->reasons, std::vector<PlanReason>{PlanReason::LAYER_OVERWEIGHT});
  EXPECT_TRUE(z->reasons.empty());
  EXPECT_EQ(z->plannedShares, 20);
  ASSERT_EQ(plan.value().items.size(), 1u);
  EXPECT_EQ(plan.value().items[0].instrument, Con(900009104));
  EXPECT_EQ(plan.value().items[0].side, Side::Buy);
  EXPECT_EQ(plan.value().items[0].shares, 20);
  EXPECT_FALSE(plan.value().classes[AssetClass::B].unreachable);
}

TEST(Unit_PF_10, T34_TdPf18FeeTurnsZeroGapIntoCashInsufficient) {
  // A4-03（M:PF10-09、Q-17、PF-10⑥）：可用 495；买 SPY 1 股 495 + 手续费 1.00 = 496 → 缺口 1 > 0 → CASH_INSUFFICIENT
  Trace({.req = "PF-10,PF-05", .ac = "PF-10.AC1,PF-10.AC3,PF-05.AC3", .dataset = "TD-PF-18", .type = 'U'});
  RunTdPf("TD-PF/td-pf-18-fee-causes-cash-gap.json");
}

TEST(Unit_PF_10, T35_TdPf19CashGapExactlyZeroIsNotInsufficient) {
  // A4-04（M:PF10-07）：同 TD-PF-18 但手续费 0 → 需求 495 = 可用 495 → 缺口 0 → 不标 CASH_INSUFFICIENT；计划后 CASH 500
  Trace({.req = "PF-10,PF-05", .ac = "PF-10.AC1,PF-10.AC3,PF-05.AC3", .dataset = "TD-PF-19", .type = 'U'});
  RunTdPf("TD-PF/td-pf-19-cash-gap-exactly-zero.json");
}

TEST(Unit_PF_10, T36_TdPf20DeviationExactly1ppBorrowsOtherClassReasons) {
  // A4-05（M:PF10-12、Q-27⑥）：A、C 偏离恰好 1.000000pp；C 只有 CASH、成员无原因 → 类别原因 = 其他类成员原因并集 {INTEGER_SHARES}
  Trace({.req = "PF-10", .ac = "PF-10.AC1,PF-10.AC3", .dataset = "TD-PF-20", .type = 'U'});
  RunTdPf("TD-PF/td-pf-20-deviation-exactly-1pp.json");
}

TEST(Unit_PF_10, T37_TdPf21AllClassesDownPlanEmpty) {
  // A4-08（D-11、§6.3"三类同涨同跌"的同跌一半）
  Trace({.req = "PF-10,PF-20", .ac = "PF-10.AC1", .ex = "EX-PF-07", .dataset = "TD-PF-21", .type = 'U'});
  RunTdPf("TD-PF/td-pf-21-all-classes-down.json");
}

TEST(Unit_PF_10, T38_FrozenSymbolWithPositiveWeightIsNeverBought) {
  // A4-06（M:PF10-14、§4.2 第 13 行"冻结标的不出现在任何买入计划中"）：直接构造有效目标，冻结标的 X 仍有权重 0.5 且远低于目标。
  // NAV 100,000；A 40%：X 冻结（Core 10 股 @100 = 1,000，目标 20,000）、Y 未冻结（无持仓 @100，目标 20,000）；B 0%；C 60% 只有 CASH。
  // 预期：X 无订单、plannedShares 0、原因含 FROZEN_SYMBOL；Y 照常买 200 股（20,000 ÷ 100）。
  Trace({.req = "PF-10,RSK-12", .ac = "PF-10.AC3", .rule = "§4.2#13", .type = 'U'});
  PlannerInput in;
  in.snapshot.asOf = Utc(2026, 3, 9, 15, 0);
  in.now = in.snapshot.asOf;
  AddPosition(in, 900009201, AssetClass::A, Shares(10), Shares(0), Px(100));
  AddPosition(in, 900009202, AssetClass::A, Shares(0), Shares(0), Px(100));
  in.snapshot.accountCash = Usd(99'000);
  in.snapshot.brokerNetLiquidation = Usd(100'000);
  in.target.targetVersion = 1;
  in.target.classShare[AssetClass::A] = RatioRaw(400'000);
  in.target.classShare[AssetClass::C] = RatioRaw(600'000);
  in.target.memberWeights[AssetClass::A] = {Mw(900009201, 500'000), Mw(900009202, 500'000)};
  in.target.memberWeights[AssetClass::C] = {MemberWeight{ClassMember::Cash(), RatioRaw(1'000'000)}};
  in.target.frozen = {Con(900009201)};
  fakes::FakeFeeEstimator fees;
  RebalancePlanner planner(PlannerConfig{}, fees);
  const auto plan = planner.Compute(in);
  ASSERT_TRUE(plan.ok()) << plan.error().message;
  for (const auto& item : plan.value().items) {
    EXPECT_FALSE(item.instrument == Con(900009201) && item.side == Side::Buy) << "冻结标的不得出现在买入计划中";
  }
  const auto* x = MemberOf(plan.value(), ClassMember::Of(Con(900009201)));
  const auto* y = MemberOf(plan.value(), ClassMember::Of(Con(900009202)));
  ASSERT_TRUE(x && y);
  EXPECT_EQ(x->coreTargetFinal, Usd(20'000));
  EXPECT_EQ(x->plannedShares, 0);
  EXPECT_TRUE(HasReason(x->reasons, PlanReason::FROZEN_SYMBOL));
  EXPECT_EQ(y->plannedShares, 200);
  ASSERT_EQ(plan.value().items.size(), 1u);
  EXPECT_EQ(plan.value().items[0].instrument, Con(900009202));
}
