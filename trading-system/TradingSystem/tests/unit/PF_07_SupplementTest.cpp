/// @file PF_07_SupplementTest.cpp
/// @brief P0 实现阶段补充（TST-01①）：06 C-06 的三个算例（开盘后启动、无快照时用券商持仓与当日成交反推）、
///        日内卖出进入未结算现金并在收盘结算（06 IR-03）、净值计算缺价格、类别 / 层 / 方向英文名。

#include <gtest/gtest.h>

#include "EnumNames.h"
#include "TestHelpers.h"
#include "Trace.h"
#include "domain/portfolio/IntradayQuota.h"
#include "domain/portfolio/Position.h"
#include "domain/portfolio/Valuation.h"

using namespace ts;
using namespace ts::testing;

namespace {

IntradayQuotaInput Inferred(std::int64_t broker, std::int64_t configured) {
  IntradayQuotaInput in;
  in.instrument = Con(900001301);
  in.intradayLayerLocked = false;
  in.startedAfterOpen = true;
  in.configuredIntradayShares = Shares(configured);
  in.brokerCurrentShares = Shares(broker);
  return in;
}

KnownFillToday Fill(Side side, std::int64_t qty, Layer layer, InstrumentId id = Con(900001301)) {
  return KnownFillToday{id, side, Shares(qty), layer};
}

}  // namespace

TEST(Unit_PF_07, T90_C06InferredQuotaFromBrokerAndAllLayerFills) {
  Trace({.req = "PF-07", .rule = "§4.5 d", .type = 'U'});
  // C-06 算例 1：设定 50；券商 100；当日买 20、卖 50（不同层都算，其他标的不算）→ T₀ = 130 ≥ 50 → 额度 50
  IntradayQuotaInput in = Inferred(100, 50);
  in.todaysFills = {Fill(Side::Buy, 20, Layer::Core), Fill(Side::Sell, 30, Layer::Swing), Fill(Side::Sell, 20, Layer::Intraday),
                    Fill(Side::Buy, 1000, Layer::Core, Con(900009999))};
  const auto d = DetermineIntradayQuota(in);
  ASSERT_TRUE(d.ok());
  EXPECT_EQ(d.value().basis, IntradayQuotaDecision::Basis::InferredFromBrokerAndFills);
  EXPECT_EQ(d.value().quota, Shares(50));
  EXPECT_TRUE(d.value().intradayEnabled);
}

TEST(Unit_PF_07, T91_C06InferredBelowConfiguredDisablesAndNegativeIsError) {
  Trace({.req = "PF-07", .ac = "PF-07.AC2", .rule = "§4.5 d", .type = 'U'});
  // C-06 算例 2：券商 30、无成交、设定 50 → T₀ = 30 < 50 → 禁用
  auto d = DetermineIntradayQuota(Inferred(30, 50));
  ASSERT_TRUE(d.ok());
  EXPECT_EQ(d.value().basis, IntradayQuotaDecision::Basis::Unavailable);
  EXPECT_FALSE(d.value().intradayEnabled);
  EXPECT_EQ(d.value().quota, Shares(0));
  // C-06 算例 3：券商 10、当日买 20 → T₀ = −10 → InvalidArgument
  IntradayQuotaInput neg = Inferred(10, 50);
  neg.todaysFills = {Fill(Side::Buy, 20, Layer::Core)};
  d = DetermineIntradayQuota(neg);
  ASSERT_FALSE(d.ok());
  EXPECT_EQ(d.error().code, ErrorCode::InvalidArgument);
  // C-06 第 3 条：开盘前启动 → 当日成交视为空（即使传入也不参与）：T₀ = 10 < 50 → 禁用，不报错
  neg.startedAfterOpen = false;
  d = DetermineIntradayQuota(neg);
  ASSERT_TRUE(d.ok());
  EXPECT_EQ(d.value().basis, IntradayQuotaDecision::Basis::Unavailable);
  // C-06 第 5 条：缺券商持仓 → Unavailable
  IntradayQuotaInput missing = Inferred(100, 50);
  missing.brokerCurrentShares.reset();
  d = DetermineIntradayQuota(missing);
  ASSERT_TRUE(d.ok());
  EXPECT_EQ(d.value().basis, IntradayQuotaDecision::Basis::Unavailable);
}

TEST(Unit_PF_07, T92_IntradaySellGoesToUnsettledCashThenSettles) {
  Trace({.req = "PF-07", .ac = "PF-07.AC1", .ex = "EX-PF-02", .rule = "§4.1", .type = 'U'});
  InstrumentPosition p;
  p.instrument = Con(900001301);
  p.core = Shares(100);
  p.intraday = Shares(50);
  p.intradayCash = Usd(200);
  p.stopAnchor = Px(90);
  ASSERT_TRUE(ApplySellFill(p, Layer::Intraday, Shares(10), Px(100)).ok());
  EXPECT_EQ(p.intraday, Shares(40));
  EXPECT_EQ(p.intradayCash, Usd(200));            // 06 IR-03：结算前不计入
  EXPECT_EQ(p.intradayUnsettledCash, Usd(1000));
  EXPECT_EQ(WholeSharesInLayer(p, Layer::Intraday), 40);
  EXPECT_EQ(p.stopAnchor, Px(90));                // 日内卖出不影响锚点
  SettleIntradayCash(p);
  EXPECT_EQ(p.intradayCash, Usd(1200));
  EXPECT_EQ(p.intradayUnsettledCash, Usd(0));
}

TEST(Unit_PF_07, T93_NetLiquidationRequiresPriceForEveryPosition) {
  Trace({.req = "PF-07,PF-08", .type = 'U'});
  PortfolioSnapshot s;
  InstrumentPosition p;
  p.instrument = Con(900001301);
  p.core = Shares(10);
  s.positions = {p};
  s.accountCash = Usd(100);
  const auto r = ComputeNetLiquidation(s);
  ASSERT_FALSE(r.ok());
  EXPECT_EQ(r.error().code, ErrorCode::InvalidArgument);
}

TEST(Unit_PF_07, T94_AssetClassLayerAndSideNames) {
  Trace({.req = "PF-07", .type = 'U'});
  const auto classes = AllEnumNames<AssetClass>([](AssetClass c) { return ToString(c); });
  EXPECT_EQ(classes, (std::map<long long, std::string>{{0, "A"}, {1, "B"}, {2, "C"}}));
  const auto layers = AllEnumNames<Layer>([](Layer l) { return ToString(l); });
  EXPECT_EQ(layers, (std::map<long long, std::string>{{0, "Core"}, {1, "Swing"}, {2, "Intraday"}}));
  EXPECT_EQ(ToString(Side::Buy), "BUY");
  EXPECT_EQ(ToString(Side::Sell), "SELL");
}
