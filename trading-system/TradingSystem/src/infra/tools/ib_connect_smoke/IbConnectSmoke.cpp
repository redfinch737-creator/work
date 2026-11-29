// IbConnectSmoke.cpp —— P0 退出标准③ 最小连接程序的 TWS API 部分（07 §4.1、A3-05、D-08）。
//
// ****************************************************************************************************************
// **本环境未编译、未运行**（云端 Linux 无 TWS API 源码、无 IB Gateway）。只在 CMake 选项 TS_BUILD_IB_SMOKE=ON 且给出
// TS_TWSAPI_DIR 时构建；构建与运行步骤见 docs/ib-connect-smoke.md。首次在 Windows 上编译若因 TWS API 版本差异报错
// （例如 EWrapper::error 的参数表），按文档"已知需核对的接口"一节处理；所有回调都标了 override，签名不符会在编译期报错，
// 不会静默变成"没有被调用的重载"。
// ****************************************************************************************************************
//
// 流程（由 SmokeSession 决定，本文件只做 TWS 调用与日志 I/O）：
//   CON-04① → eConnect → 等待 managedAccounts 与 nextValidId（超时默认 30 秒）→ CON-04②（不符：立即断开，断开前请求数 = 0）
//   → reqAccountSummary（NetLiquidation、TotalCashValue、AvailableFunds）→ accountSummaryEnd → reqPositions → positionEnd
//   → cancelAccountSummary / cancelPositions → eDisconnect。
// 只读（CON-08）：本程序只调用连接、读账户摘要、读持仓、取消这两个订阅与断开；scripts/static_checks.py forbidden-calls
//   检查本目录不出现任何下单 / 撤单 / 行权类 TWS 调用。
// EWrapper 用官方 DefaultEWrapper，只重写需要的回调。
#include <chrono>
#include <cstdio>
#include <ctime>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

#include "SmokeChecklist.h"

// TWS API 官方 C++ 客户端（third_party/twsapi 原样放置；由 CMake 以 SYSTEM 方式加入包含路径）
#include "Contract.h"
#include "Decimal.h"
#include "DefaultEWrapper.h"
#include "EClientSocket.h"
#include "EReader.h"
#include "EReaderOSSignal.h"

#ifndef TS_TWSAPI_VERSION
#define TS_TWSAPI_VERSION "unknown"
#endif

namespace {

using ts::smoke::SmokeExit;
using ts::smoke::SmokeRequest;
using ts::smoke::SmokeSession;
using ts::smoke::SmokeStep;

std::int64_t NowUnixMillis() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}

class SmokeLog {
 public:
  explicit SmokeLog(const std::string& path) : file_(path, std::ios::out | std::ios::trunc) {}
  [[nodiscard]] bool ok() const { return file_.good(); }
  void Line(const std::string& text) {
    const std::string line = ts::smoke::FormatUtcMillis(NowUnixMillis()) + " " + text;
    file_ << line << '\n';
    file_.flush();
    std::cout << line << '\n';
  }

 private:
  std::ofstream file_;
};

class SmokeClient final : public DefaultEWrapper {
 public:
  SmokeClient(SmokeSession& session, SmokeLog& log)
      : session_(session), log_(log), signal_(2000), client_(this, &signal_) {}

  /// @return 进程退出码
  int Run() {
    log_.Line("START ib_connect_smoke TWS API client version " TS_TWSAPI_VERSION " (P0 exit criterion 3, read-only)");
    Apply(session_.Begin());
    if (session_.Finished()) return static_cast<int>(session_.Exit());

    const auto& c = session_.Options().connection;
    const bool connected = client_.eConnect(c.host.c_str(), c.port, c.clientId, false);
    if (!connected || !client_.isConnected()) {
      Apply(session_.OnConnectFailed("eConnect returned false"));
      return static_cast<int>(session_.Exit());
    }
    Apply(session_.OnConnected(client_.serverVersion(), client_.TwsConnectionTime()));

    reader_ = std::make_unique<EReader>(&client_, &signal_);
    reader_->start();

    auto phase = session_.Phase();
    auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(session_.Options().timeoutSeconds);
    while (!session_.Finished()) {
      signal_.waitForSignal();  // 最长 2 秒（EReaderOSSignal 构造参数）
      reader_->processMsgs();
      if (session_.Finished()) break;
      if (session_.Phase() != phase) {  // 进入新的等待阶段：重新计时
        phase = session_.Phase();
        deadline = std::chrono::steady_clock::now() + std::chrono::seconds(session_.Options().timeoutSeconds);
      }
      if (std::chrono::steady_clock::now() >= deadline) Apply(session_.OnTimeout());
      if (!client_.isConnected() && !session_.Finished()) Apply(session_.OnConnectionClosed());
    }
    if (client_.isConnected()) client_.eDisconnect();
    return static_cast<int>(session_.Exit());
  }

  // ------------------------------------------------------------------ EWrapper 回调（只重写需要的）
  void connectAck() override { Apply(session_.OnConnectAck()); }
  void managedAccounts(const std::string& accountsList) override { Apply(session_.OnManagedAccounts(accountsList)); }
  void nextValidId(OrderId orderId) override { Apply(session_.OnNextValidId(static_cast<std::int64_t>(orderId))); }
  void accountSummary(int reqId, const std::string& account, const std::string& tag, const std::string& value,
                      const std::string& currency) override {
    Apply(session_.OnAccountSummary(reqId, account, tag, value, currency));
  }
  void accountSummaryEnd(int reqId) override { Apply(session_.OnAccountSummaryEnd(reqId)); }
  void position(const std::string& account, const Contract& contract, Decimal position, double avgCost) override {
    Apply(session_.OnPosition(account, contract.symbol, contract.secType, static_cast<std::int64_t>(contract.conId),
                              DecimalFunctions::decimalToString(position), avgCost));
  }
  void positionEnd() override { Apply(session_.OnPositionEnd()); }
  // TWS API 10.33 起 error 回调带 errorTime（见 docs/ib-connect-smoke.md "已知需核对的接口"）
  void error(int id, time_t errorTime, int errorCode, const std::string& errorString,
             const std::string& advancedOrderRejectJson) override {
    (void)errorTime;
    (void)advancedOrderRejectJson;
    Apply(session_.OnError(id, errorCode, errorString));
  }
  void connectionClosed() override { Apply(session_.OnConnectionClosed()); }

 private:
  void Apply(const SmokeStep& step) {
    for (const auto& line : step.logLines) log_.Line(line);
    for (const SmokeRequest r : step.requests) {
      log_.Line("ACTION " + std::string(ts::smoke::ToString(r)));
      switch (r) {
        case SmokeRequest::RequestAccountSummary:
          client_.reqAccountSummary(ts::smoke::kAccountSummaryReqId, "All", std::string(ts::smoke::kAccountSummaryTags));
          break;
        case SmokeRequest::RequestPositions:
          client_.reqPositions();
          break;
        case SmokeRequest::CancelAccountSummary:
          client_.cancelAccountSummary(ts::smoke::kAccountSummaryReqId);
          break;
        case SmokeRequest::CancelPositions:
          client_.cancelPositions();
          break;
        case SmokeRequest::Disconnect:
          client_.eDisconnect();
          break;
      }
    }
  }

  SmokeSession& session_;
  SmokeLog& log_;
  EReaderOSSignal signal_;
  EClientSocket client_;
  std::unique_ptr<EReader> reader_;
};

}  // namespace

int main(int argc, char** argv) {
  std::vector<std::string> args(argv + 1, argv + argc);
  auto options = ts::smoke::ParseSmokeArgs(args);
  if (!options) {
    if (options.error().message != "help") std::cerr << "ib_connect_smoke: " << options.error().message << "\n";
    std::cerr << ts::smoke::SmokeUsage();
    return options.error().message == "help" ? 0 : static_cast<int>(SmokeExit::ConfigRejected);
  }
  SmokeLog log(options.value().logPath);
  if (!log.ok()) {
    std::cerr << "ib_connect_smoke: cannot open log file " << options.value().logPath << "\n";
    return static_cast<int>(SmokeExit::ConfigRejected);
  }
  SmokeSession session(std::move(options).value());
  SmokeClient client(session, log);
  const int rc = client.Run();
  log.Line("EXIT " + std::to_string(rc));
  return rc;
}
