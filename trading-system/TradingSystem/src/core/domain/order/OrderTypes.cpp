#include "domain/order/OrderTypes.h"

#include "domain/common/Stub.h"

namespace ts {

std::string FormatOrderRef(OrderSource /*source*/, OrderId /*localId*/) { return {}; }
Result<ParsedOrderRef> ParseOrderRef(std::string_view /*orderRef*/) { TS_NOT_IMPLEMENTED(); }

}  // namespace ts
