/// @file TST_09_BrokerFaultTest.cpp
/// @brief 故障注入层（Fault_）：Fake 券商注入"PendingSubmit 后无回报"（fault::kBrokerDropAck，EX-OD-05 的 P0 机制验证）与
///        "PendingCancel 后无回报"（kBrokerDropCancelAck），配合 §4.4 状态机走到 Unknown（第 6、16 行）。时间只由 FakeClock 推进。

#include <gtest/gtest.h>

#include "FakeBroker.h"
#include "FakeClock.h"
#include "FaultRegistry.h"
#include "TdIbScript.h"
#include "TestData.h"
#include "TestHelpers.h"
#include "Trace.h"
#include "domain/order/OrderStateMachine.h"

using namespace ts;
using namespace ts::testing;

namespace {

class StatusCounter final : public IBrokerListener {
 public:
  void OnConnected() override {}
  void OnConnectionClosed() override {}
  void OnNextValidId(OrderId) override {}
  void OnManagedAccounts(const std::vector<std::string>&) override {}
  void OnOrderStatus(const BrokerOrderStatus&) override { ++orderStatus; }
  void OnOpenOrder(const BrokerOpenOrder&) override {}
  void OnOpenOrderEnd() override {}
  void OnExecution(const ExecutionReport&) override { ++executions; }
  void OnExecutionsEnd(std::int64_t) override {}
  void OnCommission(const CommissionReport&) override {}
  void OnPosition(const BrokerPosition&) override {}
  void OnPositionEnd() override {}
  void OnError(const BrokerError&) override {}
  void OnCurrentTime(TimestampUtc) override {}
  int orderStatus{0};
  int executions{0};
};

}  // namespace

TEST(Fault_TST_09, T01_DroppedAckLeadsToUnknownAfterTenSeconds) {
  Trace({.req = "TST-09,TST-08,OMS-02", .ac = "TST-09.AC1,TST-08.AC1", .dataset = "TD-IB-01", .rule = "§4.4#1,§4.4#6", .type = 'F'});
  const auto jsonl = ReadTestDataFile("TD-IB/TD-IB-01-normal-fill.jsonl");
  const auto meta = ReadTestDataFile("TD-IB/TD-IB-01-normal-fill.meta.json");
  ASSERT_TRUE(jsonl.ok() && meta.ok());
  const auto script = fakes::ParseTdIbScript(jsonl.value(), meta.value());
  ASSERT_TRUE(script.ok()) << script.error().message;
  fakes::FaultRegistry faults;
  fakes::FakeClock clock(Utc(2026, 3, 9, 14, 59));
  fakes::FakeBroker broker(clock, &faults);
  StatusCounter counter;
  broker.SetListener(&counter);
  faults.Enable(fakes::fault::kBrokerDropAck);
  ASSERT_TRUE(broker.LoadScript(script.value()).ok());
  ASSERT_TRUE(broker.Connect(BrokerConnectParams{}).ok());
  ASSERT_TRUE(broker.StartScript().ok());
  ASSERT_TRUE(clock.AdvanceBy(Duration{0}).ok());
  OrderRequest o;
  o.orderId = 1001;
  o.instrument = Con(900000101);
  o.shares = 10;
  ASSERT_TRUE(broker.PlaceOrder(o).ok());
  OrderRecord rec;
  rec.orderId = 1001;
  rec.instrument = Con(900000101);
  rec.totalQty = Shares(10);
  OrderInput sent;
  sent.kind = OrderInputKind::SendSucceeded;
  ASSERT_TRUE(OrderStateMachine::Apply(rec, sent).ok());
  ASSERT_TRUE(clock.AdvanceBy(Seconds(10)).ok());
  EXPECT_EQ(counter.orderStatus, 0) << "回报被丢弃";
  EXPECT_EQ(counter.executions, 0) << "kBrokerDropAck 同时丢弃该单的 execDetails（06 Fake 约定 #6）";
  EXPECT_EQ(faults.HitCount(fakes::fault::kBrokerDropAck), 1);
  OrderInput timeout;
  timeout.kind = OrderInputKind::AckTimeout;
  const auto t = OrderStateMachine::Apply(rec, timeout);
  ASSERT_TRUE(t.ok());
  EXPECT_EQ(t.value().tableRow, 6);
  EXPECT_EQ(rec.status, OrderStatus::Unknown);
}

TEST(Fault_TST_09, T02_DroppedCancelAckLeavesPendingCancel) {
  Trace({.req = "TST-09,OMS-02", .ac = "TST-09.AC1", .rule = "§4.4#11,§4.4#16", .type = 'F'});
  fakes::FaultRegistry faults;
  fakes::FakeClock clock(Utc(2026, 3, 9, 14, 59));
  fakes::FakeBroker broker(clock, &faults);
  StatusCounter counter;
  broker.SetListener(&counter);
  broker.SetHandshake(1001, {"DU0000001"});
  faults.Enable(fakes::fault::kBrokerDropCancelAck);
  ASSERT_TRUE(broker.Connect(BrokerConnectParams{}).ok());
  ASSERT_TRUE(clock.AdvanceBy(Duration{0}).ok());
  ASSERT_TRUE(broker.CancelOrder(1001).ok());
  ASSERT_TRUE(clock.AdvanceBy(Seconds(30)).ok());
  EXPECT_EQ(counter.orderStatus, 0);
  EXPECT_EQ(faults.HitCount(fakes::fault::kBrokerDropCancelAck), 1);
  OrderRecord rec;
  rec.orderId = 1001;
  rec.totalQty = Shares(10);
  rec.status = OrderStatus::PendingCancel;
  OrderInput timeout;
  timeout.kind = OrderInputKind::CancelTimeout;
  const auto t = OrderStateMachine::Apply(rec, timeout);
  ASSERT_TRUE(t.ok());
  EXPECT_EQ(t.value().tableRow, 16);
  EXPECT_EQ(rec.status, OrderStatus::Unknown);
}
