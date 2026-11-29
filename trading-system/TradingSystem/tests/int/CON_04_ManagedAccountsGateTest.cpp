/// @file CON_04_ManagedAccountsGateTest.cpp
/// @brief CON-04.AC2（集成）：Fake 券商返回不匹配账户号时，断开前发出的请求数 = 0（TD-IB-27 + TD-CFG-01/paper-ok）；
///        AccountVerifiedBroker 在 managedAccounts 校验通过前拦截一切请求。

#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "FakeBroker.h"
#include "FakeClock.h"
#include "FakeMiscPorts.h"
#include "FakeNotifier.h"
#include "TdIbScript.h"
#include "TestData.h"
#include "TestHelpers.h"
#include "Trace.h"
#include "app/BrokerGuards.h"
#include "domain/config/ConfigCodec.h"

using namespace ts;
using namespace ts::testing;

namespace {

/// 记录外层收到的回调。
class RecordingListener final : public IBrokerListener {
 public:
  void OnConnected() override { calls.push_back("connectAck"); }
  void OnConnectionClosed() override { calls.push_back("connectionClosed"); }
  void OnNextValidId(OrderId id) override { calls.push_back("nextValidId:" + std::to_string(id)); }
  void OnManagedAccounts(const std::vector<std::string>& a) override { calls.push_back("managedAccounts:" + std::to_string(a.size())); }
  void OnOrderStatus(const BrokerOrderStatus&) override { calls.push_back("orderStatus"); }
  void OnOpenOrder(const BrokerOpenOrder&) override { calls.push_back("openOrder"); }
  void OnOpenOrderEnd() override { calls.push_back("openOrderEnd"); }
  void OnExecution(const ExecutionReport&) override { calls.push_back("execDetails"); }
  void OnExecutionsEnd(std::int64_t) override { calls.push_back("execDetailsEnd"); }
  void OnCommission(const CommissionReport&) override { calls.push_back("commissionReport"); }
  void OnPosition(const BrokerPosition&) override { calls.push_back("position"); }
  void OnPositionEnd() override { calls.push_back("positionEnd"); }
  void OnError(const BrokerError& e) override { calls.push_back("error:" + std::to_string(e.code)); }
  void OnCurrentTime(TimestampUtc) override { calls.push_back("currentTime"); }
  std::vector<std::string> calls;
};

struct GateFixture {
  fakes::FakeClock clock{Utc(2026, 3, 9, 13, 0)};
  fakes::FakeBroker fake{clock};
  fakes::FakeNotifier notifier;
  fakes::FakeAppEventSink events;
  RecordingListener outer;
  std::unique_ptr<app::AccountVerifiedBroker> gate;

  explicit GateFixture(const AccountConnectionConfig& expected) {
    gate = std::make_unique<app::AccountVerifiedBroker>(fake, expected, notifier, events);
    gate->SetListener(&outer);
  }
};

AccountConnectionConfig PaperOk() {
  AccountConnectionConfig c;
  c.mode = RunMode::Paper;
  c.accountId = "DU0000001";
  c.port = 7497;
  return c;
}

}  // namespace

TEST(Int_CON_04, T01_ManagedAccountsMismatchDisconnectsWithZeroRequests) {
  Trace({.req = "CON-04", .ac = "CON-04.AC2", .dataset = "TD-IB-27,TD-CFG-01", .type = 'I'});
  // 配置取自 TD-CFG-01/paper-ok（ParseConfig），回调序列取自 TD-IB-27
  const auto cfgText = ReadTestDataFile("TD-CFG-01/paper-ok.tscfg");
  ASSERT_TRUE(cfgText.ok());
  const auto cfg = ParseConfig(cfgText.value());
  ASSERT_TRUE(cfg.ok()) << cfg.error().message;
  AccountConnectionConfig expected = cfg.value().connection;
  expected.mode = cfg.value().mode;
  const auto jsonl = ReadTestDataFile("TD-IB/TD-IB-27-managed-accounts-mismatch.jsonl");
  const auto meta = ReadTestDataFile("TD-IB/TD-IB-27-managed-accounts-mismatch.meta.json");
  ASSERT_TRUE(jsonl.ok() && meta.ok());
  const auto script = fakes::ParseTdIbScript(jsonl.value(), meta.value());
  ASSERT_TRUE(script.ok()) << script.error().message;
  const auto& fin = script.value().meta.expectedFinalState;

  GateFixture f(expected);
  ASSERT_TRUE(f.fake.LoadScript(script.value()).ok());
  ASSERT_TRUE(f.gate->Connect(BrokerConnectParams{expected.host, expected.port, expected.clientId}).ok());
  ASSERT_TRUE(f.fake.StartScript().ok());
  // 应用在收到 connectAck 后、managedAccounts 前试图请求：必须被拦截且不到达内层
  ASSERT_TRUE(f.clock.AdvanceBy(Duration{1}).ok());
  EXPECT_EQ(f.gate->RequestPositions().code(), ErrorCode::AccountNotVerified);
  EXPECT_EQ(f.gate->RequestOpenOrders().code(), ErrorCode::AccountNotVerified);
  ASSERT_TRUE(f.clock.AdvanceBy(Duration{10}).ok());

  EXPECT_FALSE(f.gate->AccountVerified());
  EXPECT_EQ(f.gate->IsConnected(), fin.at("connected").get<bool>());
  EXPECT_FALSE(f.fake.IsConnected());
  EXPECT_EQ(f.fake.NonConnectionRequestCount(), fin.at("nonConnectionRequestsBeforeDisconnect").get<std::size_t>());
  EXPECT_EQ(f.fake.CountRequests(fakes::BrokerRequestKind::Disconnect), 1u);
  EXPECT_EQ(f.events.Count(app::AppEventKind::AccountModeMismatch), fin.at("appEvents").at("AccountModeMismatch").get<std::size_t>());
  EXPECT_EQ(f.notifier.Count(NotificationKind::AccountModeMismatch),
            fin.at("notifications").at("AccountModeMismatch").get<std::size_t>());
}

TEST(Int_CON_04, T02_MatchingAccountUnlocksRequests) {
  Trace({.req = "CON-04", .ac = "CON-04.AC2", .type = 'I'});
  GateFixture f(PaperOk());
  f.fake.SetHandshake(1001, {"DU0000001"});
  ASSERT_TRUE(f.gate->Connect(BrokerConnectParams{}).ok());
  ASSERT_TRUE(f.clock.AdvanceBy(Duration{0}).ok());
  EXPECT_TRUE(f.gate->AccountVerified());
  EXPECT_TRUE(f.gate->RequestPositions().ok());
  EXPECT_EQ(f.fake.CountRequests(fakes::BrokerRequestKind::RequestPositions), 1u);
  EXPECT_EQ(f.events.Count(app::AppEventKind::AccountModeMismatch), 0u);
  // 回调转发给外层
  const std::vector<std::string> expectedCalls = {"connectAck", "nextValidId:1001", "managedAccounts:1"};
  EXPECT_EQ(f.outer.calls, expectedCalls);
}

TEST(Int_CON_04, T03_NoRequestsReachBrokerBeforeManagedAccounts) {
  Trace({.req = "CON-04", .ac = "CON-04.AC2", .type = 'I'});
  GateFixture f(PaperOk());
  f.fake.SetAutoHandshake(false);
  ASSERT_TRUE(f.gate->Connect(BrokerConnectParams{}).ok());
  f.fake.EmitConnected();
  f.fake.EmitNextValidId(1001);
  EXPECT_EQ(f.gate->RequestOpenOrders().code(), ErrorCode::AccountNotVerified);
  EXPECT_EQ(f.gate->RequestExecutions(1, ExecutionFilter{}).code(), ErrorCode::AccountNotVerified);
  EXPECT_EQ(f.gate->RequestPositions().code(), ErrorCode::AccountNotVerified);
  EXPECT_EQ(f.gate->RequestCurrentTime().code(), ErrorCode::AccountNotVerified);
  EXPECT_EQ(f.gate->PlaceOrder(OrderRequest{}).code(), ErrorCode::AccountNotVerified);
  EXPECT_EQ(f.gate->CancelOrder(1).code(), ErrorCode::AccountNotVerified);
  EXPECT_EQ(f.fake.NonConnectionRequestCount(), 0u);
}

TEST(Int_CON_04, T04_CallbacksAfterMismatchAreNotForwarded) {
  Trace({.req = "CON-04", .ac = "CON-04.AC2", .type = 'I'});
  GateFixture f(PaperOk());
  f.fake.SetAutoHandshake(false);
  ASSERT_TRUE(f.gate->Connect(BrokerConnectParams{}).ok());
  f.fake.EmitConnected();
  f.fake.EmitManagedAccounts({"U0000009"});
  const auto before = f.outer.calls.size();
  f.fake.EmitOrderStatus(BrokerOrderStatus{});
  f.fake.EmitPosition(BrokerPosition{});
  EXPECT_EQ(f.outer.calls.size(), before) << "校验失败后不转发后续回调";
  EXPECT_FALSE(f.gate->AccountVerified());
}

TEST(Int_CON_04, T05_ReconnectResetsVerification) {
  Trace({.req = "CON-04", .ac = "CON-04.AC2", .type = 'I'});
  GateFixture f(PaperOk());
  f.fake.SetAutoHandshake(false);
  ASSERT_TRUE(f.gate->Connect(BrokerConnectParams{}).ok());
  f.fake.EmitConnected();
  f.fake.EmitManagedAccounts({"DU0000001"});
  ASSERT_TRUE(f.gate->AccountVerified());
  f.gate->Disconnect();
  ASSERT_TRUE(f.gate->Connect(BrokerConnectParams{}).ok());
  EXPECT_FALSE(f.gate->AccountVerified()) << "每次 Connect 后重置";
  EXPECT_EQ(f.gate->RequestPositions().code(), ErrorCode::AccountNotVerified);
}
