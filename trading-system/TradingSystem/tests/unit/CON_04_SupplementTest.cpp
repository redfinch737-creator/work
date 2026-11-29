/// @file CON_04_SupplementTest.cpp
/// @brief P0 实现阶段补充（TST-01①）：AccountVerifiedBroker 校验通过后对全部请求与回调原样转发、断线后重新拦截；
///        校验失败后回调一律不转发；OrderEntryGuardBroker 对非下单接口原样转发（CON-08）；运行模式英文名。

#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "EnumNames.h"
#include "FakeMiscPorts.h"
#include "FakeNotifier.h"
#include "TestHelpers.h"
#include "Trace.h"
#include "app/BrokerGuards.h"

using namespace ts;
using namespace ts::testing;

namespace {

/// 记录调用的最小券商桩：只记录方法名，回调由测试直接经 listener 注入。
class RecordingBroker final : public IBroker {
 public:
  void SetListener(IBrokerListener* l) override {
    listener = l;
    calls.push_back("SetListener");
  }
  Status Connect(const BrokerConnectParams&) override { return Rec("Connect"); }
  void Disconnect() override { calls.push_back("Disconnect"); }
  [[nodiscard]] bool IsConnected() const override { return true; }
  Status PlaceOrder(const OrderRequest&) override { return Rec("PlaceOrder"); }
  Status ModifyOrder(const OrderRequest&) override { return Rec("ModifyOrder"); }
  Status CancelOrder(OrderId) override { return Rec("CancelOrder"); }
  Status RequestOpenOrders() override { return Rec("RequestOpenOrders"); }
  Status RequestExecutions(std::int64_t, const ExecutionFilter&) override { return Rec("RequestExecutions"); }
  Status RequestPositions() override { return Rec("RequestPositions"); }
  Status RequestCurrentTime() override { return Rec("RequestCurrentTime"); }
  IBrokerListener* listener{nullptr};
  std::vector<std::string> calls;

 private:
  Status Rec(const char* name) {
    calls.emplace_back(name);
    return OkStatus();
  }
};

class CountingListener final : public IBrokerListener {
 public:
  void OnConnected() override { ++n; }
  void OnConnectionClosed() override { ++n; }
  void OnNextValidId(OrderId) override { ++n; }
  void OnManagedAccounts(const std::vector<std::string>&) override { ++n; }
  void OnOrderStatus(const BrokerOrderStatus&) override { ++n; }
  void OnOpenOrder(const BrokerOpenOrder&) override { ++n; }
  void OnOpenOrderEnd() override { ++n; }
  void OnExecution(const ExecutionReport&) override { ++n; }
  void OnExecutionsEnd(std::int64_t) override { ++n; }
  void OnCommission(const CommissionReport&) override { ++n; }
  void OnPosition(const BrokerPosition&) override { ++n; }
  void OnPositionEnd() override { ++n; }
  void OnError(const BrokerError&) override { ++n; }
  void OnCurrentTime(TimestampUtc) override { ++n; }
  int n{0};
};

/// 除 OnManagedAccounts 外的 13 个回调各调一次。
void FireAllButManagedAccounts(IBrokerListener& l) {
  l.OnConnected();
  l.OnNextValidId(5);
  l.OnOrderStatus(BrokerOrderStatus{});
  l.OnOpenOrder(BrokerOpenOrder{});
  l.OnOpenOrderEnd();
  l.OnExecution(ExecutionReport{});
  l.OnExecutionsEnd(1);
  l.OnCommission(CommissionReport{});
  l.OnPosition(BrokerPosition{});
  l.OnPositionEnd();
  l.OnError(BrokerError{});
  l.OnCurrentTime(Utc(2026, 3, 9, 14, 0));
  l.OnConnectionClosed();
}

AccountConnectionConfig PaperOk() {
  AccountConnectionConfig c;
  c.mode = RunMode::Paper;
  c.accountId = "DU0000001";
  c.port = 7497;
  return c;
}

}  // namespace

TEST(Unit_CON_04, T90_VerifiedGateForwardsEveryRequestAndCallback) {
  Trace({.req = "CON-04", .ac = "CON-04.AC2", .type = 'U'});
  RecordingBroker inner;
  fakes::FakeNotifier notifier;
  fakes::FakeAppEventSink events;
  app::AccountVerifiedBroker gate(inner, PaperOk(), notifier, events);
  CountingListener outer;
  gate.SetListener(&outer);
  ASSERT_NE(inner.listener, nullptr);
  // 校验前：请求全部拦截
  EXPECT_EQ(gate.ModifyOrder(OrderRequest{}).code(), ErrorCode::AccountNotVerified);
  EXPECT_EQ(gate.RequestExecutions(1, ExecutionFilter{}).code(), ErrorCode::AccountNotVerified);
  inner.listener->OnManagedAccounts({"DU0000001"});
  EXPECT_EQ(outer.n, 1);
  inner.calls.clear();
  EXPECT_TRUE(gate.PlaceOrder(OrderRequest{}).ok());
  EXPECT_TRUE(gate.ModifyOrder(OrderRequest{}).ok());
  EXPECT_TRUE(gate.CancelOrder(1).ok());
  EXPECT_TRUE(gate.RequestOpenOrders().ok());
  EXPECT_TRUE(gate.RequestExecutions(1, ExecutionFilter{}).ok());
  EXPECT_TRUE(gate.RequestPositions().ok());
  EXPECT_TRUE(gate.RequestCurrentTime().ok());
  EXPECT_EQ(inner.calls, (std::vector<std::string>{"PlaceOrder", "ModifyOrder", "CancelOrder", "RequestOpenOrders", "RequestExecutions",
                                                   "RequestPositions", "RequestCurrentTime"}));
  FireAllButManagedAccounts(*inner.listener);
  EXPECT_EQ(outer.n, 1 + 13);
  // connectionClosed 之后重新拦截，直到下一次 managedAccounts 校验通过（CON-04②）
  EXPECT_EQ(gate.PlaceOrder(OrderRequest{}).code(), ErrorCode::AccountNotVerified);
}

TEST(Unit_CON_04, T91_RejectedGateForwardsNoCallbacks) {
  Trace({.req = "CON-04", .ac = "CON-04.AC2", .type = 'U'});
  RecordingBroker inner;
  fakes::FakeNotifier notifier;
  fakes::FakeAppEventSink events;
  app::AccountVerifiedBroker gate(inner, PaperOk(), notifier, events);
  CountingListener outer;
  gate.SetListener(&outer);
  inner.listener->OnManagedAccounts({"DU9999999"});
  EXPECT_EQ(events.Count(app::AppEventKind::AccountModeMismatch), 1u);
  inner.listener->OnManagedAccounts({"DU0000001"});  // 已判定不符：之后的 managedAccounts 也不再放行
  FireAllButManagedAccounts(*inner.listener);
  EXPECT_EQ(outer.n, 0);
  EXPECT_EQ(gate.PlaceOrder(OrderRequest{}).code(), ErrorCode::AccountNotVerified);
}

TEST(Unit_CON_04, T92_RunModeNames) {
  Trace({.req = "CON-04", .type = 'U'});
  const auto names = AllEnumNames<RunMode>([](RunMode m) { return ToString(m); });
  EXPECT_EQ(names, (std::map<long long, std::string>{{0, "replay"}, {1, "paper"}, {2, "live"}}));
}

TEST(Unit_CON_08, T90_OrderEntryGuardForwardsNonOrderCalls) {
  Trace({.req = "CON-08", .type = 'U'});
  RecordingBroker inner;
  app::OrderEntryGuardBroker guard(inner);
  CountingListener l;
  guard.SetListener(&l);
  EXPECT_EQ(inner.listener, &l);
  EXPECT_TRUE(guard.Connect(BrokerConnectParams{}).ok());
  EXPECT_TRUE(guard.IsConnected());
  EXPECT_TRUE(guard.RequestOpenOrders().ok());
  EXPECT_TRUE(guard.RequestExecutions(3, ExecutionFilter{}).ok());
  EXPECT_TRUE(guard.RequestPositions().ok());
  EXPECT_TRUE(guard.RequestCurrentTime().ok());
  guard.Disconnect();
  EXPECT_EQ(inner.calls, (std::vector<std::string>{"SetListener", "Connect", "RequestOpenOrders", "RequestExecutions", "RequestPositions",
                                                   "RequestCurrentTime", "Disconnect"}));
}
