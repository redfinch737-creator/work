#include "domain/portfolio/Position.h"

#include "domain/numeric/Int128.h"

namespace ts {

namespace {

Quantity& LayerQty(InstrumentPosition& p, Layer layer) noexcept {
  switch (layer) {
    case Layer::Swing: return p.swing;
    case Layer::Intraday: return p.intraday;
    case Layer::Core: break;
  }
  return p.core;
}

const Quantity& LayerQty(const InstrumentPosition& p, Layer layer) noexcept {
  return LayerQty(const_cast<InstrumentPosition&>(p), layer);  // 只读重载，复用同一映射
}

/// 加权平均价：(oldPrice × oldQty + price × qty) ÷ (oldQty + qty)，一次计算、四舍五入远离零（06 Q-08、Q-09）。
/// oldPrice 为空或 oldQty 为 0 时 = price。
Price WeightedAverage(std::optional<Price> oldPrice, Quantity oldQty, Price price, Quantity qty) {
  if (!oldPrice || oldQty.IsZero()) return price;
  const Quantity total = oldQty + qty;
  return Price::FromRaw(int128::MulAddDiv(oldPrice->raw(), oldQty.raw(), price.raw(), qty.raw(), total.raw()));
}

Error LayerCashShort(Layer layer) {
  return MakeError(ErrorCode::InvalidArgument, std::string("layer cash insufficient for buy in ") + std::string(ToString(layer)) + " (§4.1)");
}

}  // namespace

Quantity TotalShares(const InstrumentPosition& p) { return p.core + p.swing + p.intraday; }

std::int64_t WholeSharesInLayer(const InstrumentPosition& p, Layer layer) noexcept { return WholeShares(LayerQty(p, layer)); }

std::int64_t SellableShares(const InstrumentPosition& p, Layer layer, std::int64_t pendingSellShares) noexcept {
  const std::int64_t sellable = WholeSharesInLayer(p, layer) - pendingSellShares;
  return sellable > 0 ? sellable : 0;
}

Status ApplyBuyFill(InstrumentPosition& p, Layer layer, Quantity qty, Price price, BuySource /*source*/) {
  if (qty <= Quantity{} || price <= Price{}) return MakeError(ErrorCode::InvalidArgument, "ApplyBuyFill: qty and price must be > 0");
  const Money amount = MulPriceQty(price, qty);
  InstrumentPosition next = p;  // 全部算完再提交：失败时 p 不变
  if (layer == Layer::Intraday) {
    if (!p.intradayEnabledToday) return MakeError(ErrorCode::IntradayLayerDisabled, "ApplyBuyFill: intraday layer disabled today");
    if (p.intradayCash + p.intradayUnsettledCash < amount) return LayerCashShort(layer);
    next.intradayUnsettledCash -= amount;  // 06 IR-03：从未结算日内现金扣（可为负）
    next.intraday += qty;
    p = next;
    return OkStatus();  // Intraday 层买入不更新锚点（06 Q-08）
  }
  if (layer == Layer::Swing) {
    if (p.swingCash < amount) return LayerCashShort(layer);
    next.swingCash -= amount;
    next.swingEntry = WeightedAverage(p.swingEntry, p.swing, price, qty);
    next.swing += qty;
  } else {
    next.core += qty;
  }
  // 06 Q-08：Core / Swing 层的任何买入都按加权平均更新锚点
  next.stopAnchor = WeightedAverage(p.stopAnchor, p.core + p.swing, price, qty);
  p = next;
  return OkStatus();
}

Status ApplySellFill(InstrumentPosition& p, Layer layer, Quantity qty, Price price) {
  if (qty <= Quantity{} || price <= Price{}) return MakeError(ErrorCode::InvalidArgument, "ApplySellFill: qty and price must be > 0");
  if (qty > SharesToQuantity(WholeSharesInLayer(p, layer))) {
    return MakeError(ErrorCode::InsufficientShares, "ApplySellFill: exceeds whole shares in layer (fractional shares are not sellable, §4.1)");
  }
  const Money amount = MulPriceQty(price, qty);
  InstrumentPosition next = p;
  LayerQty(next, layer) -= qty;
  if (layer == Layer::Swing) {
    next.swingCash += amount;
    if (next.swing.IsZero()) next.swingEntry.reset();
  } else if (layer == Layer::Intraday) {
    next.intradayUnsettledCash += amount;  // 06 IR-03：收盘结算前不计入任何类别
  }
  if ((next.core + next.swing).IsZero()) next.stopAnchor.reset();  // Core + Swing 卖到 0 → 锚点清空
  p = next;
  return OkStatus();
}

Status TransferCoreToSwing(InstrumentPosition& p, std::int64_t shares, Price latestPrice) {
  if (shares <= 0 || latestPrice <= Price{}) return MakeError(ErrorCode::InvalidArgument, "TransferCoreToSwing: shares and price must be > 0");
  if (shares > WholeSharesInLayer(p, Layer::Core)) return MakeError(ErrorCode::InsufficientShares, "TransferCoreToSwing: not enough Core shares");
  const Quantity qty = SharesToQuantity(shares);
  InstrumentPosition next = p;
  next.swingEntry = WeightedAverage(p.swingEntry, p.swing, latestPrice, qty);
  next.core -= qty;
  next.swing += qty;
  p = next;
  return OkStatus();
}

void SetBrokerAverageCost(InstrumentPosition& p, std::optional<Price> brokerAvgCost) noexcept { p.brokerAvgCost = brokerAvgCost; }

void SettleIntradayCash(InstrumentPosition& p) {
  p.intradayCash += p.intradayUnsettledCash;
  p.intradayUnsettledCash = Money{};
}

Result<Price> StopPriceFromAnchor(const InstrumentPosition& p, Ratio stopLossPct, std::optional<Price> minTick) {
  if (!p.stopAnchor) return MakeError(ErrorCode::NotFound, "StopPriceFromAnchor: no stop anchor");
  if (stopLossPct < Ratio{} || stopLossPct >= Ratio::FromRaw(Ratio::kScale)) {
    return MakeError(ErrorCode::InvalidArgument, "StopPriceFromAnchor: stop loss must be in [0, 1)");
  }
  if (minTick && *minTick <= Price{}) return MakeError(ErrorCode::InvalidArgument, "StopPriceFromAnchor: minTick must be > 0");
  const std::int64_t keep = Ratio::kScale - stopLossPct.raw();  // (1 − Z) × 10⁶
  // 精确值 = 锚点 raw × keep ÷ 10⁶（Price raw，有理数）；缺省价位按精确值与 1 美元比较推断（06 IR-06）
  const bool atLeastOneDollar = int128::CompareProducts(p.stopAnchor->raw(), keep, Price::kScale, Ratio::kScale) >= 0;
  const std::int64_t tick = minTick ? minTick->raw() : (atLeastOneDollar ? 100 : 1);
  // 一次向上取整到最小价位：ceil(精确值 ÷ tick) × tick
  const std::int64_t ticks = int128::MulDiv(p.stopAnchor->raw(), keep, int128::CheckedMul(Ratio::kScale, tick), RoundingMode::Ceil);
  return Price::FromRaw(int128::CheckedMul(ticks, tick));
}

}  // namespace ts
