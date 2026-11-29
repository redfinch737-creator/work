#include "domain/pricing/PriceResolver.h"

#include "domain/numeric/Int128.h"

namespace ts {

Result<ResolvedPrice> ResolveCurrentPrice(const QuoteState& quote, bool marketOpen) {
  ResolvedPrice r;
  r.marketOpen = marketOpen;
  if (!marketOpen) {
    // PF-08④：休市时用最近收盘价显示，触发器不计算
    if (!quote.lastClose) return MakeError(ErrorCode::StalePrice, "market closed and no last close price");
    r.price = *quote.lastClose;
    r.basis = PriceBasis::LastClose;
    r.usableForTriggers = false;
    r.usableForOrders = false;
    r.displayNote = "休市，按收盘价";
    return r;
  }
  if (quote.stale) {
    // PF-08④：过期时用上一个有效价显示并标黄；含该标的的类别不做触发判断、不生成该标的订单
    if (!quote.lastValid) return MakeError(ErrorCode::StalePrice, "quote stale and no last valid price");
    r.price = *quote.lastValid;
    r.basis = PriceBasis::LastValidStale;
    r.stale = true;
    r.usableForTriggers = false;
    r.usableForOrders = false;
    r.displayNote = "行情过期，按上一个有效价";
    return r;
  }
  if (quote.lastTrade) {
    r.price = *quote.lastTrade;
    r.basis = PriceBasis::LastTrade;
    return r;
  }
  if (!quote.bid || !quote.ask) return MakeError(ErrorCode::StalePrice, "no trade and no complete bid/ask");
  // EX-MD-04：零成交用买卖中间价，四舍五入远离零到 10⁻⁴
  r.price = Price::FromRaw(int128::DivRound(int128::CheckedAdd(quote.bid->raw(), quote.ask->raw()), 2, RoundingMode::HalfAwayFromZero));
  r.basis = PriceBasis::MidQuote;
  return r;
}

}  // namespace ts
