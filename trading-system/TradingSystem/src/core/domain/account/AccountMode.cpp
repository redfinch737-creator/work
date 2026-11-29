#include "domain/account/AccountMode.h"

#include "domain/common/Stub.h"

namespace ts {

std::string_view ToString(RunMode m) noexcept {
  switch (m) {
    case RunMode::Replay: return "replay";
    case RunMode::Paper: return "paper";
    case RunMode::Live: return "live";
  }
  return "?";
}

Result<RunMode> ParseRunMode(std::string_view /*text*/) { TS_NOT_IMPLEMENTED(); }
std::optional<RunMode> ModeOfDefaultPort(int /*port*/) noexcept { return std::nullopt; }
Status CheckPreConnect(const AccountConnectionConfig& /*config*/) { TS_NOT_IMPLEMENTED(); }
Status CheckManagedAccounts(const AccountConnectionConfig& /*config*/, const std::vector<std::string>& /*managedAccounts*/) {
  TS_NOT_IMPLEMENTED();
}
std::vector<std::string> SplitManagedAccounts(std::string_view /*raw*/) { return {}; }
Status VerifyLiveConfirmation(const AccountConnectionConfig& /*config*/, std::optional<std::string_view> /*enteredLast4*/) {
  TS_NOT_IMPLEMENTED();
}
std::string MaskAccountId(std::string_view /*accountId*/) { return {}; }

}  // namespace ts
