#pragma once
/// @file SmokeChecklist.h
/// @brief P0 退出标准③ 最小连接程序（ib_connect_smoke）中与 TWS API 无关的部分（07 §4.1、A3-05、D-08）。
///
/// **本环境未编译、未运行 TWS 部分（无 TWS API 源码 / IB Gateway）**。本文件与 SmokeChecklist.cpp 只用 C++ 标准库 + TradingCore，
/// 不 include 任何 TWS 头文件，在 Linux 默认构建中以 -Werror 编译，并由 SmokeChecklistSelfCheck 用模拟回调序列自检。
///
/// 职责：
/// - 参数解析与校验（ParseSmokeArgs）；
/// - 回调顺序与流程（SmokeSession）：CON-04①（连接前，ts::CheckPreConnect）→ 连接 → 等待 managedAccounts 与 nextValidId →
///   CON-04②（ts::CheckManagedAccounts，收到 managedAccounts 后、发出任何请求前；不符 → 立即断开，断开前请求数 = 0）→
///   reqAccountSummary（NetLiquidation、TotalCashValue、AvailableFunds）→ accountSummaryEnd → reqPositions → positionEnd →
///   取消订阅 → 断开；
/// - 错误码白名单：只允许 2104、2106、2158（§7.2 P0 退出标准③）；
/// - 账户号脱敏（ts::MaskAccountId，只留后 4 位，TST-07 / ACC-06）：日志中的每个账户号，以及 TWS 错误文本中疑似账户号的片段；
/// - 退出码（SmokeExit）。
///
/// 只读（CON-08）：SmokeSession 只会要求驱动程序发出"读账户摘要 / 读持仓 / 取消这两个订阅 / 断开"，没有任何下单、撤单类动作。
///
/// TWS 驱动（IbConnectSmoke.cpp）把 EWrapper 回调逐个转成 SmokeSession::On*() 调用，再执行返回的 SmokeStep。
/// 所有 On*() 都不读时钟：时间戳由调用方传入（便于自检与回放）；超时由驱动计时、调用 OnTimeout()。

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "domain/account/AccountMode.h"
#include "domain/common/Result.h"

namespace ts::smoke {

/// @brief 退出码（07 §4.1 第 4 条）。
enum class SmokeExit : int {
  Ok = 0,                   ///< 成功：读完账户摘要与持仓，正常断开，只出现白名单内错误码
  ConfigRejected = 2,       ///< 参数错误 / CON-04① 拒绝（未发起连接）/ Live 确认失败
  ConnectFailed = 3,        ///< 连接失败（eConnect 失败、连接被关闭、回调顺序异常）
  AccountMismatch = 4,      ///< CON-04② 不符（managedAccounts 不含配置账户或前缀与模式不符）
  Timeout = 5,              ///< 等待回调超时
  UnexpectedErrorCode = 6,  ///< 出现白名单（2104 / 2106 / 2158）外的错误码
};

std::string_view ToString(SmokeExit e) noexcept;

/// @brief 白名单内的 TWS 错误码（只是"数据农场连接正常"类通知）：2104、2106、2158。
bool IsAllowedErrorCode(int code) noexcept;

/// @brief 账户摘要请求的标签（07 §4.1 第 2 条）。
inline constexpr std::string_view kAccountSummaryTags = "NetLiquidation,TotalCashValue,AvailableFunds";
/// @brief 账户摘要请求号（只有这一个请求）。
inline constexpr int kAccountSummaryReqId = 9001;

/// @brief 命令行参数。
struct SmokeOptions {
  AccountConnectionConfig connection;    ///< mode / accountId / host / port / clientId（默认 clientId 7，ARC-08②）
  std::optional<std::string> liveConfirmLast4;  ///< Live 模式须给出账户号后 4 位（ARC-06 / CON-04③）
  int timeoutSeconds{30};                ///< 每个等待阶段的超时（1..600 秒）
  std::string logPath{"ib_connect_smoke.log"};
};

/// @brief 用法说明（--help）。
std::string SmokeUsage();

/// @brief 解析命令行（不含 argv[0]）。
/// 参数：--mode paper|live（必填；replay 不连接券商，拒绝）、--account <账户号>（必填）、--host（默认 127.0.0.1）、
///       --port（默认 paper 4002 / live 4001，即 IB Gateway）、--client-id（默认 7）、--timeout <秒>（默认 30）、
///       --log <文件>（默认 ib_connect_smoke.log）、--confirm-last4 <4 位>（Live 必填）。
/// @return 失败：InvalidArgument（未知参数、缺值、数值非法、缺必填项、mode = replay）。--help 返回 InvalidArgument 且 message == "help"。
Result<SmokeOptions> ParseSmokeArgs(const std::vector<std::string>& args);

/// @brief 把文本中疑似账户号（DU / DF / U / F 后接 ≥ 4 位数字）替换为脱敏形式（ts::MaskAccountId，只留后 4 位）。
std::string MaskAccountsInText(std::string_view text);

/// @brief 驱动程序收到 SmokeSession 返回后应执行的动作（按顺序执行）。
enum class SmokeRequest : std::uint8_t {
  RequestAccountSummary,  ///< reqAccountSummary(kAccountSummaryReqId, "All", kAccountSummaryTags)
  RequestPositions,       ///< reqPositions()
  CancelAccountSummary,   ///< cancelAccountSummary(kAccountSummaryReqId)
  CancelPositions,        ///< cancelPositions()
  Disconnect,             ///< eDisconnect()；之后驱动结束事件循环并以 SmokeSession::Exit() 退出
};

std::string_view ToString(SmokeRequest r) noexcept;

/// @brief 一次回调处理的结果：要写入日志的行（不含时间戳，账户号已脱敏）与要执行的动作。
struct SmokeStep {
  std::vector<std::string> logLines;
  std::vector<SmokeRequest> requests;
};

/// @brief 流程阶段。
enum class SmokePhase : std::uint8_t {
  NotStarted,          ///< 尚未做 CON-04①
  Connecting,          ///< CON-04① 通过，eConnect 进行中 / 等待 managedAccounts 与 nextValidId
  WaitingSummary,      ///< 已发 reqAccountSummary，等待 accountSummaryEnd
  WaitingPositions,    ///< 已发 reqPositions，等待 positionEnd
  Finished,            ///< 已决定退出码（已要求断开或从未连接）
};

std::string_view ToString(SmokePhase p) noexcept;

/// @brief 回调顺序检查与流程控制（纯逻辑，不读时钟、不做 I/O）。
class SmokeSession {
 public:
  explicit SmokeSession(SmokeOptions options);

  /// @brief CON-04①（及 Live 的后 4 位确认）。通过 → Connecting，驱动随后 eConnect；不通过 → Finished(ConfigRejected)。
  SmokeStep Begin();
  /// @brief eConnect 返回 false（或连接后立即断开）。连接尚未完成握手时退出码为 ConnectFailed（覆盖握手期间的错误码 502 等）。
  SmokeStep OnConnectFailed(std::string_view detail);
  /// @brief eConnect 返回 true（记录 serverVersion / TwsConnectionTime 由驱动写日志）。
  SmokeStep OnConnected(int serverVersion, std::string_view twsConnectionTime);

  SmokeStep OnConnectAck();
  SmokeStep OnManagedAccounts(std::string_view accountsList);
  SmokeStep OnNextValidId(std::int64_t orderId);
  SmokeStep OnAccountSummary(int reqId, std::string_view account, std::string_view tag, std::string_view value,
                             std::string_view currency);
  SmokeStep OnAccountSummaryEnd(int reqId);
  /// @param position 持仓数量的十进制文本（TWS API 的 Decimal 由驱动转成文本）
  SmokeStep OnPosition(std::string_view account, std::string_view symbol, std::string_view secType, std::int64_t conId,
                       std::string_view position, double avgCost);
  SmokeStep OnPositionEnd();
  SmokeStep OnError(std::int64_t id, int code, std::string_view message);
  SmokeStep OnConnectionClosed();
  /// @brief 当前阶段等待超时（驱动按 timeoutSeconds 计时；每进入一个新的等待阶段重新计时）。
  SmokeStep OnTimeout();

  [[nodiscard]] SmokePhase Phase() const noexcept { return phase_; }
  [[nodiscard]] bool Finished() const noexcept { return phase_ == SmokePhase::Finished; }
  /// @pre Finished()
  [[nodiscard]] SmokeExit Exit() const noexcept { return exit_; }
  /// @brief 已发出的请求数（reqAccountSummary / reqPositions）。CON-04② 不符时断开前必须为 0。
  [[nodiscard]] int RequestsSent() const noexcept { return requestsSent_; }
  /// @brief 是否已收到 CON-04② 所需的 managedAccounts 且通过检查。
  [[nodiscard]] bool AccountVerified() const noexcept { return accountVerified_; }
  [[nodiscard]] const SmokeOptions& Options() const noexcept { return options_; }
  /// @brief 白名单外的错误码（按出现顺序）。
  [[nodiscard]] const std::vector<int>& UnexpectedCodes() const noexcept { return unexpectedCodes_; }

 private:
  SmokeStep MaybeRequestSummary();
  SmokeStep Fail(SmokeExit exit, std::string line);
  void FinishWith(SmokeStep& step, SmokeExit exit);

  SmokeOptions options_;
  SmokePhase phase_{SmokePhase::NotStarted};
  SmokeExit exit_{SmokeExit::Ok};
  bool connected_{false};          ///< eConnect 成功
  bool handshakeDone_{false};      ///< managedAccounts 与 nextValidId 都已收到
  bool gotManagedAccounts_{false};
  bool gotNextValidId_{false};
  bool accountVerified_{false};
  bool summarySubscribed_{false};
  bool positionsSubscribed_{false};
  int requestsSent_{0};
  int summaryRows_{0};
  int positionRows_{0};
  std::vector<int> unexpectedCodes_;
};

/// @brief 日志行前缀用的 UTC 时间戳："YYYY-MM-DDTHH:MM:SS.mmmZ"。@param unixMillis 自 1970-01-01 UTC 的毫秒数
std::string FormatUtcMillis(std::int64_t unixMillis);

}  // namespace ts::smoke
