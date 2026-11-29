#include "TdIbScript.h"

#include "domain/common/Stub.h"

namespace ts::fakes {

Result<TdIbScript> ParseTdIbScript(std::string_view /*jsonl*/, std::string_view /*metaJson*/) { TS_NOT_IMPLEMENTED(); }

const std::vector<std::string_view>& KnownTdIbCallbacks() {
  static const std::vector<std::string_view> kNames = {
      "connectAck", "connectionClosed", "nextValidId", "managedAccounts", "orderStatus", "openOrder", "openOrderEnd",
      "execDetails", "execDetailsEnd", "commissionReport", "position", "positionEnd", "error", "currentTime",
      "marketDataType", "tickPrice"};
  return kNames;
}

}  // namespace ts::fakes
