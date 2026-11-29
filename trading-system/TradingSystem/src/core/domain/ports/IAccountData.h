#pragma once
/// @file IAccountData.h
/// @brief IAccountData（ARC-02、ARC-07③）。真实实现在 TradingInfra（P1a 起），Fake 在 tests/fakes/（P0）。

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "domain/common/Result.h"
#include "domain/numeric/FixedPoint.h"
#include "domain/time/Time.h"

namespace ts {

/// @brief 账户数据（ARC-07③）：净值、现金、可用资金。
struct AccountSummary {
  std::string account;
  Money netLiquidation{};     ///< PF-08⑤ 核对
  Money totalCash{};          ///< 含未结算
  Money settledCash{};        ///< RSK-07（仅现金账户）
  Money availableFunds{};
  Money borrowed{};           ///< RSK-11：应为 0
  TimestampUtc asOf{};
};

class IAccountData {
 public:
  virtual ~IAccountData() = default;
  /// @brief 请求刷新（异步，真实实现用 reqAccountSummary）。@return 失败：NotConnected、AccountNotVerified
  virtual Status RequestRefresh() = 0;
  /// @brief 最近一次收到的摘要。@return 失败：NotFound（尚未收到）
  [[nodiscard]] virtual Result<AccountSummary> Latest() const = 0;
};

}  // namespace ts
