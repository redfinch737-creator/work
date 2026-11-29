// SmokeChecklist.cpp —— ib_connect_smoke 中与 TWS API 无关的部分（07 §4.1、A3-05）。只用 C++ 标准库 + TradingCore。
// 本文件在 Linux 默认构建中编译（-Werror）并由 SmokeChecklistSelfCheck 自检；TWS 驱动 IbConnectSmoke.cpp 本环境未编译、未运行。
#include "SmokeChecklist.h"

#include <cctype>
#include <charconv>
#include <utility>

#include "domain/time/Time.h"

namespace ts::smoke {

namespace {

bool ParseInt(std::string_view text, int& out) {
  if (text.empty()) return false;
  const char* first = text.data();
  const char* last = text.data() + text.size();
  const auto r = std::from_chars(first, last, out);
  return r.ec == std::errc{} && r.ptr == last;
}

bool IsDigit(char c) noexcept { return c >= '0' && c <= '9'; }
bool IsAlnum(char c) noexcept { return std::isalnum(static_cast<unsigned char>(c)) != 0; }

}  // namespace

// ============================================================================ 枚举名
std::string_view ToString(SmokeExit e) noexcept {
  switch (e) {
    case SmokeExit::Ok: return "OK";
    case SmokeExit::ConfigRejected: return "CONFIG_REJECTED";
    case SmokeExit::ConnectFailed: return "CONNECT_FAILED";
    case SmokeExit::AccountMismatch: return "ACCOUNT_MISMATCH";
    case SmokeExit::Timeout: return "TIMEOUT";
    case SmokeExit::UnexpectedErrorCode: return "UNEXPECTED_ERROR_CODE";
  }
  return "?";
}

std::string_view ToString(SmokeRequest r) noexcept {
  switch (r) {
    case SmokeRequest::RequestAccountSummary: return "reqAccountSummary";
    case SmokeRequest::RequestPositions: return "reqPositions";
    case SmokeRequest::CancelAccountSummary: return "cancelAccountSummary";
    case SmokeRequest::CancelPositions: return "cancelPositions";
    case SmokeRequest::Disconnect: return "eDisconnect";
  }
  return "?";
}

std::string_view ToString(SmokePhase p) noexcept {
  switch (p) {
    case SmokePhase::NotStarted: return "NotStarted";
    case SmokePhase::Connecting: return "Connecting";
    case SmokePhase::WaitingSummary: return "WaitingSummary";
    case SmokePhase::WaitingPositions: return "WaitingPositions";
    case SmokePhase::Finished: return "Finished";
  }
  return "?";
}

bool IsAllowedErrorCode(int code) noexcept { return code == 2104 || code == 2106 || code == 2158; }

// ============================================================================ 参数
std::string SmokeUsage() {
  return "ib_connect_smoke --mode paper|live --account <account> [--host 127.0.0.1] [--port <port>] [--client-id 7]\n"
         "                 [--timeout 30] [--log ib_connect_smoke.log] [--confirm-last4 <last 4 digits, live only>]\n"
         "  Read-only P0 connection check (CON-04 + account summary + positions). Default port: paper 4002, live 4001 (IB Gateway).\n"
         "  Exit codes: 0 ok; 2 config / CON-04(1) rejected; 3 connect failed; 4 CON-04(2) mismatch; 5 timeout;\n"
         "              6 error code outside {2104, 2106, 2158}.\n";
}

Result<SmokeOptions> ParseSmokeArgs(const std::vector<std::string>& args) {
  SmokeOptions o;
  bool haveMode = false;
  bool haveAccount = false;
  bool havePort = false;
  for (std::size_t i = 0; i < args.size(); ++i) {
    const std::string& a = args[i];
    if (a == "--help" || a == "-h") return MakeError(ErrorCode::InvalidArgument, "help");
    if (i + 1 >= args.size()) return MakeError(ErrorCode::InvalidArgument, "missing value for " + a);
    const std::string& v = args[++i];
    if (a == "--mode") {
      const auto m = ParseRunMode(v);
      if (!m) return MakeError(ErrorCode::InvalidArgument, "--mode must be paper or live");
      if (m.value() == RunMode::Replay) return MakeError(ErrorCode::InvalidArgument, "--mode replay does not connect to a broker");
      o.connection.mode = m.value();
      haveMode = true;
    } else if (a == "--account") {
      o.connection.accountId = v;
      haveAccount = !v.empty();
    } else if (a == "--host") {
      if (v.empty()) return MakeError(ErrorCode::InvalidArgument, "--host is empty");
      o.connection.host = v;
    } else if (a == "--port") {
      if (!ParseInt(v, o.connection.port) || o.connection.port <= 0 || o.connection.port > 65535) {
        return MakeError(ErrorCode::InvalidArgument, "--port must be 1..65535");
      }
      havePort = true;
    } else if (a == "--client-id") {
      if (!ParseInt(v, o.connection.clientId) || o.connection.clientId < 0) {
        return MakeError(ErrorCode::InvalidArgument, "--client-id must be a non-negative integer");
      }
    } else if (a == "--timeout") {
      if (!ParseInt(v, o.timeoutSeconds) || o.timeoutSeconds < 1 || o.timeoutSeconds > 600) {
        return MakeError(ErrorCode::InvalidArgument, "--timeout must be 1..600 seconds");
      }
    } else if (a == "--log") {
      if (v.empty()) return MakeError(ErrorCode::InvalidArgument, "--log is empty");
      o.logPath = v;
    } else if (a == "--confirm-last4") {
      o.liveConfirmLast4 = v;
    } else {
      return MakeError(ErrorCode::InvalidArgument, "unknown argument " + a);
    }
  }
  if (!haveMode) return MakeError(ErrorCode::InvalidArgument, "--mode is required");
  if (!haveAccount) return MakeError(ErrorCode::InvalidArgument, "--account is required");
  if (!havePort) o.connection.port = o.connection.mode == RunMode::Paper ? 4002 : 4001;
  return o;
}

std::string MaskAccountsInText(std::string_view text) {
  std::string out;
  out.reserve(text.size());
  std::size_t i = 0;
  while (i < text.size()) {
    const bool boundary = i == 0 || !IsAlnum(text[i - 1]);
    std::size_t prefix = 0;
    if (boundary) {
      if (text.substr(i, 2) == "DU" || text.substr(i, 2) == "DF") {
        prefix = 2;
      } else if (text[i] == 'U' || text[i] == 'F') {
        prefix = 1;
      }
    }
    if (prefix > 0) {
      std::size_t j = i + prefix;
      while (j < text.size() && IsDigit(text[j])) ++j;
      const std::size_t digits = j - i - prefix;
      const bool endBoundary = j == text.size() || !IsAlnum(text[j]);
      if (digits >= 4 && endBoundary) {
        out += MaskAccountId(text.substr(i, j - i));
        i = j;
        continue;
      }
    }
    out += text[i];
    ++i;
  }
  return out;
}

std::string FormatUtcMillis(std::int64_t unixMillis) { return ToIso8601(TimestampUtc::FromMs(unixMillis)); }

// ============================================================================ SmokeSession
SmokeSession::SmokeSession(SmokeOptions options) : options_(std::move(options)) {}

void SmokeSession::FinishWith(SmokeStep& step, SmokeExit exit) {
  if (phase_ == SmokePhase::Finished) return;
  exit_ = exit;
  phase_ = SmokePhase::Finished;
  if (connected_) {
    // 取消已建立的订阅，然后断开（只读：没有任何下单 / 撤单类动作）
    if (summarySubscribed_) step.requests.push_back(SmokeRequest::CancelAccountSummary);
    if (positionsSubscribed_) step.requests.push_back(SmokeRequest::CancelPositions);
    summarySubscribed_ = false;
    positionsSubscribed_ = false;
    step.requests.push_back(SmokeRequest::Disconnect);
  }
  step.logLines.push_back("RESULT exit=" + std::to_string(static_cast<int>(exit)) + " (" + std::string(ToString(exit)) +
                          ") requestsSent=" + std::to_string(requestsSent_) + " summaryRows=" + std::to_string(summaryRows_) +
                          " positionRows=" + std::to_string(positionRows_));
}

SmokeStep SmokeSession::Fail(SmokeExit exit, std::string line) {
  SmokeStep step;
  if (phase_ == SmokePhase::Finished) {
    step.logLines.push_back("IGNORED (already finished): " + line);
    return step;
  }
  step.logLines.push_back(std::move(line));
  FinishWith(step, exit);
  return step;
}

SmokeStep SmokeSession::Begin() {
  SmokeStep step;
  if (phase_ != SmokePhase::NotStarted) {
    step.logLines.push_back("ORDER Begin called twice");
    return step;
  }
  const auto& c = options_.connection;
  step.logLines.push_back("CONFIG mode=" + std::string(ToString(c.mode)) + " account=" + MaskAccountId(c.accountId) + " host=" + c.host +
                          " port=" + std::to_string(c.port) + " clientId=" + std::to_string(c.clientId) +
                          " timeoutSeconds=" + std::to_string(options_.timeoutSeconds));
  if (auto s = CheckPreConnect(c); !s) {
    step.logLines.push_back("CON-04(1) REJECTED " + std::string(ts::ToString(s.code())) + ": " + MaskAccountsInText(s.error().message));
    FinishWith(step, SmokeExit::ConfigRejected);
    return step;
  }
  if (auto s = VerifyLiveConfirmation(c, options_.liveConfirmLast4 ? std::optional<std::string_view>(*options_.liveConfirmLast4)
                                                                     : std::nullopt);
      !s) {
    step.logLines.push_back("LIVE CONFIRMATION REJECTED " + std::string(ts::ToString(s.code())));
    FinishWith(step, SmokeExit::ConfigRejected);
    return step;
  }
  step.logLines.push_back("CON-04(1) OK");
  phase_ = SmokePhase::Connecting;
  return step;
}

SmokeStep SmokeSession::OnConnectFailed(std::string_view detail) {
  SmokeStep step;
  step.logLines.push_back("CONNECT FAILED " + MaskAccountsInText(detail));
  if (phase_ == SmokePhase::Finished && !(exit_ == SmokeExit::UnexpectedErrorCode && !handshakeDone_)) return step;
  // 握手未完成时，eConnect 期间的错误码（502 等）归入"连接失败"（退出码 3），覆盖先记下的 6
  exit_ = SmokeExit::ConnectFailed;
  phase_ = SmokePhase::Finished;
  connected_ = false;
  step.logLines.push_back("RESULT exit=3 (CONNECT_FAILED) requestsSent=" + std::to_string(requestsSent_));
  return step;
}

SmokeStep SmokeSession::OnConnected(int serverVersion, std::string_view twsConnectionTime) {
  SmokeStep step;
  if (phase_ != SmokePhase::Connecting) return Fail(SmokeExit::ConnectFailed, "ORDER connected in phase " + std::string(ToString(phase_)));
  connected_ = true;
  step.logLines.push_back("CONNECTED serverVersion=" + std::to_string(serverVersion) + " TwsConnectionTime=" + std::string(twsConnectionTime));
  return step;
}

SmokeStep SmokeSession::OnConnectAck() {
  SmokeStep step;
  step.logLines.push_back("CALLBACK connectAck");
  return step;
}

SmokeStep SmokeSession::OnManagedAccounts(std::string_view accountsList) {
  const auto accounts = SplitManagedAccounts(accountsList);
  std::string masked;
  for (const auto& a : accounts) masked += (masked.empty() ? "" : ",") + MaskAccountId(a);
  std::string line = "CALLBACK managedAccounts [" + masked + "]";
  if (phase_ != SmokePhase::Connecting || gotManagedAccounts_) {
    return Fail(SmokeExit::ConnectFailed, line + " ORDER unexpected in phase " + std::string(ToString(phase_)));
  }
  gotManagedAccounts_ = true;
  // CON-04②：收到 managedAccounts 后、发出任何请求之前
  if (auto s = CheckManagedAccounts(options_.connection, accounts); !s) {
    SmokeStep step;
    step.logLines.push_back(std::move(line));
    step.logLines.push_back("CON-04(2) MISMATCH " + std::string(ts::ToString(s.code())) + ": " + MaskAccountsInText(s.error().message) +
                            " requestsBeforeDisconnect=" + std::to_string(requestsSent_));
    FinishWith(step, SmokeExit::AccountMismatch);
    return step;
  }
  accountVerified_ = true;
  SmokeStep step = MaybeRequestSummary();
  step.logLines.insert(step.logLines.begin(), {std::move(line), "CON-04(2) OK"});
  return step;
}

SmokeStep SmokeSession::OnNextValidId(std::int64_t orderId) {
  std::string line = "CALLBACK nextValidId " + std::to_string(orderId);
  if (phase_ != SmokePhase::Connecting || gotNextValidId_) {
    // nextValidId 只在握手时出现一次（本程序不调用 reqIds）
    return Fail(SmokeExit::ConnectFailed, line + " ORDER unexpected in phase " + std::string(ToString(phase_)));
  }
  gotNextValidId_ = true;
  SmokeStep step = MaybeRequestSummary();
  step.logLines.insert(step.logLines.begin(), std::move(line));
  return step;
}

SmokeStep SmokeSession::MaybeRequestSummary() {
  SmokeStep step;
  if (!gotManagedAccounts_ || !gotNextValidId_ || !accountVerified_) return step;
  handshakeDone_ = true;
  phase_ = SmokePhase::WaitingSummary;
  summarySubscribed_ = true;
  ++requestsSent_;
  step.requests.push_back(SmokeRequest::RequestAccountSummary);
  step.logLines.push_back("REQUEST reqAccountSummary reqId=" + std::to_string(kAccountSummaryReqId) + " group=All tags=" +
                          std::string(kAccountSummaryTags));
  return step;
}

SmokeStep SmokeSession::OnAccountSummary(int reqId, std::string_view account, std::string_view tag, std::string_view value,
                                         std::string_view currency) {
  std::string line = "CALLBACK accountSummary reqId=" + std::to_string(reqId) + " account=" + MaskAccountId(account) + " tag=" +
                     std::string(tag) + " value=" + std::string(value) + " currency=" + std::string(currency);
  if (phase_ != SmokePhase::WaitingSummary || reqId != kAccountSummaryReqId) {
    return Fail(SmokeExit::ConnectFailed, line + " ORDER unexpected in phase " + std::string(ToString(phase_)));
  }
  ++summaryRows_;
  SmokeStep step;
  step.logLines.push_back(std::move(line));
  return step;
}

SmokeStep SmokeSession::OnAccountSummaryEnd(int reqId) {
  std::string line = "CALLBACK accountSummaryEnd reqId=" + std::to_string(reqId);
  if (phase_ != SmokePhase::WaitingSummary || reqId != kAccountSummaryReqId) {
    return Fail(SmokeExit::ConnectFailed, line + " ORDER unexpected in phase " + std::string(ToString(phase_)));
  }
  SmokeStep step;
  step.logLines.push_back(std::move(line));
  phase_ = SmokePhase::WaitingPositions;
  positionsSubscribed_ = true;
  ++requestsSent_;
  step.requests.push_back(SmokeRequest::RequestPositions);
  step.logLines.push_back("REQUEST reqPositions");
  return step;
}

SmokeStep SmokeSession::OnPosition(std::string_view account, std::string_view symbol, std::string_view secType, std::int64_t conId,
                                   std::string_view position, double avgCost) {
  std::string line = "CALLBACK position account=" + MaskAccountId(account) + " symbol=" + std::string(symbol) + " secType=" +
                     std::string(secType) + " conId=" + std::to_string(conId) + " position=" + std::string(position) +
                     " avgCost=" + std::to_string(avgCost);
  if (phase_ != SmokePhase::WaitingPositions) {
    return Fail(SmokeExit::ConnectFailed, line + " ORDER unexpected in phase " + std::string(ToString(phase_)));
  }
  ++positionRows_;
  SmokeStep step;
  step.logLines.push_back(std::move(line));
  return step;
}

SmokeStep SmokeSession::OnPositionEnd() {
  std::string line = "CALLBACK positionEnd";
  if (phase_ != SmokePhase::WaitingPositions) {
    return Fail(SmokeExit::ConnectFailed, line + " ORDER unexpected in phase " + std::string(ToString(phase_)));
  }
  SmokeStep step;
  step.logLines.push_back(std::move(line));
  // 成功：取消订阅 → 断开。期间若出现过白名单外的错误码，已在 OnError 中结束为 6，不会走到这里。
  FinishWith(step, SmokeExit::Ok);
  return step;
}

SmokeStep SmokeSession::OnError(std::int64_t id, int code, std::string_view message) {
  std::string line = "CALLBACK error id=" + std::to_string(id) + " code=" + std::to_string(code) + " msg=" + MaskAccountsInText(message);
  if (IsAllowedErrorCode(code)) {
    SmokeStep step;
    step.logLines.push_back(line + " (allowed)");
    return step;
  }
  unexpectedCodes_.push_back(code);
  return Fail(SmokeExit::UnexpectedErrorCode, line + " (NOT in allow-list 2104/2106/2158)");
}

SmokeStep SmokeSession::OnConnectionClosed() {
  std::string line = "CALLBACK connectionClosed";
  if (phase_ == SmokePhase::Finished) {
    SmokeStep step;
    step.logLines.push_back(std::move(line));
    connected_ = false;
    return step;
  }
  connected_ = false;  // 对方已断开：不再发取消 / 断开请求
  summarySubscribed_ = false;
  positionsSubscribed_ = false;
  return Fail(SmokeExit::ConnectFailed, line + " before completion (phase " + std::string(ToString(phase_)) + ")");
}

SmokeStep SmokeSession::OnTimeout() {
  return Fail(SmokeExit::Timeout, "TIMEOUT after " + std::to_string(options_.timeoutSeconds) + "s in phase " + std::string(ToString(phase_)) +
                                      " (managedAccounts=" + (gotManagedAccounts_ ? "yes" : "no") +
                                      " nextValidId=" + (gotNextValidId_ ? "yes" : "no") + ")");
}

}  // namespace ts::smoke
