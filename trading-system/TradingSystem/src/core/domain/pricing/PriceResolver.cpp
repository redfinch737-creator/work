#include "domain/pricing/PriceResolver.h"

#include "domain/common/Stub.h"

namespace ts {

Result<ResolvedPrice> ResolveCurrentPrice(const QuoteState& /*quote*/, bool /*marketOpen*/) { TS_NOT_IMPLEMENTED(); }

}  // namespace ts
