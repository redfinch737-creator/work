#include "domain/portfolio/Position.h"

#include "domain/common/Stub.h"

namespace ts {

Quantity TotalShares(const InstrumentPosition& /*p*/) { return Quantity{}; }
std::int64_t WholeSharesInLayer(const InstrumentPosition& /*p*/, Layer /*layer*/) noexcept { return 0; }
std::int64_t SellableShares(const InstrumentPosition& /*p*/, Layer /*layer*/, std::int64_t /*pendingSellShares*/) noexcept {
  return 0;
}
Status ApplyBuyFill(InstrumentPosition& /*p*/, Layer /*layer*/, Quantity /*qty*/, Price /*price*/, BuySource /*source*/) {
  TS_NOT_IMPLEMENTED();
}
Status ApplySellFill(InstrumentPosition& /*p*/, Layer /*layer*/, Quantity /*qty*/, Price /*price*/) { TS_NOT_IMPLEMENTED(); }
Status TransferCoreToSwing(InstrumentPosition& /*p*/, std::int64_t /*shares*/, Price /*latestPrice*/) { TS_NOT_IMPLEMENTED(); }
void SetBrokerAverageCost(InstrumentPosition& /*p*/, std::optional<Price> /*brokerAvgCost*/) noexcept {}
Result<Price> StopPriceFromAnchor(const InstrumentPosition& /*p*/, Ratio /*stopLossPct*/) { TS_NOT_IMPLEMENTED(); }

}  // namespace ts
