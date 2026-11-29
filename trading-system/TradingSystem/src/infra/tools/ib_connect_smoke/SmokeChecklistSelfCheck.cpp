// SmokeChecklistSelfCheck.cpp —— 用模拟的 TWS 回调序列自检 SmokeChecklist（Linux 默认构建，ctest 标签 tool）。
//
// 这是工具自身的自检程序，不是 TradingTests 的一部分（tests/ 由 Agent4 维护）；它证明 ib_connect_smoke 中与 TWS 无关的
// 参数解析、CON-04①②、回调顺序、错误码白名单、脱敏与退出码在本环境可编译、可运行。真实 IB Gateway 上的运行见
// docs/ib-connect-smoke.md（W3，孟军执行）。只用标准库，不依赖 GoogleTest。退出码：0 = 全部通过；1 = 有失败。
#include <cstdio>
#include <string>
#include <vector>

#include "SmokeChecklist.h"

using namespace ts;
using namespace ts::smoke;

namespace {

int g_failures = 0;
int g_checks = 0;

void Check(bool ok, const std::string& what) {
  ++g_checks;
  if (!ok) {
    ++g_failures;
    std::printf("FAIL %s\n", what.c_str());
  }
}

SmokeOptions Paper(std::string account = "DU0001234") {
  SmokeOptions o;
  o.connection.mode = RunMode::Paper;
  o.connection.accountId = std::move(account);
  o.connection.port = 4002;
  return o;
}

bool Has(const SmokeStep& s, SmokeRequest r) {
  for (auto x : s.requests) {
    if (x == r) return true;
  }
  return false;
}

bool LogsContain(const std::vector<std::string>& lines, const std::string& needle) {
  for (const auto& l : lines) {
    if (l.find(needle) != std::string::npos) return true;
  }
  return false;
}

/// 收集全部日志行
struct Recorder {
  std::vector<std::string> lines;
  std::vector<SmokeRequest> requests;
  SmokeStep Take(SmokeStep s) {
    lines.insert(lines.end(), s.logLines.begin(), s.logLines.end());
    requests.insert(requests.end(), s.requests.begin(), s.requests.end());
    return s;
  }
};

void HappyPath() {
  SmokeSession s(Paper());
  Recorder r;
  r.Take(s.Begin());
  Check(s.Phase() == SmokePhase::Connecting, "happy: Begin -> Connecting");
  r.Take(s.OnError(-1, 2104, "Market data farm connection is OK:usfarm"));
  r.Take(s.OnConnected(200, "20261129 10:00:00 EST"));
  r.Take(s.OnConnectAck());
  r.Take(s.OnError(-1, 2106, "HMDS data farm connection is OK:ushmds"));
  auto step = r.Take(s.OnNextValidId(1));
  Check(step.requests.empty(), "happy: no request before managedAccounts");
  Check(s.RequestsSent() == 0, "happy: 0 requests before CON-04(2)");
  step = r.Take(s.OnManagedAccounts("DU0001234"));
  Check(Has(step, SmokeRequest::RequestAccountSummary), "happy: CON-04(2) ok -> reqAccountSummary");
  Check(s.AccountVerified(), "happy: account verified");
  r.Take(s.OnAccountSummary(kAccountSummaryReqId, "DU0001234", "NetLiquidation", "100000.00", "USD"));
  r.Take(s.OnAccountSummary(kAccountSummaryReqId, "DU0001234", "TotalCashValue", "100000.00", "USD"));
  r.Take(s.OnAccountSummary(kAccountSummaryReqId, "DU0001234", "AvailableFunds", "100000.00", "USD"));
  step = r.Take(s.OnAccountSummaryEnd(kAccountSummaryReqId));
  Check(Has(step, SmokeRequest::RequestPositions), "happy: summaryEnd -> reqPositions");
  r.Take(s.OnError(-1, 2158, "Sec-def data farm connection is OK:secdefnj"));
  r.Take(s.OnPosition("DU0001234", "SPY", "STK", 756733, "10", 500.0));
  step = r.Take(s.OnPositionEnd());
  Check(s.Finished() && s.Exit() == SmokeExit::Ok, "happy: exit 0");
  Check(step.requests.size() == 3 && step.requests[0] == SmokeRequest::CancelAccountSummary &&
            step.requests[1] == SmokeRequest::CancelPositions && step.requests[2] == SmokeRequest::Disconnect,
        "happy: cancel summary, cancel positions, disconnect");
  Check(s.RequestsSent() == 2, "happy: exactly 2 requests");
  r.Take(s.OnConnectionClosed());
  Check(s.Exit() == SmokeExit::Ok, "happy: connectionClosed after finish keeps exit 0");
  Check(!LogsContain(r.lines, "DU0001234"), "happy: account id never logged in clear");
  Check(LogsContain(r.lines, "****1234"), "happy: masked account logged");
  Check(LogsContain(r.lines, "serverVersion=200"), "happy: server version logged");
}

void ManagedAccountsFirstThenNextValidId() {
  SmokeSession s(Paper());
  (void)s.Begin();
  (void)s.OnConnected(200, "t");
  auto step = s.OnManagedAccounts("DU0009999,DU0001234");
  Check(step.requests.empty(), "order: managedAccounts first waits for nextValidId");
  step = s.OnNextValidId(5);
  Check(Has(step, SmokeRequest::RequestAccountSummary), "order: nextValidId after managedAccounts -> reqAccountSummary");
}

void Con04PreConnectRejected() {
  SmokeOptions o = Paper("U0001234");  // Paper 账户须 DU 开头
  SmokeSession s(o);
  auto step = s.Begin();
  Check(s.Finished() && s.Exit() == SmokeExit::ConfigRejected, "CON-04(1): paper + U... -> exit 2");
  Check(step.requests.empty(), "CON-04(1): no disconnect request when never connected");

  SmokeOptions p = Paper();
  p.connection.port = 4001;  // Gateway Live 端口
  SmokeSession s2(p);
  (void)s2.Begin();
  Check(s2.Exit() == SmokeExit::ConfigRejected, "CON-04(1): paper on port 4001 -> exit 2");

  SmokeOptions live;
  live.connection.mode = RunMode::Live;
  live.connection.accountId = "U0001234";
  live.connection.port = 4001;
  SmokeSession s3(live);
  (void)s3.Begin();
  Check(s3.Exit() == SmokeExit::ConfigRejected, "live without --confirm-last4 -> exit 2");
  live.liveConfirmLast4 = "1234";
  SmokeSession s4(live);
  (void)s4.Begin();
  Check(s4.Phase() == SmokePhase::Connecting, "live with correct last4 -> Connecting");
}

void Con04ManagedAccountsMismatch() {
  // 反向检查（docs/ib-connect-smoke.md）：账户号改错 1 位 → 退出码 4、断开前请求数 0
  SmokeSession s(Paper("DU0001235"));
  (void)s.Begin();
  (void)s.OnConnected(200, "t");
  (void)s.OnNextValidId(1);
  auto step = s.OnManagedAccounts("DU0001234");
  Check(s.Finished() && s.Exit() == SmokeExit::AccountMismatch, "CON-04(2): wrong digit -> exit 4");
  Check(s.RequestsSent() == 0, "CON-04(2): 0 requests before disconnect");
  Check(step.requests.size() == 1 && step.requests[0] == SmokeRequest::Disconnect, "CON-04(2): only Disconnect");
  Check(LogsContain(step.logLines, "requestsBeforeDisconnect=0"), "CON-04(2): log states 0 requests");
}

void UnexpectedErrorCode() {
  SmokeSession s(Paper());
  (void)s.Begin();
  (void)s.OnConnected(200, "t");
  (void)s.OnNextValidId(1);
  (void)s.OnManagedAccounts("DU0001234");
  auto step = s.OnError(-1, 2110, "Connectivity between TWS and server is broken");
  Check(s.Exit() == SmokeExit::UnexpectedErrorCode, "error 2110 -> exit 6");
  Check(Has(step, SmokeRequest::CancelAccountSummary) && Has(step, SmokeRequest::Disconnect), "error 2110: cancel + disconnect");
  Check(s.UnexpectedCodes().size() == 1 && s.UnexpectedCodes()[0] == 2110, "error 2110 recorded");
}

void ConnectFailed() {
  SmokeSession s(Paper());
  (void)s.Begin();
  (void)s.OnError(-1, 502, "Couldn't connect to TWS.");  // eConnect 期间同步回调
  auto step = s.OnConnectFailed("eConnect returned false");
  Check(s.Exit() == SmokeExit::ConnectFailed, "502 during eConnect then failure -> exit 3 (not 6)");
  Check(step.requests.empty(), "connect failed: no requests");

  SmokeSession s2(Paper());
  (void)s2.Begin();
  (void)s2.OnConnected(200, "t");
  (void)s2.OnConnectionClosed();
  Check(s2.Exit() == SmokeExit::ConnectFailed, "connectionClosed during handshake -> exit 3");
}

void Timeout() {
  SmokeSession s(Paper());
  (void)s.Begin();
  (void)s.OnConnected(200, "t");
  (void)s.OnManagedAccounts("DU0001234");
  auto step = s.OnTimeout();
  Check(s.Exit() == SmokeExit::Timeout, "no nextValidId -> exit 5");
  Check(step.requests.size() == 1 && step.requests[0] == SmokeRequest::Disconnect, "timeout: disconnect only");
  Check(LogsContain(step.logLines, "nextValidId=no"), "timeout: log says what is missing");
}

void OutOfOrder() {
  SmokeSession s(Paper());
  (void)s.Begin();
  (void)s.OnConnected(200, "t");
  (void)s.OnPositionEnd();
  Check(s.Exit() == SmokeExit::ConnectFailed, "positionEnd before reqPositions -> exit 3");

  SmokeSession s2(Paper());
  (void)s2.Begin();
  (void)s2.OnConnected(200, "t");
  (void)s2.OnNextValidId(1);
  (void)s2.OnManagedAccounts("DU0001234");
  (void)s2.OnAccountSummary(1, "DU0001234", "NetLiquidation", "1", "USD");  // 错误的 reqId
  Check(s2.Exit() == SmokeExit::ConnectFailed, "accountSummary with unknown reqId -> exit 3");
}

void Args() {
  auto a = ParseSmokeArgs({"--mode", "paper", "--account", "DU0001234"});
  Check(a.ok() && a.value().connection.port == 4002 && a.value().connection.clientId == 7 && a.value().timeoutSeconds == 30,
        "args: defaults paper port 4002, clientId 7, timeout 30");
  auto b = ParseSmokeArgs({"--mode", "live", "--account", "U0001234", "--confirm-last4", "1234", "--port", "7496", "--timeout", "45"});
  Check(b.ok() && b.value().connection.port == 7496 && b.value().timeoutSeconds == 45 && b.value().liveConfirmLast4 == "1234", "args: live");
  Check(!ParseSmokeArgs({"--mode", "replay", "--account", "DU0001234"}).ok(), "args: replay rejected");
  Check(!ParseSmokeArgs({"--account", "DU0001234"}).ok(), "args: mode required");
  Check(!ParseSmokeArgs({"--mode", "paper"}).ok(), "args: account required");
  Check(!ParseSmokeArgs({"--mode", "paper", "--account", "DU0001234", "--port", "70000"}).ok(), "args: port range");
  Check(!ParseSmokeArgs({"--mode", "paper", "--account", "DU0001234", "--timeout", "0"}).ok(), "args: timeout range");
  Check(!ParseSmokeArgs({"--mode", "paper", "--account", "DU0001234", "--bogus", "1"}).ok(), "args: unknown arg");
  Check(!ParseSmokeArgs({"--mode", "paper", "--account"}).ok(), "args: missing value");
  auto h = ParseSmokeArgs({"--help"});
  Check(!h.ok() && h.error().message == "help", "args: --help");
}

void Masking() {
  Check(MaskAccountsInText("account DU0001234 and U7654321.") == "account ****1234 and ****4321.", "mask: DU and U");
  Check(MaskAccountsInText("farm usfarm.nj ok") == "farm usfarm.nj ok", "mask: no false positive in words");
  Check(MaskAccountsInText("USD 100") == "USD 100", "mask: USD untouched");
  Check(MaskAccountsInText("code U12 short") == "code U12 short", "mask: < 4 digits untouched");
  Check(MaskAccountsInText("F0001234,DF0005678") == "****1234,****5678", "mask: F / DF");
}

void Whitelist() {
  Check(IsAllowedErrorCode(2104) && IsAllowedErrorCode(2106) && IsAllowedErrorCode(2158), "allow-list contains 2104/2106/2158");
  Check(!IsAllowedErrorCode(2107) && !IsAllowedErrorCode(2108) && !IsAllowedErrorCode(502) && !IsAllowedErrorCode(1100),
        "allow-list excludes others");
  Check(FormatUtcMillis(0) == "1970-01-01T00:00:00.000Z", "timestamp format");
}

}  // namespace

int main() {
  HappyPath();
  ManagedAccountsFirstThenNextValidId();
  Con04PreConnectRejected();
  Con04ManagedAccountsMismatch();
  UnexpectedErrorCode();
  ConnectFailed();
  Timeout();
  OutOfOrder();
  Args();
  Masking();
  Whitelist();
  std::printf("SmokeChecklistSelfCheck: %d checks, %d failed\n", g_checks, g_failures);
  return g_failures == 0 ? 0 : 1;
}
