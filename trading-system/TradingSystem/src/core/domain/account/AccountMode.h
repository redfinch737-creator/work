#pragma once
/// @file AccountMode.h
/// @brief 运行模式（ARC-06）与账户模式三道检查（CON-04）。
///
/// 规则：
/// - ARC-06：运行模式 Replay / Paper / Live 由配置决定，默认 Paper；Live 启动需输入账户号后 4 位确认，并通过 CON-04 全部检查。
/// - CON-04①（连接前）：配置的模式与账户号前缀一致（Paper 须以 DU 开头，Live 不得以 DU 开头）；
///   端口为默认值时还须与模式匹配（RT-12：TWS 7497 = Paper / 7496 = Live；Gateway 4002 = Paper / 4001 = Live），否则不发起连接。
/// - CON-04②（连接后、发出任何请求之前）：券商返回的 managedAccounts 必须包含配置的账户号且前缀与模式一致，
///   否则立即断开、记日志、提示（执行者：app::AccountVerifiedBroker）。
/// - CON-04③：Live 启动须输入账户号后 4 位（ARC-06）。
/// Replay 模式跳过这些检查且不连接券商（06 Q-21）：CheckPreConnect 对 Replay 直接成功，VerifyLiveConfirmation 对非 Live 直接成功。

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "domain/common/Result.h"

namespace ts {

enum class RunMode : std::uint8_t { Replay, Paper, Live };

std::string_view ToString(RunMode m) noexcept;
/// @brief "replay" / "paper" / "live"（配置文件用小写）。@return 失败：ParseError
Result<RunMode> ParseRunMode(std::string_view text);

/// @brief 检查所需的连接配置（账户号在 P1a 起由 ISecretStore 提供，P0 从 TD-CFG-01 样本读入）。
struct AccountConnectionConfig {
  RunMode mode{RunMode::Paper};
  std::string accountId;          ///< 如 "DU1234567"
  std::string host{"127.0.0.1"};  ///< ACC-05（P1a）只接受本机
  int port{7497};
  int clientId{7};                ///< ARC-08②
};

/// @brief 默认端口对应的模式（RT-12）。@return 非默认端口返回空（CON-04① 只在端口为默认值时校验）
std::optional<RunMode> ModeOfDefaultPort(int port) noexcept;

/// @brief CON-04① 连接前检查。
/// @return 成功 = 可以发起连接；失败：ModeAccountPrefixMismatch、ModePortMismatch、InvalidArgument（账户号为空）
/// @req CON-04①, CON-04.AC1（TD-CFG-01 错配样本不发起连接）@ex EX-SC-01（P1a 集成）
Status CheckPreConnect(const AccountConnectionConfig& config);

/// @brief CON-04② managedAccounts 检查。
/// @param managedAccounts 券商 managedAccounts 回调中的账户列表（已按逗号拆分、去空白）
/// @return 成功 = 可以发出请求；失败：ManagedAccountMismatch
/// @req CON-04②, CON-04.AC2
Status CheckManagedAccounts(const AccountConnectionConfig& config, const std::vector<std::string>& managedAccounts);

/// @brief 把 managedAccounts 回调的原始字符串（如 "DU111,DU222"）拆成列表。
std::vector<std::string> SplitManagedAccounts(std::string_view raw);

/// @brief ARC-06 / CON-04③ Live 启动确认。非 Live 模式直接成功。
/// @param enteredLast4 孟军输入的后 4 位（未输入为空）
/// @return 失败：LiveConfirmationRequired（未输入）、LiveConfirmationMismatch（输错）。不计次数、不锁定（06 Q-22）。
/// @req ARC-06, ARC-06.AC1, CON-04③
Status VerifyLiveConfirmation(const AccountConnectionConfig& config, std::optional<std::string_view> enteredLast4);

/// @brief 账户号脱敏：只保留后 4 位（ACC-01②、ACC-06，P1a 使用；日志从 P0 起就应使用）。例："U9876543" → "****6543"。
std::string MaskAccountId(std::string_view accountId);

}  // namespace ts
