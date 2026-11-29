/// @file TST_08_FakeBrokerScriptTest.cpp
/// @brief TST-08：Fake 券商按 JSONL 脚本回放回调序列（②格式、③来源与期望最终状态），并可在任意两条回调之间插入延迟 / 断线 / 错误码 / 重复 / 乱序（①）。
///        §6.4 首批序列中 P0 需要的 TD-IB-01、TD-IB-27、TD-IB-28 均可解析与回放（TD-IB-27/28 的回放见 Int_CON_04、Unit_ARC_08）。

#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <vector>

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

struct Call {
  std::string name;
  TimestampUtc at;
};

/// 记录回调名与到达时刻；同时把成交与状态喂给 §4.4 状态机，得到"系统最终状态"（TST-08③）。
class Recorder final : public IBrokerListener {
 public:
  explicit Recorder(const IClock& clock) : clock_(clock) {}
  void OnConnected() override { Add("connectAck"); }
  void OnConnectionClosed() override { Add("connectionClosed"); }
  void OnNextValidId(OrderId id) override { Add("nextValidId"); nextValidId = id; }
  void OnManagedAccounts(const std::vector<std::string>& a) override { Add("managedAccounts"); accounts = a; }
  void OnOrderStatus(const BrokerOrderStatus& s) override {
    Add("orderStatus");
    statuses.push_back(s.status);
    if (order) {
      OrderInput in;
      in.kind = OrderInputKind::BrokerStatus;
      in.brokerStatus = s.status;
      in.brokerFilledQty = s.filled;
      (void)OrderStateMachine::Apply(*order, in);
    }
  }
  void OnOpenOrder(const BrokerOpenOrder&) override { Add("openOrder"); }
  void OnOpenOrderEnd() override { Add("openOrderEnd"); }
  void OnExecution(const ExecutionReport& e) override {
    Add("execDetails");
    execIds.push_back(e.execId);
    if (order) {
      OrderInput in;
      in.kind = OrderInputKind::Execution;
      in.execution = e;
      (void)OrderStateMachine::Apply(*order, in);
    }
  }
  void OnExecutionsEnd(std::int64_t) override { Add("execDetailsEnd"); }
  void OnCommission(const CommissionReport& c) override { Add("commissionReport"); commission = c.commission; }
  void OnPosition(const BrokerPosition&) override { Add("position"); }
  void OnPositionEnd() override { Add("positionEnd"); }
  void OnError(const BrokerError& e) override { Add("error"); errors.push_back(e.code); }
  void OnCurrentTime(TimestampUtc) override { Add("currentTime"); }

  std::vector<std::string> Names() const {
    std::vector<std::string> n;
    for (const auto& c : calls) n.push_back(c.name);
    return n;
  }

  std::vector<Call> calls;
  OrderId nextValidId{0};
  std::vector<std::string> accounts;
  std::vector<OrderStatus> statuses;
  std::vector<std::string> execIds;
  std::vector<int> errors;
  std::optional<Money> commission;
  std::optional<OrderRecord> order;

 private:
  void Add(std::string n) { calls.push_back({std::move(n), clock_.NowUtc()}); }
  const IClock& clock_;
};

Result<fakes::TdIbScript> LoadTdIb01() {
  const auto jsonl = ReadTestDataFile("TD-IB/TD-IB-01-normal-fill.jsonl");
  const auto meta = ReadTestDataFile("TD-IB/TD-IB-01-normal-fill.meta.json");
  if (!jsonl) return jsonl.error();
  if (!meta) return meta.error();
  return fakes::ParseTdIbScript(jsonl.value(), meta.value());
}

OrderRequest Order1001() {
  OrderRequest o;
  o.orderId = 1001;
  o.instrument = Con(900000101);
  o.side = Side::Buy;
  o.shares = 10;
  o.limitPrice = Px(400);
  o.orderRef = "PPQ-R-1001";
  o.account = "DU0000001";
  return o;
}

struct ReplayFixture {
  fakes::FakeClock clock{Utc(2026, 3, 9, 14, 59)};
  fakes::FaultRegistry faults;
  fakes::FakeBroker broker{clock, &faults};
  Recorder rec{clock};
  ReplayFixture() { broker.SetListener(&rec); }
};

const std::vector<std::string> kHandshake = {"connectAck", "nextValidId", "managedAccounts"};

}  // namespace

TEST(Unit_TST_08, T01_ParseTdIb01ScriptAndMeta) {
  Trace({.req = "TST-08", .ac = "TST-08.AC1", .dataset = "TD-IB-01", .type = 'I'});
  const auto s = LoadTdIb01();
  ASSERT_TRUE(s.ok()) << s.error().message;
  EXPECT_EQ(s.value().meta.id, "TD-IB-01");
  EXPECT_EQ(s.value().meta.source, "manual");
  ASSERT_EQ(s.value().steps.size(), 8u);
  EXPECT_EQ(s.value().steps[0].callback, "connectAck");
  EXPECT_FALSE(s.value().steps[0].afterRequest.has_value());
  EXPECT_EQ(s.value().steps[0].lineNumber, 1);
  const auto& st = s.value().steps[3];
  EXPECT_EQ(st.callback, "orderStatus");
  EXPECT_EQ(st.tMs, 50);
  ASSERT_TRUE(st.afterRequest.has_value());
  EXPECT_EQ(*st.afterRequest, "placeOrder");
  EXPECT_EQ(st.afterRequestIndex, 1);
  EXPECT_EQ(st.fields.at("status").get<std::string>(), "PreSubmitted");
  EXPECT_EQ(s.value().meta.expectedFinalState.at("orders")[0].at("status").get<std::string>(), "Filled");
}

TEST(Unit_TST_08, T02_ParseRejectsMalformedScripts) {
  Trace({.req = "TST-08", .ac = "TST-08.AC1", .type = 'I'});
  const std::string meta = R"({"id":"X","title":"x","source":"manual","expected_final_state":{}})";
  auto r = fakes::ParseTdIbScript("{\"t_ms\": 0, \"cb\": \"noSuchCallback\", \"f\": {}}\n", meta);
  ASSERT_FALSE(r.ok());
  EXPECT_EQ(r.error().code, ErrorCode::InvalidArgument);
  r = fakes::ParseTdIbScript("{\"t_ms\": 0, \"cb\": \"connectAck\", \"f\": {}}\n{not json\n", meta);
  ASSERT_FALSE(r.ok());
  EXPECT_EQ(r.error().code, ErrorCode::ParseError);
  r = fakes::ParseTdIbScript("{\"t_ms\": 0, \"f\": {}}\n", meta);
  ASSERT_FALSE(r.ok());
  EXPECT_EQ(r.error().code, ErrorCode::InvalidArgument);
  r = fakes::ParseTdIbScript("{\"t_ms\": 0, \"cb\": \"connectAck\", \"f\": {}}\n", "{broken");
  ASSERT_FALSE(r.ok());
  EXPECT_EQ(r.error().code, ErrorCode::ParseError);
  r = fakes::ParseTdIbScript("{\"t_ms\": 0, \"cb\": \"connectAck\", \"f\": {}}\n", meta);
  EXPECT_TRUE(r.ok()) << r.error().message;
}

TEST(Unit_TST_08, T03_KnownCallbackNames) {
  Trace({.req = "TST-08", .ac = "TST-08.AC1", .type = 'I'});
  const std::vector<std::string_view> expected = {"connectAck", "connectionClosed", "nextValidId", "managedAccounts", "orderStatus",
                                                  "openOrder", "openOrderEnd", "execDetails", "execDetailsEnd", "commissionReport",
                                                  "position", "positionEnd", "error", "currentTime", "marketDataType", "tickPrice"};
  const auto& known = fakes::KnownTdIbCallbacks();
  EXPECT_EQ(known.size(), expected.size());
  for (const auto& n : expected) EXPECT_NE(std::find(known.begin(), known.end(), n), known.end()) << n;
}

TEST(Unit_TST_08, T04_ReplayTdIb01DeliversCallbacksAtScriptedTimes) {
  Trace({.req = "TST-08", .ac = "TST-08.AC1", .dataset = "TD-IB-01", .type = 'I'});
  const auto s = LoadTdIb01();
  ASSERT_TRUE(s.ok()) << s.error().message;
  ReplayFixture f;
  ASSERT_TRUE(f.broker.LoadScript(s.value()).ok());
  ASSERT_TRUE(f.broker.Connect(BrokerConnectParams{}).ok());
  ASSERT_TRUE(f.broker.StartScript().ok());
  ASSERT_TRUE(f.clock.AdvanceBy(Duration{0}).ok());
  EXPECT_EQ(f.rec.Names(), kHandshake);
  EXPECT_EQ(f.rec.nextValidId, 1001);
  EXPECT_EQ(f.rec.accounts, std::vector<std::string>{"DU0000001"});
  ASSERT_TRUE(f.clock.AdvanceBy(Seconds(1)).ok());
  EXPECT_EQ(f.rec.calls.size(), 3u) << "after:placeOrder#1 的步骤在下单前不得发出";
  const auto placedAt = f.clock.NowUtc();
  ASSERT_TRUE(f.broker.PlaceOrder(Order1001()).ok());
  ASSERT_TRUE(f.clock.AdvanceBy(Seconds(1)).ok());
  const std::vector<std::string> expectedNames = {"connectAck", "nextValidId", "managedAccounts", "orderStatus", "orderStatus",
                                                  "execDetails", "orderStatus", "commissionReport"};
  EXPECT_EQ(f.rec.Names(), expectedNames);
  ASSERT_EQ(f.rec.calls.size(), 8u);
  const std::int64_t offsets[] = {50, 120, 300, 305, 320};
  for (std::size_t i = 0; i < 5; ++i) EXPECT_EQ(f.rec.calls[3 + i].at, placedAt + Duration{offsets[i]}) << i;
  EXPECT_EQ(f.rec.statuses, (std::vector<OrderStatus>{OrderStatus::PreSubmitted, OrderStatus::Submitted, OrderStatus::Filled}));
  EXPECT_EQ(f.rec.execIds, std::vector<std::string>{"0000e0d5.65f1a2b3.01.01"});
  EXPECT_EQ(f.rec.commission, std::optional<Money>(Usd(1)));
  EXPECT_EQ(f.broker.RemainingScriptSteps(), 0u);
  EXPECT_EQ(f.broker.CountRequests(fakes::BrokerRequestKind::PlaceOrder), 1u);
}

TEST(Unit_TST_08, T05_ReplayTdIb01ReachesExpectedFinalOrderState) {
  // TST-08③ 期望最终状态：orderId 1001 Filled、filledQty 10、1 笔成交（§4.4 第 1、4、5、10 行）
  Trace({.req = "TST-08,OMS-02", .ac = "TST-08.AC1", .dataset = "TD-IB-01", .rule = "§4.4#1,#4,#5,#10", .type = 'I'});
  const auto s = LoadTdIb01();
  ASSERT_TRUE(s.ok()) << s.error().message;
  const auto& exp = s.value().meta.expectedFinalState.at("orders")[0];
  ReplayFixture f;
  OrderRecord rec;
  rec.orderId = 1001;
  rec.instrument = Con(900000101);
  rec.side = Side::Buy;
  rec.source = OrderSource::Rebalance;
  rec.totalQty = Shares(10);
  rec.params.totalShares = 10;
  f.rec.order = rec;
  ASSERT_TRUE(f.broker.LoadScript(s.value()).ok());
  ASSERT_TRUE(f.broker.Connect(BrokerConnectParams{}).ok());
  ASSERT_TRUE(f.broker.StartScript().ok());
  ASSERT_TRUE(f.clock.AdvanceBy(Duration{0}).ok());
  ASSERT_TRUE(f.broker.PlaceOrder(Order1001()).ok());
  OrderInput sent;
  sent.kind = OrderInputKind::SendSucceeded;
  ASSERT_TRUE(OrderStateMachine::Apply(*f.rec.order, sent).ok());
  ASSERT_TRUE(f.clock.AdvanceBy(Seconds(1)).ok());
  EXPECT_EQ(std::string(ToString(f.rec.order->status)), exp.at("status").get<std::string>());
  EXPECT_EQ(f.rec.order->filledQty, Shares(10));
  EXPECT_EQ(f.rec.order->executions.size(), exp.at("executions").get<std::size_t>());
}

TEST(Unit_TST_08, T06_InjectDuplicateExecution) {
  Trace({.req = "TST-08,TST-09", .ac = "TST-08.AC1,TST-09.AC1", .dataset = "TD-IB-01", .type = 'I'});
  const auto s = LoadTdIb01();
  ASSERT_TRUE(s.ok()) << s.error().message;
  ReplayFixture f;
  f.faults.Enable(fakes::fault::kBrokerDuplicateExec);
  ASSERT_TRUE(f.broker.LoadScript(s.value()).ok());
  ASSERT_TRUE(f.broker.Connect(BrokerConnectParams{}).ok());
  ASSERT_TRUE(f.broker.StartScript().ok());
  ASSERT_TRUE(f.clock.AdvanceBy(Duration{0}).ok());
  ASSERT_TRUE(f.broker.PlaceOrder(Order1001()).ok());
  ASSERT_TRUE(f.clock.AdvanceBy(Seconds(1)).ok());
  EXPECT_EQ(f.rec.execIds, (std::vector<std::string>{"0000e0d5.65f1a2b3.01.01", "0000e0d5.65f1a2b3.01.01"}));
  EXPECT_EQ(f.faults.HitCount(fakes::fault::kBrokerDuplicateExec), 1);
}

TEST(Unit_TST_08, T07_InjectReorderOfNextTwoCallbacks) {
  Trace({.req = "TST-08,TST-09", .ac = "TST-08.AC1,TST-09.AC1", .dataset = "TD-IB-01", .type = 'I'});
  const auto s = LoadTdIb01();
  ASSERT_TRUE(s.ok()) << s.error().message;
  ReplayFixture f;
  f.faults.Enable(fakes::fault::kBrokerReorderNext);
  ASSERT_TRUE(f.broker.LoadScript(s.value()).ok());
  ASSERT_TRUE(f.broker.Connect(BrokerConnectParams{}).ok());
  ASSERT_TRUE(f.broker.StartScript().ok());
  ASSERT_TRUE(f.clock.AdvanceBy(Duration{0}).ok());
  EXPECT_EQ(f.rec.Names(), (std::vector<std::string>{"nextValidId", "connectAck", "managedAccounts"}));
}

TEST(Unit_TST_08, T08_InjectErrorCodeBeforeNextCallback) {
  Trace({.req = "TST-08,TST-09", .ac = "TST-08.AC1,TST-09.AC1", .dataset = "TD-IB-01", .type = 'I'});
  const auto s = LoadTdIb01();
  ASSERT_TRUE(s.ok()) << s.error().message;
  ReplayFixture f;
  f.faults.Enable(fakes::fault::kBrokerInjectError, fakes::FaultSpec{.remainingHits = 1, .errorCode = 1100});
  ASSERT_TRUE(f.broker.LoadScript(s.value()).ok());
  ASSERT_TRUE(f.broker.Connect(BrokerConnectParams{}).ok());
  ASSERT_TRUE(f.broker.StartScript().ok());
  ASSERT_TRUE(f.clock.AdvanceBy(Duration{0}).ok());
  ASSERT_GE(f.rec.calls.size(), 4u);
  EXPECT_EQ(f.rec.calls[0].name, "error");
  EXPECT_EQ(f.rec.errors, std::vector<int>{1100});
  EXPECT_EQ(f.rec.calls[1].name, "connectAck");
}

TEST(Unit_TST_08, T09_InjectDelayBeforeNextCallback) {
  Trace({.req = "TST-08,TST-09", .ac = "TST-08.AC1,TST-09.AC1", .dataset = "TD-IB-01", .type = 'I'});
  const auto s = LoadTdIb01();
  ASSERT_TRUE(s.ok()) << s.error().message;
  ReplayFixture f;
  f.faults.Enable(fakes::fault::kBrokerDelayNext, fakes::FaultSpec{.remainingHits = 1, .delay = std::chrono::milliseconds(1000)});
  ASSERT_TRUE(f.broker.LoadScript(s.value()).ok());
  ASSERT_TRUE(f.broker.Connect(BrokerConnectParams{}).ok());
  const auto t0 = f.clock.NowUtc();
  ASSERT_TRUE(f.broker.StartScript().ok());
  ASSERT_TRUE(f.clock.AdvanceBy(Duration{999}).ok());
  EXPECT_TRUE(f.rec.calls.empty()) << "第一条回调被延迟 1000 ms";
  ASSERT_TRUE(f.clock.AdvanceBy(Duration{1}).ok());
  ASSERT_FALSE(f.rec.calls.empty());
  EXPECT_EQ(f.rec.calls[0].name, "connectAck");
  EXPECT_EQ(f.rec.calls[0].at, t0 + Seconds(1));
}

TEST(Unit_TST_08, T10_InjectDisconnectAfterPlaceOrder) {
  Trace({.req = "TST-08,TST-09", .ac = "TST-08.AC1,TST-09.AC1", .type = 'I'});
  ReplayFixture f;
  f.broker.SetHandshake(1001, {"DU0000001"});
  f.faults.Enable(fakes::fault::kBrokerDisconnectAfterPlace);
  ASSERT_TRUE(f.broker.Connect(BrokerConnectParams{}).ok());
  ASSERT_TRUE(f.clock.AdvanceBy(Duration{0}).ok());
  ASSERT_TRUE(f.broker.IsConnected());
  (void)f.broker.PlaceOrder(Order1001());
  ASSERT_TRUE(f.clock.AdvanceBy(Duration{0}).ok());
  EXPECT_FALSE(f.broker.IsConnected());
  ASSERT_FALSE(f.rec.calls.empty());
  EXPECT_EQ(f.rec.calls.back().name, "connectionClosed");
}

TEST(Unit_TST_08, T11_FailNextConnectReturnsIoErrorAndError502) {
  Trace({.req = "TST-08", .ac = "TST-08.AC1", .type = 'I'});
  ReplayFixture f;
  f.broker.FailNextConnect();
  const Status s = f.broker.Connect(BrokerConnectParams{});
  ASSERT_FALSE(s.ok());
  EXPECT_EQ(s.error().code, ErrorCode::IoError);
  ASSERT_TRUE(f.clock.AdvanceBy(Duration{0}).ok());
  EXPECT_EQ(f.rec.errors, std::vector<int>{502});
  EXPECT_FALSE(f.broker.IsConnected());
  EXPECT_TRUE(f.broker.Connect(BrokerConnectParams{}).ok()) << "只影响下一次";
}

TEST(Unit_TST_08, T12_RequestsAreRecorded) {
  Trace({.req = "TST-08,CON-04,CON-08", .ac = "TST-08.AC1", .type = 'I'});
  ReplayFixture f;
  f.broker.SetHandshake(1001, {"DU0000001"});
  ASSERT_TRUE(f.broker.Connect(BrokerConnectParams{"127.0.0.1", 7497, 7}).ok());
  ASSERT_TRUE(f.clock.AdvanceBy(Seconds(1)).ok());
  ASSERT_TRUE(f.broker.RequestPositions().ok());
  ASSERT_TRUE(f.broker.RequestOpenOrders().ok());
  ASSERT_TRUE(f.broker.PlaceOrder(Order1001()).ok());
  ASSERT_TRUE(f.broker.CancelOrder(1001).ok());
  f.broker.Disconnect();
  EXPECT_EQ(f.broker.Requests().size(), 6u);
  EXPECT_EQ(f.broker.CountRequests(fakes::BrokerRequestKind::Connect), 1u);
  EXPECT_EQ(f.broker.NonConnectionRequestCount(), 4u);
  EXPECT_EQ(f.broker.OrderEntryRequestCount(), 2u);
  ASSERT_TRUE(f.broker.Requests()[0].connect.has_value());
  EXPECT_EQ(f.broker.Requests()[0].connect->port, 7497);
  EXPECT_EQ(f.broker.Requests()[1].at, Utc(2026, 3, 9, 14, 59, 1));
  ASSERT_TRUE(f.broker.Requests()[3].order.has_value());
  EXPECT_EQ(f.broker.Requests()[3].order->orderId, 1001);
  ASSERT_TRUE(f.broker.Requests()[4].orderId.has_value());
  f.broker.ClearRequests();
  EXPECT_TRUE(f.broker.Requests().empty());
}
