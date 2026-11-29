#include "domain/account/AccountMode.h"

#include <algorithm>

namespace ts {

namespace {

bool StartsWithDu(std::string_view account) noexcept { return account.size() >= 2 && account.substr(0, 2) == "DU"; }

/// CON-04①②：Paper 账户须以 DU 开头，Live 账户不得以 DU 开头。Replay 不检查（06 Q-21）。
bool PrefixMatchesMode(RunMode mode, std::string_view account) noexcept {
  return mode == RunMode::Paper ? StartsWithDu(account) : !StartsWithDu(account);
}

std::string_view Trim(std::string_view s) noexcept {
  const auto b = s.find_first_not_of(" \t\r\n");
  if (b == std::string_view::npos) return {};
  const auto e = s.find_last_not_of(" \t\r\n");
  return s.substr(b, e - b + 1);
}

}  // namespace

std::string_view ToString(RunMode m) noexcept {
  switch (m) {
    case RunMode::Replay: return "replay";
    case RunMode::Paper: return "paper";
    case RunMode::Live: return "live";
  }
  return "?";
}

Result<RunMode> ParseRunMode(std::string_view text) {
  if (text == "replay") return RunMode::Replay;
  if (text == "paper") return RunMode::Paper;
  if (text == "live") return RunMode::Live;
  return MakeError(ErrorCode::ParseError, "ParseRunMode: expected replay / paper / live");
}

std::optional<RunMode> ModeOfDefaultPort(int port) noexcept {
  switch (port) {
    case 7497:  // TWS Paper（RT-12）
    case 4002:  // IB Gateway Paper
      return RunMode::Paper;
    case 7496:  // TWS Live
    case 4001:  // IB Gateway Live
      return RunMode::Live;
    default:
      return std::nullopt;
  }
}

Status CheckPreConnect(const AccountConnectionConfig& config) {
  if (config.mode == RunMode::Replay) return OkStatus();  // 06 Q-21：Replay 不连接券商，不做 CON-04 检查
  if (config.accountId.empty()) return MakeError(ErrorCode::InvalidArgument, "CON-04①: account id is empty");
  if (!PrefixMatchesMode(config.mode, config.accountId)) {
    return MakeError(ErrorCode::ModeAccountPrefixMismatch, "CON-04①: account prefix does not match mode " +
                                                               std::string(ToString(config.mode)) + " (" + MaskAccountId(config.accountId) + ")");
  }
  const auto portMode = ModeOfDefaultPort(config.port);
  if (portMode && *portMode != config.mode) {
    return MakeError(ErrorCode::ModePortMismatch, "CON-04①: default port " + std::to_string(config.port) + " belongs to " +
                                                      std::string(ToString(*portMode)));
  }
  return OkStatus();
}

Status CheckManagedAccounts(const AccountConnectionConfig& config, const std::vector<std::string>& managedAccounts) {
  const bool listed = std::find(managedAccounts.begin(), managedAccounts.end(), config.accountId) != managedAccounts.end();
  if (!listed || config.accountId.empty() || !PrefixMatchesMode(config.mode, config.accountId)) {
    return MakeError(ErrorCode::ManagedAccountMismatch,
                     "CON-04②: managedAccounts does not contain the configured account " + MaskAccountId(config.accountId));
  }
  return OkStatus();
}

std::vector<std::string> SplitManagedAccounts(std::string_view raw) {
  std::vector<std::string> out;
  std::size_t pos = 0;
  while (pos <= raw.size()) {
    std::size_t comma = raw.find(',', pos);
    if (comma == std::string_view::npos) comma = raw.size();
    const std::string_view item = Trim(raw.substr(pos, comma - pos));
    if (!item.empty()) out.emplace_back(item);
    pos = comma + 1;
  }
  return out;
}

Status VerifyLiveConfirmation(const AccountConnectionConfig& config, std::optional<std::string_view> enteredLast4) {
  if (config.mode != RunMode::Live) return OkStatus();
  // 06 Q-22：每次调用独立判定，不计次数、不锁定；失败的日志由调用方写（不记录输入的数字）
  if (!enteredLast4 || enteredLast4->empty()) {
    return MakeError(ErrorCode::LiveConfirmationRequired, "ARC-06: Live start requires the last 4 digits of the account");
  }
  const std::string_view account = config.accountId;
  const bool match = account.size() >= 4 && *enteredLast4 == account.substr(account.size() - 4);
  if (!match) return MakeError(ErrorCode::LiveConfirmationMismatch, "ARC-06: last 4 digits do not match");
  return OkStatus();
}

std::string MaskAccountId(std::string_view accountId) {
  const std::size_t keep = std::min<std::size_t>(4, accountId.size());
  return "****" + std::string(accountId.substr(accountId.size() - keep));
}

}  // namespace ts
