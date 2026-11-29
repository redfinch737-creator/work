/// @file PF_08_PositionAndPriceTest.cpp
/// @brief PF-08 价格与净值口径：AC1 EX-PF-08（锚点 233.33、止损价 221.67、卖出后锚点不变；需复核：Q-08 需求变更）；
///        AC2 再平衡完成后基准更新、成本价按券商口径；AC3 休市与过期时的显示与触发行为（EX-MD-04）；AC4 净值偏差 0.6% 不生成计划（Q-10）；
///        PF-08③ Swing 入场价（Q-09）；§4.1 小数股与可卖股数（EX-PF-15）。

#include <gtest/gtest.h>

#include "TestHelpers.h"
#include "Trace.h"
#include "domain/portfolio/Position.h"
#include "domain/portfolio/Valuation.h"
#include "domain/pricing/PriceResolver.h"
#include "domain/rebalance/Baseline.h"

using namespace ts;
using namespace ts::testing;

namespace {

InstrumentPosition Pos(std::int64_t coreShares, std::optional<std::int64_t> anchorRaw) {
  InstrumentPosition p;
  p.instrument = Con(900000102);
  p.assetClass = AssetClass::B;
  p.core = Shares(coreShares);
  if (anchorRaw) p.stopAnchor = PxRaw(*anchorRaw);
  return p;
}

Price Stop(const InstrumentPosition& p) {
  const auto r = StopPriceFromAnchor(p, Pp(5));
  EXPECT_TRUE(r.ok()) << (r.ok() ? "" : r.error().message);
  return r.ok() ? r.value() : PxRaw(-1);
}

}  // namespace

// ---------------------------------------------------------------- AC1 / Q-08
TEST(Unit_PF_08, T01_ExPf08AnchorStopAndSellKeepsAnchor) {
  Trace({.req = "PF-08", .ac = "PF-08.AC1", .ex = "EX-PF-08", .rule = "§4.2#2,§4.2#4", .type = 'U'});
  auto p = Pos(100, 2'000'000);
  ASSERT_TRUE(ApplyBuyFill(p, Layer::Core, Shares(50), Px(300), BuySource::Rebalance).ok());
  EXPECT_EQ(p.core, Shares(150));
  ASSERT_TRUE(p.stopAnchor.has_value());
  EXPECT_EQ(*p.stopAnchor, PxRaw(2'333'333));  // (200×100 + 300×50) ÷ 150 = 233.3333…
  EXPECT_EQ(Stop(p), PxRaw(2'216'700));        // 221.666635 → 向上取到 0.01 → 221.67
  ASSERT_TRUE(ApplySellFill(p, Layer::Core, Shares(30), Px(320)).ok());
  EXPECT_EQ(p.core, Shares(120));
  EXPECT_EQ(*p.stopAnchor, PxRaw(2'333'333)) << "卖出不改变锚点";
  EXPECT_EQ(Stop(p), PxRaw(2'216'700));
}

TEST(Unit_PF_08, T02_ManualBuyToCoreUpdatesAnchor) {
  // Q-08 算例：Core + Swing 共 150 股、锚点 233.3333，手动买 10 股 @250 → 234.37496875 → 234.3750
  Trace({.req = "PF-08", .ac = "PF-08.AC1", .ex = "EX-PF-08", .type = 'U'});
  auto p = Pos(150, 2'333'333);
  ASSERT_TRUE(ApplyBuyFill(p, Layer::Core, Shares(10), Px(250), BuySource::ManualToCore).ok());
  EXPECT_EQ(*p.stopAnchor, PxRaw(2'343'750));
}

TEST(Unit_PF_08, T03_IntradayRebuyDoesNotChangeAnchor) {
  Trace({.req = "PF-08", .ac = "PF-08.AC1", .type = 'U'});
  auto p = Pos(160, 2'343'750);
  p.intradayEnabledToday = true;
  p.intradayQuota = Shares(20);
  p.intradayCash = Usd(5'200);
  ASSERT_TRUE(ApplyBuyFill(p, Layer::Intraday, Shares(20), Px(260), BuySource::IntradayRebuy).ok());
  EXPECT_EQ(*p.stopAnchor, PxRaw(2'343'750));
  EXPECT_EQ(p.intraday, Shares(20));
  // 06 IR-03：Intraday 买入从 intradayUnsettledCash 扣（可为负），收盘结算前 intradayCash 不变
  EXPECT_EQ(p.intradayCash, Usd(5'200));
  EXPECT_EQ(p.intradayUnsettledCash, Usd(-5'200));
}

TEST(Unit_PF_08, T04_SwingStrategyBuyUpdatesAnchorEntryAndUsesLayerCash) {
  Trace({.req = "PF-08", .ac = "PF-08.AC1", .rule = "§4.1", .type = 'U'});
  auto p = Pos(100, 2'000'000);
  p.swingCash = Usd(3'000);
  ASSERT_TRUE(ApplyBuyFill(p, Layer::Swing, Shares(10), Px(300), BuySource::SwingStrategy).ok());
  EXPECT_EQ(p.swing, Shares(10));
  EXPECT_EQ(p.swingCash, Usd(0));
  EXPECT_EQ(*p.stopAnchor, PxRaw(2'090'909));  // (200×100 + 300×10) ÷ 110 = 209.090909…
  ASSERT_TRUE(p.swingEntry.has_value());
  EXPECT_EQ(*p.swingEntry, Px(300));
  const auto before = p;
  const Status s = ApplyBuyFill(p, Layer::Swing, Shares(1), Px(300), BuySource::SwingStrategy);  // 层现金 0：不足
  ASSERT_FALSE(s.ok());
  EXPECT_TRUE(s.error().code == ErrorCode::InsufficientShares || s.error().code == ErrorCode::InvalidArgument);
  EXPECT_EQ(p.swing, before.swing);
  EXPECT_EQ(p.stopAnchor, before.stopAnchor);
}

TEST(Unit_PF_08, T05_AnchorLifecycleFirstBuyClearAtZeroKeepWithFraction) {
  Trace({.req = "PF-08", .ac = "PF-08.AC1", .type = 'U'});
  auto p = Pos(0, std::nullopt);
  EXPECT_EQ(StopPriceFromAnchor(p, Pp(5)).code(), ErrorCode::NotFound);
  ASSERT_TRUE(ApplyBuyFill(p, Layer::Core, Shares(10), PxRaw(1'234'567), BuySource::InitialBuild).ok());
  EXPECT_EQ(p.stopAnchor, std::optional<Price>(PxRaw(1'234'567)));
  ASSERT_TRUE(ApplySellFill(p, Layer::Core, Shares(10), Px(130)).ok());
  EXPECT_FALSE(p.stopAnchor.has_value()) << "Core + Swing 卖到 0 → 锚点清空";
  auto q = Pos(0, 1'000'000);
  q.core = SharesRaw(105'432);
  ASSERT_TRUE(ApplySellFill(q, Layer::Core, Shares(10), Px(100)).ok());
  EXPECT_EQ(q.core, SharesRaw(5'432));
  EXPECT_EQ(q.stopAnchor, std::optional<Price>(Px(100))) << "只剩小数股时锚点保留";
}

TEST(Unit_PF_08, T06_StopPriceRoundsUpToTickOnceFromExactValue) {
  Trace({.req = "PF-08,RSK-01", .ac = "PF-08.AC1", .ex = "EX-PF-08", .rule = "§4.2#2", .type = 'U'});
  EXPECT_EQ(Stop(Pos(1, 1'000'000)), PxRaw(950'000));    // 100.0000 → 95.00（已在价位上）
  EXPECT_EQ(Stop(Pos(1, 8'123)), PxRaw(7'717));          // 0.8123 → 0.771685 → < 1 美元，向上取到 0.0001
  EXPECT_EQ(Stop(Pos(1, 2'332'632)), PxRaw(2'216'100));  // 233.2632 → 221.600040 → 221.61（先舍入到 10⁻⁴ 会错成 221.60）
  EXPECT_EQ(Stop(Pos(1, 10'526)), PxRaw(10'000));        // 1.0526 → 0.99997 → < 1 美元 → 1.0000
}

// ---------------------------------------------------------------- PF-08③ / Q-09
TEST(Unit_PF_08, T07_CoreToSwingTransferWeightsSwingEntry) {
  Trace({.req = "PF-08", .ac = "PF-08.AC1", .type = 'U'});
  auto p = Pos(50, 1'200'000);
  p.swing = Shares(20);
  p.swingEntry = Px(100);
  ASSERT_TRUE(TransferCoreToSwing(p, 10, Px(130)).ok());
  EXPECT_EQ(p.core, Shares(40));
  EXPECT_EQ(p.swing, Shares(30));
  EXPECT_EQ(p.swingEntry, std::optional<Price>(Px(110)));  // (100×20 + 130×10) ÷ 30
  EXPECT_EQ(p.stopAnchor, std::optional<Price>(Px(120))) << "划拨不改变锚点";
  auto q = Pos(50, 1'200'000);
  ASSERT_TRUE(TransferCoreToSwing(q, 5, PxRaw(1'234'500)).ok());
  EXPECT_EQ(q.swingEntry, std::optional<Price>(PxRaw(1'234'500)));
  ASSERT_TRUE(ApplySellFill(q, Layer::Swing, Shares(5), Px(125)).ok());
  EXPECT_FALSE(q.swingEntry.has_value()) << "Swing 卖到 0 → 入场价清空";
  EXPECT_EQ(q.swingCash, Usd(625)) << "层内卖出所得进入 Swing 层现金";
  auto r = Pos(0, 1'000'000);
  r.core = SharesRaw(105'000);  // 10.5 股
  EXPECT_EQ(TransferCoreToSwing(r, 11, Px(100)).code(), ErrorCode::InsufficientShares);
  EXPECT_EQ(TransferCoreToSwing(r, 0, Px(100)).code(), ErrorCode::InvalidArgument);
}

// ---------------------------------------------------------------- §4.1 小数股 / 可卖股数（EX-PF-15）
TEST(Unit_PF_08, T08_FractionalSharesStayInCoreAndAreNotSellable) {
  Trace({.req = "PF-08,PF-10", .ac = "PF-08.AC1", .ex = "EX-PF-15", .rule = "§4.1 小数股", .type = 'U'});
  auto p = Pos(0, 1'000'000);
  p.core = SharesRaw(105'432);
  EXPECT_EQ(WholeSharesInLayer(p, Layer::Core), 10);
  EXPECT_EQ(SellableShares(p, Layer::Core, 0), 10) << "保护单 / 可卖取 10 股";
  EXPECT_EQ(SellableShares(p, Layer::Core, 3), 7);
  EXPECT_EQ(SellableShares(p, Layer::Core, 20), 0);
  EXPECT_EQ(ApplySellFill(p, Layer::Core, Shares(11), Px(100)).code(), ErrorCode::InsufficientShares);
  EXPECT_EQ(ApplySellFill(p, Layer::Core, SharesRaw(105'432), Px(100)).code(), ErrorCode::InsufficientShares) << "小数部分不可卖";
  EXPECT_EQ(p.core, SharesRaw(105'432));
  p.swing = Shares(5);
  p.intraday = Shares(2);
  EXPECT_EQ(TotalShares(p), SharesRaw(175'432));
  EXPECT_EQ(WholeSharesInLayer(p, Layer::Swing), 5);
  EXPECT_EQ(ApplySellFill(p, Layer::Core, Shares(0), Px(100)).code(), ErrorCode::InvalidArgument);
  EXPECT_EQ(ApplyBuyFill(p, Layer::Core, Shares(1), Px(0), BuySource::Rebalance).code(), ErrorCode::InvalidArgument);
}

// ---------------------------------------------------------------- AC2
TEST(Unit_PF_08, T09_BaselineResetOnCompletionAndBrokerCostStored) {
  Trace({.req = "PF-08,PF-06", .ac = "PF-08.AC2", .type = 'U'});
  auto p = Pos(100, 2'000'000);
  SetBrokerAverageCost(p, PxRaw(1'987'654));
  EXPECT_EQ(p.brokerAvgCost, std::optional<Price>(PxRaw(1'987'654)));
  EXPECT_EQ(p.stopAnchor, std::optional<Price>(Px(200))) << "成本价与锚点互不影响";
  SetBrokerAverageCost(p, std::nullopt);
  EXPECT_FALSE(p.brokerAvgCost.has_value());
  PerClass<Money> v;
  v[AssetClass::A] = Usd(40'000);
  v[AssetClass::B] = Usd(30'000);
  v[AssetClass::C] = Usd(30'000);
  const auto b = MakeBaselineAtCompletion(Utc(2026, 3, 9, 19, 0), v);
  EXPECT_EQ(b.at, Utc(2026, 3, 9, 19, 0));
  EXPECT_EQ(b.classValue, v);
  const auto pnl = ComputeClassPnL(v, b, ClassFlowAccumulator{});
  for (const auto cls : kAllClasses) EXPECT_EQ(pnl[cls], Usd(0));
}

// ---------------------------------------------------------------- AC3（EX-MD-04）
TEST(Unit_PF_08, T10_PriceDuringRthLastTradeOrMidQuote) {
  Trace({.req = "PF-08", .ac = "PF-08.AC3", .type = 'U'});
  QuoteState q;
  q.lastTrade = Px(300);
  q.bid = PxRaw(2'999'900);
  q.ask = PxRaw(3'000'200);
  auto r = ResolveCurrentPrice(q, true);
  ASSERT_TRUE(r.ok()) << r.error().message;
  EXPECT_EQ(r.value().price, Px(300));
  EXPECT_EQ(r.value().basis, PriceBasis::LastTrade);
  EXPECT_TRUE(r.value().usableForTriggers);
  EXPECT_TRUE(r.value().usableForOrders);
  EXPECT_TRUE(r.value().marketOpen);
  q.lastTrade.reset();  // EX-MD-04：零成交用中间价
  q.bid = PxRaw(1'000'001);
  q.ask = PxRaw(1'000'002);
  r = ResolveCurrentPrice(q, true);
  ASSERT_TRUE(r.ok()) << r.error().message;
  EXPECT_EQ(r.value().basis, PriceBasis::MidQuote);
  EXPECT_EQ(r.value().price, PxRaw(1'000'002));  // 100.00015 → 四舍五入远离零 → 100.0002
  EXPECT_TRUE(r.value().usableForTriggers);
}

TEST(Unit_PF_08, T11_ClosedMarketUsesLastCloseAndDisablesTriggers) {
  Trace({.req = "PF-08", .ac = "PF-08.AC3", .type = 'U'});
  QuoteState q;
  q.lastTrade = Px(301);
  q.lastClose = Px(298);
  const auto r = ResolveCurrentPrice(q, false);
  ASSERT_TRUE(r.ok()) << r.error().message;
  EXPECT_EQ(r.value().price, Px(298));
  EXPECT_EQ(r.value().basis, PriceBasis::LastClose);
  EXPECT_FALSE(r.value().marketOpen);
  EXPECT_FALSE(r.value().usableForTriggers);
  EXPECT_FALSE(r.value().usableForOrders);
  EXPECT_FALSE(r.value().displayNote.empty()) << "界面注明'休市，按收盘价'";
}

TEST(Unit_PF_08, T12_StaleQuoteUsesLastValidAndBlocksTriggersAndOrders) {
  Trace({.req = "PF-08", .ac = "PF-08.AC3", .type = 'U'});
  QuoteState q;
  q.lastTrade = Px(305);
  q.lastValid = Px(301);
  q.stale = true;
  const auto r = ResolveCurrentPrice(q, true);
  ASSERT_TRUE(r.ok()) << r.error().message;
  EXPECT_EQ(r.value().price, Px(301));
  EXPECT_EQ(r.value().basis, PriceBasis::LastValidStale);
  EXPECT_TRUE(r.value().stale);
  EXPECT_FALSE(r.value().usableForTriggers);
  EXPECT_FALSE(r.value().usableForOrders);
  EXPECT_FALSE(r.value().displayNote.empty());
}

TEST(Unit_PF_08, T13_MissingPriceFieldsReturnStalePrice) {
  Trace({.req = "PF-08", .ac = "PF-08.AC3", .type = 'U'});
  QuoteState closedNoClose;
  EXPECT_EQ(ResolveCurrentPrice(closedNoClose, false).code(), ErrorCode::StalePrice);
  QuoteState staleNoValid;
  staleNoValid.stale = true;
  staleNoValid.lastTrade = Px(1);
  EXPECT_EQ(ResolveCurrentPrice(staleNoValid, true).code(), ErrorCode::StalePrice);
  QuoteState onlyBid;
  onlyBid.bid = Px(10);
  EXPECT_EQ(ResolveCurrentPrice(onlyBid, true).code(), ErrorCode::StalePrice);
}

// ---------------------------------------------------------------- AC4（Q-10）
TEST(Unit_PF_08, T14_NetLiqDeviationStrictlyGreaterThanHalfPercentFails) {
  Trace({.req = "PF-08", .ac = "PF-08.AC4", .type = 'U'});
  const Ratio tol = RatioRaw(5'000);
  const Money broker = Usd(100'000);
  EXPECT_EQ(CheckNetLiquidationDeviation(Usd(100'600), broker, tol).code(), ErrorCode::NetLiqDeviation);  // 0.6%
  EXPECT_TRUE(CheckNetLiquidationDeviation(Usd(100'500), broker, tol).ok());                               // 正好 0.5%
  EXPECT_EQ(CheckNetLiquidationDeviation(UsdRaw(1'005'000'001), broker, tol).code(), ErrorCode::NetLiqDeviation);
  EXPECT_TRUE(CheckNetLiquidationDeviation(Usd(99'500), broker, tol).ok());
  EXPECT_EQ(CheckNetLiquidationDeviation(UsdRaw(994'999'999), broker, tol).code(), ErrorCode::NetLiqDeviation);
  EXPECT_EQ(CheckNetLiquidationDeviation(Usd(100), Usd(0), tol).code(), ErrorCode::InvalidArgument);
  EXPECT_EQ(CheckNetLiquidationDeviation(Usd(100), Usd(-1), tol).code(), ErrorCode::InvalidArgument);
}

// ================================================================ P0 修复轮（07 §2.4 Agent2 算例，A4-13 / D-04 / M:PF08-01）
TEST(Unit_PF_08, T15_AnchorWeightsCorePlusSwingShares) {
  // 06 Q-08：新锚点 = (旧锚点 × 旧 (Core + Swing) 股数 + 成交价 × 成交股数) ÷ 新 (Core + Swing) 股数，一次计算、四舍五入到 10⁻⁴。
  // 只用 Core 股数加权（变异 M:PF08-01）的结果写在每个情形的注释中，与预期不同。
  Trace({.req = "PF-08", .ac = "PF-08.AC1", .ex = "EX-PF-08", .rule = "§4.2#2", .type = 'U'});
  {  // ① Core 60 + Swing 40、锚点 200.0000；再平衡买入 50 股 @300 → (200×100 + 300×50) ÷ 150 = 233.3333（变异：245.4545）
    auto p = Pos(60, 2'000'000);
    p.swing = Shares(40);
    p.swingEntry = Px(200);
    ASSERT_TRUE(ApplyBuyFill(p, Layer::Core, Shares(50), Px(300), BuySource::Rebalance).ok());
    EXPECT_EQ(p.core, Shares(110));
    EXPECT_EQ(p.swing, Shares(40));
    ASSERT_TRUE(p.stopAnchor.has_value());
    EXPECT_EQ(*p.stopAnchor, PxRaw(2'333'333));
    EXPECT_EQ(Stop(p), PxRaw(2'216'700));  // 233.3333 × 0.95 = 221.666635 → 向上取到 0.01 → 221.67
  }
  {  // ② Core 60 + Swing 40、锚点 200.0000；波段（SwingStrategy）买入 20 股 @250 → (200×100 + 250×20) ÷ 120 = 208.3333（变异：212.5000）
    auto p = Pos(60, 2'000'000);
    p.swing = Shares(40);
    p.swingEntry = Px(200);
    p.swingCash = Usd(5'000);  // 层内买入只能用层现金：20 × 250 = 5,000
    ASSERT_TRUE(ApplyBuyFill(p, Layer::Swing, Shares(20), Px(250), BuySource::SwingStrategy).ok());
    EXPECT_EQ(p.swing, Shares(60));
    ASSERT_TRUE(p.stopAnchor.has_value());
    EXPECT_EQ(*p.stopAnchor, PxRaw(2'083'333));
  }
  {  // ③ Core 60.5（含小数股）+ Swing 40、锚点 200.0000；再平衡买入 50 股 @300
     //   → (200×100.5 + 300×50) ÷ 150.5 = 233.22259… → 233.2226（变异：245.2489）；止损 233.2226 × 0.95 = 221.56147 → 221.57
    auto p = Pos(0, 2'000'000);
    p.core = SharesRaw(605'000);
    p.swing = Shares(40);
    p.swingEntry = Px(200);
    ASSERT_TRUE(ApplyBuyFill(p, Layer::Core, Shares(50), Px(300), BuySource::Rebalance).ok());
    EXPECT_EQ(p.core, SharesRaw(1'105'000));
    ASSERT_TRUE(p.stopAnchor.has_value());
    EXPECT_EQ(*p.stopAnchor, PxRaw(2'332'226));
    EXPECT_EQ(Stop(p), PxRaw(2'215'700));
  }
}
