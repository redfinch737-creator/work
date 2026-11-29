#include "domain/portfolio/Valuation.h"

#include "domain/common/Stub.h"

namespace ts {

Result<PortfolioValuation> ValuePortfolio(const PortfolioSnapshot& /*snapshot*/) { TS_NOT_IMPLEMENTED(); }
Result<Money> ComputeNetLiquidation(const PortfolioSnapshot& /*snapshot*/) { TS_NOT_IMPLEMENTED(); }
Status CheckNetLiquidationDeviation(Money /*localNetLiq*/, Money /*brokerNetLiq*/, Ratio /*tolerance*/) { TS_NOT_IMPLEMENTED(); }

}  // namespace ts
