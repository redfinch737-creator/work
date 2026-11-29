#include "domain/portfolio/Valuation.h"

#include <set>

#include "domain/numeric/Int128.h"

namespace ts {

Result<PortfolioValuation> ValuePortfolio(const PortfolioSnapshot& snapshot) {
  PortfolioValuation v;
  for (const auto cls : kAllClasses) v.classEvaluable[cls] = true;
  bool marketClosed = false;
  Money layerCash{};
  std::set<InstrumentId> seen;
  for (const auto& p : snapshot.positions) {
    if (!seen.insert(p.instrument).second) {
      return MakeError(ErrorCode::InvalidArgument, "ValuePortfolio: instrument " + std::to_string(p.instrument.conId) + " appears twice");
    }
    const auto it = snapshot.prices.find(p.instrument);
    if (it == snapshot.prices.end()) {
      return MakeError(ErrorCode::InvalidArgument, "ValuePortfolio: no current price for " + std::to_string(p.instrument.conId));
    }
    const ResolvedPrice& price = it->second;
    InstrumentValuation iv;
    iv.instrument = p.instrument;
    iv.assetClass = p.assetClass;
    iv.coreValue = MulPriceQty(price.price, p.core);
    iv.swingValue = MulPriceQty(price.price, p.swing);
    iv.swingCash = p.swingCash;
    iv.intradayQuotaValue = MulPriceQty(price.price, p.intradayQuota);  // §4.1：类别市值用日内额度，不用盘中实际股数
    iv.intradayCash = p.intradayCash;
    iv.nonCoreValue = iv.swingValue + iv.swingCash + iv.intradayQuotaValue + iv.intradayCash;
    iv.classContribution = iv.coreValue + iv.nonCoreValue;
    iv.priceUsableForTriggers = price.usableForTriggers;
    iv.priceUsableForOrders = price.usableForOrders;
    // 盘中未结算的日内现金不计入任何类别（06 IR-03），但它在账户现金中，须从自由现金扣除
    layerCash += p.swingCash + p.intradayCash + p.intradayUnsettledCash;
    v.classValue[p.assetClass] += iv.classContribution;
    if (!price.usableForTriggers) v.classEvaluable[p.assetClass] = false;  // PF-08④ / 06 Q-13：只有含该标的的类别不评估
    marketClosed = marketClosed || !price.marketOpen;
    v.items.push_back(iv);
  }
  // §4.1：自由现金 = 账户现金 − Σ 全部层现金 − 在途买单占用；计入 C 类 CASH
  v.freeCash = snapshot.accountCash - layerCash - snapshot.pendingBuyReservation;
  v.freeCashNegative = v.freeCash.IsNegative();
  v.classValue[AssetClass::C] += v.freeCash;
  for (const auto cls : kAllClasses) {
    v.classTotal += v.classValue[cls];
    if (marketClosed) v.classEvaluable[cls] = false;  // 休市：全部类别不评估（PF-06）
  }
  if (v.classTotal <= Money{}) return MakeError(ErrorCode::EmptyPortfolio, "ValuePortfolio: total class value <= 0");
  for (const auto cls : kAllClasses) v.actual[cls] = RatioOf(v.classValue[cls], v.classTotal).value();  // classTotal > 0
  return v;
}

Result<Money> ComputeNetLiquidation(const PortfolioSnapshot& snapshot) {
  // PF-08⑤：Σ 各层实际持股 × 当前价 + 账户现金（含未结算）− 借款
  Money nav = snapshot.accountCash - snapshot.borrowed;
  for (const auto& p : snapshot.positions) {
    const auto it = snapshot.prices.find(p.instrument);
    if (it == snapshot.prices.end()) {
      return MakeError(ErrorCode::InvalidArgument, "ComputeNetLiquidation: no current price for " + std::to_string(p.instrument.conId));
    }
    nav += MulPriceQty(it->second.price, TotalShares(p));
  }
  return nav;
}

Status CheckNetLiquidationDeviation(Money localNetLiq, Money brokerNetLiq, Ratio tolerance) {
  if (brokerNetLiq <= Money{}) return MakeError(ErrorCode::InvalidArgument, "broker NetLiquidation must be > 0");
  // 06 Q-10：|L − B| ÷ B 严格大于容差才失败；用精确整数比较 |L − B| × 10⁶ > 容差 raw × B
  const Money diff = (localNetLiq - brokerNetLiq).Abs();
  if (int128::CompareProducts(diff.raw(), Ratio::kScale, tolerance.raw(), brokerNetLiq.raw()) > 0) {
    return MakeError(ErrorCode::NetLiqDeviation, "local net liquidation " + localNetLiq.ToString() + " deviates from broker " +
                                                     brokerNetLiq.ToString() + " by more than " + tolerance.ToString());
  }
  return OkStatus();
}

}  // namespace ts
