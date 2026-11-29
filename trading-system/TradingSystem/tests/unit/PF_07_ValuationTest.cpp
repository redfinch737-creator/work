/// @file PF_07_ValuationTest.cpp
/// @brief PF-07 市值口径（§4.1）：AC1 EX-PF-01（波段卖出）与 EX-PF-02（日内卖出）都不改变类别比例、不触发再平衡；
///        AC2 开盘后启动且无前一日持仓时日内层被禁用（§4.5 d、AS-01 锁定）；自由现金与净值口径（PF-08⑤）。

#include <gtest/gtest.h>

#include "TdPf.h"
#include "TestHelpers.h"
#include "Trace.h"
#include "domain/portfolio/IntradayQuota.h"
#include "domain/portfolio/Position.h"
#include "domain/portfolio/Valuation.h"
#include "domain/rebalance/Triggers.h"

using namespace ts;
using namespace ts::testing;

namespace {

std::string Join(const std::vector<std::string>& v) {
  std::string s;
  for (const auto& x : v) s += "\n  " + x;
  return s;
}

PortfolioSnapshot TslaSnapshot(const InstrumentPosition& tsla, Money accountCash) {
  PortfolioSnapshot s;
  InstrumentPosition spy;
  spy.instrument = Con(900001201);
  spy.assetClass = AssetClass::A;
  spy.core = Shares(100);
  s.positions = {spy, tsla};
  ResolvedPrice p400, p300;
  p400.price = Px(400);
  p300.price = Px(300);
  s.prices[spy.instrument] = p400;
  s.prices[tsla.instrument] = p300;
  s.accountCash = accountCash;
  s.brokerNetLiquidation = Usd(100'000);
  return s;
}

bool Triggers5pp(const PortfolioValuation& v) {
  WeightDeviationTrigger t("wd", Pp(5));
  TriggerContext c;
  c.actual = v.actual;
  c.effectiveTarget[AssetClass::A] = RatioRaw(400'000);
  c.effectiveTarget[AssetClass::B] = RatioRaw(300'000);
  c.effectiveTarget[AssetClass::C] = RatioRaw(300'000);
  c.classValue = v.classValue;
  c.classEvaluable[AssetClass::A] = c.classEvaluable[AssetClass::B] = c.classEvaluable[AssetClass::C] = true;
  const auto r = t.Evaluate(c);
  EXPECT_TRUE(r.ok());
  return r.ok() && !r.value().empty();
}

}  // namespace

TEST(Unit_PF_07, T01_SwingSaleKeepsClassValue_ExPf01Sample) {
  Trace({.req = "PF-07", .ac = "PF-07.AC1", .ex = "EX-PF-01", .dataset = "TD-PF-12", .rule = "§4.1", .type = 'U'});
  auto s = LoadTdPf("TD-PF/td-pf-12-swing-sold-layer-cash.json");
  ASSERT_TRUE(s.ok()) << s.error().message;
  const auto v = ValuePortfolio(s.value().input.snapshot);
  ASSERT_TRUE(v.ok()) << v.error().message;
  const auto diffs = CompareValuation(s.value().json.at("expected").at("valuation"), v.value());
  EXPECT_TRUE(diffs.empty()) << Join(diffs);
  EXPECT_FALSE(Triggers5pp(v.value()));
}

TEST(Unit_PF_07, T02_SwingSaleThroughLedgerDoesNotChangeClassValue) {
  // EX-PF-01：TSLA 100 股 @300（Core 40、Swing 60），波段卖出 Swing 60 股 = 18,000 → B = Core 12,000 + Swing 层现金 18,000 = 30,000
  Trace({.req = "PF-07", .ac = "PF-07.AC1", .ex = "EX-PF-01", .rule = "§4.1", .type = 'U'});
  InstrumentPosition tsla;
  tsla.instrument = Con(900001202);
  tsla.assetClass = AssetClass::B;
  tsla.core = Shares(40);
  tsla.swing = Shares(60);
  const auto before = ValuePortfolio(TslaSnapshot(tsla, Usd(30'000)));
  ASSERT_TRUE(before.ok()) << before.error().message;
  ASSERT_TRUE(ApplySellFill(tsla, Layer::Swing, Shares(60), Px(300)).ok());
  EXPECT_EQ(tsla.swing, Shares(0));
  EXPECT_EQ(tsla.swingCash, Usd(18'000));
  const auto after = ValuePortfolio(TslaSnapshot(tsla, Usd(48'000)));  // 账户现金 +18,000（全部在 Swing 层现金）
  ASSERT_TRUE(after.ok()) << after.error().message;
  for (const auto cls : kAllClasses) {
    EXPECT_EQ(after.value().classValue[cls], before.value().classValue[cls]) << ToString(cls);
    EXPECT_EQ(after.value().actual[cls], before.value().actual[cls]) << ToString(cls);
  }
  EXPECT_EQ(after.value().classValue[AssetClass::B], Usd(30'000));
  EXPECT_EQ(after.value().freeCash, Usd(30'000));
  EXPECT_FALSE(Triggers5pp(after.value()));
}

TEST(Unit_PF_07, T03_IntradaySoldStillCountsQuotaTimesPrice) {
  // EX-PF-02（不依赖 IR-03 的部分）：日内额度 50 @300，实际 0 → 日内部分仍按 50 × 300 = 15,000 计入 B 类
  Trace({.req = "PF-07", .ac = "PF-07.AC1", .ex = "EX-PF-02", .rule = "§4.1", .type = 'U'});
  InstrumentPosition tsla;
  tsla.instrument = Con(900001302);
  tsla.assetClass = AssetClass::B;
  tsla.core = Shares(50);
  tsla.intraday = Shares(0);
  tsla.intradayQuota = Shares(50);
  tsla.intradayEnabledToday = true;
  const auto v = ValuePortfolio(TslaSnapshot(tsla, Usd(30'000)));
  ASSERT_TRUE(v.ok()) << v.error().message;
  EXPECT_EQ(v.value().classValue[AssetClass::B], Usd(30'000));
  ASSERT_EQ(v.value().items.size(), 2u);
  EXPECT_EQ(v.value().items[1].intradayQuotaValue, Usd(15'000));
  EXPECT_EQ(v.value().items[1].nonCoreValue, Usd(15'000));
  EXPECT_EQ(v.value().actual[AssetClass::B], RatioRaw(300'000));
  EXPECT_FALSE(Triggers5pp(v.value()));
}

TEST(Unit_PF_07, T04_IntradayUnsettledCashExcludedFromAllClasses) {
  Trace({.req = "PF-07", .ac = "PF-07.AC1", .ex = "EX-PF-02", .dataset = "TD-PF-13", .rule = "§4.1", .type = 'U'});
  // 06 IR-03：TD-PF-13 positions[].intraday_unsettled_cash → InstrumentPosition::intradayUnsettledCash
  auto s = LoadTdPf("TD-PF/td-pf-13-intraday-quota-sold.json");
  ASSERT_TRUE(s.ok()) << s.error().message;
  const auto v = ValuePortfolio(s.value().input.snapshot);
  ASSERT_TRUE(v.ok()) << v.error().message;
  const auto diffs = CompareValuation(s.value().json.at("expected").at("valuation"), v.value());
  EXPECT_TRUE(diffs.empty()) << Join(diffs);
  EXPECT_FALSE(Triggers5pp(v.value()));
}

TEST(Unit_PF_07, T05_IntradayLayerDisabledWhenStartedAfterOpenWithoutSnapshot) {
  Trace({.req = "PF-07", .ac = "PF-07.AC2", .rule = "§4.5 d", .type = 'U'});
  IntradayQuotaInput in;
  in.instrument = Con(900001302);
  in.intradayLayerLocked = false;
  in.startedAfterOpen = true;
  const auto d = DetermineIntradayQuota(in);
  ASSERT_TRUE(d.ok()) << d.error().message;
  EXPECT_FALSE(d.value().intradayEnabled);
  EXPECT_EQ(d.value().quota, Shares(0));
  EXPECT_EQ(d.value().basis, IntradayQuotaDecision::Basis::Unavailable);
}

TEST(Unit_PF_07, T06_IntradayLockedOrSnapshotBasedQuota) {
  Trace({.req = "PF-07", .ac = "PF-07.AC2", .rule = "§4.5 d", .type = 'U'});
  IntradayQuotaInput locked;
  locked.instrument = Con(1);
  locked.intradayLayerLocked = true;  // AS-01：确认账户类型前锁定
  locked.prevCloseIntradayShares = Shares(50);
  auto d = DetermineIntradayQuota(locked);
  ASSERT_TRUE(d.ok());
  EXPECT_FALSE(d.value().intradayEnabled);
  EXPECT_EQ(d.value().quota, Shares(0));
  EXPECT_EQ(d.value().basis, IntradayQuotaDecision::Basis::Locked);

  IntradayQuotaInput beforeOpen;
  beforeOpen.instrument = Con(1);
  beforeOpen.intradayLayerLocked = false;
  beforeOpen.startedAfterOpen = false;
  beforeOpen.prevCloseIntradayShares = Shares(50);
  d = DetermineIntradayQuota(beforeOpen);
  ASSERT_TRUE(d.ok());
  EXPECT_TRUE(d.value().intradayEnabled);
  EXPECT_EQ(d.value().quota, Shares(50));
  EXPECT_EQ(d.value().basis, IntradayQuotaDecision::Basis::PrevCloseSnapshot);

  IntradayQuotaInput afterOpenWithSnapshot = beforeOpen;
  afterOpenWithSnapshot.startedAfterOpen = true;
  d = DetermineIntradayQuota(afterOpenWithSnapshot);
  ASSERT_TRUE(d.ok());
  EXPECT_TRUE(d.value().intradayEnabled);
  EXPECT_EQ(d.value().quota, Shares(50));
  EXPECT_EQ(d.value().basis, IntradayQuotaDecision::Basis::PrevCloseSnapshot);
}

TEST(Unit_PF_07, T07_FreeCashExcludesLayerCashAndPendingBuys) {
  Trace({.req = "PF-07", .ac = "PF-07.AC1", .rule = "§4.1", .type = 'U'});
  InstrumentPosition tsla;
  tsla.instrument = Con(900001202);
  tsla.assetClass = AssetClass::B;
  tsla.core = Shares(10);
  tsla.swingCash = Usd(2'000);
  tsla.intradayCash = Usd(500);
  auto snap = TslaSnapshot(tsla, Usd(1'000));
  snap.pendingBuyReservation = Usd(300);
  const auto v = ValuePortfolio(snap);
  ASSERT_TRUE(v.ok()) << v.error().message;
  EXPECT_EQ(v.value().freeCash, Usd(1'000 - 2'000 - 500 - 300));
  EXPECT_TRUE(v.value().freeCashNegative);
  EXPECT_EQ(v.value().classValue[AssetClass::B], Usd(3'000 + 2'000 + 500));  // 层现金计入所属类别
  EXPECT_EQ(v.value().classValue[AssetClass::C], Usd(-1'800));
}

TEST(Unit_PF_07, T08_ClassEvaluableFollowsPriceUsability) {
  Trace({.req = "PF-07,PF-06,PF-08", .ac = "PF-07.AC1,PF-08.AC3", .dataset = "TD-PF-01", .type = 'U'});
  auto s = LoadTdPf("TD-PF/td-pf-01-regular.json");
  ASSERT_TRUE(s.ok()) << s.error().message;
  auto snap = s.value().input.snapshot;
  snap.prices[Con(900000105)].usableForTriggers = false;  // C 类 TLT 过期
  snap.prices[Con(900000105)].stale = true;
  auto v = ValuePortfolio(snap);
  ASSERT_TRUE(v.ok()) << v.error().message;
  EXPECT_TRUE(v.value().classEvaluable[AssetClass::A]);
  EXPECT_TRUE(v.value().classEvaluable[AssetClass::B]);
  EXPECT_FALSE(v.value().classEvaluable[AssetClass::C]);
  EXPECT_EQ(v.value().classValue[AssetClass::C], Usd(29'850)) << "过期标的仍按上一个有效价计入（Q-13）";
  for (auto& [id, p] : snap.prices) p.usableForTriggers = false;  // 休市
  v = ValuePortfolio(snap);
  ASSERT_TRUE(v.ok());
  for (const auto cls : kAllClasses) EXPECT_FALSE(v.value().classEvaluable[cls]);
}

TEST(Unit_PF_07, T09_ValuationErrors) {
  Trace({.req = "PF-07", .ac = "PF-07.AC1", .type = 'U'});
  InstrumentPosition tsla;
  tsla.instrument = Con(900001202);
  tsla.assetClass = AssetClass::B;
  tsla.core = Shares(10);
  auto missingPrice = TslaSnapshot(tsla, Usd(1'000));
  missingPrice.prices.erase(Con(900001202));
  EXPECT_EQ(ValuePortfolio(missingPrice).code(), ErrorCode::InvalidArgument);
  auto dup = TslaSnapshot(tsla, Usd(1'000));
  dup.positions.push_back(tsla);
  EXPECT_EQ(ValuePortfolio(dup).code(), ErrorCode::InvalidArgument);
  PortfolioSnapshot empty;
  EXPECT_EQ(ValuePortfolio(empty).code(), ErrorCode::EmptyPortfolio);
}

TEST(Unit_PF_07, T10_NetLiquidationUsesActualSharesAndSubtractsBorrowing) {
  // PF-08⑤ 总净值 = Σ 各层实际持股 × 当前价 + 账户现金 − 借款（类别市值用日内额度，二者可不同）
  Trace({.req = "PF-07,PF-08", .ac = "PF-08.AC4", .dataset = "TD-PF-07", .type = 'U'});
  auto s = LoadTdPf("TD-PF/td-pf-07-core-target-negative.v2.json");
  ASSERT_TRUE(s.ok()) << s.error().message;
  auto nav = ComputeNetLiquidation(s.value().input.snapshot);
  ASSERT_TRUE(nav.ok()) << nav.error().message;
  EXPECT_EQ(nav.value(), Usd(100'000));
  auto snap = s.value().input.snapshot;
  snap.positions[1].intraday = Shares(0);  // 盘中已卖出日内 20 股（现金另计）
  snap.borrowed = Usd(1'000);
  nav = ComputeNetLiquidation(snap);
  ASSERT_TRUE(nav.ok());
  EXPECT_EQ(nav.value(), Usd(100'000 - 6'000 - 1'000));
  const auto v = ValuePortfolio(snap);
  ASSERT_TRUE(v.ok());
  EXPECT_EQ(v.value().classValue[AssetClass::B], Usd(30'000)) << "类别市值仍按额度 20 股计";
  ASSERT_EQ(v.value().items.size(), 3u);
  EXPECT_EQ(v.value().items[1].swingValue, Usd(9'000));
  EXPECT_EQ(v.value().items[1].intradayQuotaValue, Usd(6'000));
  EXPECT_EQ(v.value().items[1].classContribution, Usd(15'000));
}

// ================================================================ P0 修复轮（07 §2.3 M:PF07-06，A4-14 / D-05）
TEST(Unit_PF_07, T11_MarketClosedMakesEveryClassNonEvaluableIncludingCashOnlyClass) {
  // PF-06 / PF-08④：休市时不评估触发器 → ValuePortfolio 的 classEvaluable 三类都为 false。
  // C 类只含 CASH（没有任何持仓标的、也就没有"价格不可用于触发"的标的），它的 false 只能来自"休市"这一条规则。
  // 对照组：同一组合在开市时 A、B、C 都可评估。
  Trace({.req = "PF-07,PF-06,PF-08", .ac = "PF-07.AC1,PF-08.AC3", .rule = "§4.1", .type = 'U'});
  PortfolioSnapshot s;
  InstrumentPosition spy, tsla;
  spy.instrument = Con(900001401);
  spy.assetClass = AssetClass::A;
  spy.core = Shares(100);
  tsla.instrument = Con(900001402);
  tsla.assetClass = AssetClass::B;
  tsla.core = Shares(100);
  s.positions = {spy, tsla};
  s.accountCash = Usd(30'000);  // C 类 = 自由现金（只含 CASH）
  s.brokerNetLiquidation = Usd(100'000);
  ResolvedPrice open400, open300;
  open400.price = Px(400);
  open300.price = Px(300);
  s.prices[spy.instrument] = open400;
  s.prices[tsla.instrument] = open300;
  {
    const auto v = ValuePortfolio(s);
    ASSERT_TRUE(v.ok()) << v.error().message;
    for (const auto cls : kAllClasses) EXPECT_TRUE(v.value().classEvaluable[cls]) << "开市对照组 " << ToString(cls);
  }
  for (auto& [id, p] : s.prices) {  // 休市：按 PF-08④ 用上一收盘价，不可用于触发 / 下单（与 ResolveCurrentPrice 的休市结果一致）
    p.basis = PriceBasis::LastClose;
    p.marketOpen = false;
    p.usableForTriggers = false;
    p.usableForOrders = false;
  }
  const auto v = ValuePortfolio(s);
  ASSERT_TRUE(v.ok()) << v.error().message;
  EXPECT_FALSE(v.value().classEvaluable[AssetClass::A]);
  EXPECT_FALSE(v.value().classEvaluable[AssetClass::B]);
  EXPECT_FALSE(v.value().classEvaluable[AssetClass::C]) << "休市：只含 CASH 的 C 类也不评估";
  EXPECT_EQ(v.value().classValue[AssetClass::C], Usd(30'000)) << "估值照常";
}
