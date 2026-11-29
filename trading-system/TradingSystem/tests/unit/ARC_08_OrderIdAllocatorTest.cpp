/// @file ARC_08_OrderIdAllocatorTest.cpp
/// @brief ARC-08.AC2：Fake 券商返回较小的 nextValidId 时，新订单编号不与历史重复（EX-AD-03：max(nextValidId, 本地最大 + 1)）；TD-IB-28 回放。

#include <gtest/gtest.h>

#include "FakeBroker.h"
#include "FakeClock.h"
#include "TdIbScript.h"
#include "TestData.h"
#include "TestHelpers.h"
#include "Trace.h"
#include "domain/order/OrderIdAllocator.h"

using namespace ts;
using namespace ts::testing;

namespace {

OrderId Alloc(OrderIdAllocator& a) {
  const auto r = a.Allocate();
  EXPECT_TRUE(r.ok()) << (r.ok() ? "" : r.error().message);
  return r.ok() ? r.value() : -1;
}

/// 只关心 nextValidId 与断线的监听器：把券商回调转给 OrderIdAllocator。
class AllocatorFeeder final : public IBrokerListener {
 public:
  explicit AllocatorFeeder(OrderIdAllocator& a) : alloc_(a) {}
  void OnConnected() override {}
  void OnConnectionClosed() override { alloc_.OnDisconnected(); }
  void OnNextValidId(OrderId id) override { EXPECT_TRUE(alloc_.OnBrokerNextValidId(id).ok()); }
  void OnManagedAccounts(const std::vector<std::string>&) override {}
  void OnOrderStatus(const BrokerOrderStatus&) override {}
  void OnOpenOrder(const BrokerOpenOrder&) override {}
  void OnOpenOrderEnd() override {}
  void OnExecution(const ExecutionReport&) override {}
  void OnExecutionsEnd(std::int64_t) override {}
  void OnCommission(const CommissionReport&) override {}
  void OnPosition(const BrokerPosition&) override {}
  void OnPositionEnd() override {}
  void OnError(const BrokerError&) override {}
  void OnCurrentTime(TimestampUtc) override {}

 private:
  OrderIdAllocator& alloc_;
};

}  // namespace

TEST(Unit_ARC_08, T01_SmallerNextValidIdContinuesAfterLocalMax) {
  Trace({.req = "ARC-08", .ac = "ARC-08.AC2", .ex = "EX-AD-03", .type = 'U'});
  OrderIdAllocator a(OrderId{1200});
  ASSERT_TRUE(a.OnBrokerNextValidId(500).ok());
  EXPECT_EQ(Alloc(a), 1201);
  EXPECT_EQ(Alloc(a), 1202);
  ASSERT_TRUE(a.LocalMax().has_value());
  EXPECT_EQ(*a.LocalMax(), 1202);
}

TEST(Unit_ARC_08, T02_LargerNextValidIdWins) {
  Trace({.req = "ARC-08", .ac = "ARC-08.AC2", .ex = "EX-AD-03", .type = 'U'});
  OrderIdAllocator a(OrderId{1200});
  ASSERT_TRUE(a.OnBrokerNextValidId(1300).ok());
  EXPECT_EQ(Alloc(a), 1300);
  EXPECT_EQ(Alloc(a), 1301);
  EXPECT_EQ(a.LocalMax(), std::optional<OrderId>(1301));
}

TEST(Unit_ARC_08, T03_FirstRunWithoutPersistedMax) {
  Trace({.req = "ARC-08", .ac = "ARC-08.AC2", .type = 'U'});
  OrderIdAllocator a(std::nullopt);
  EXPECT_FALSE(a.LocalMax().has_value());
  ASSERT_TRUE(a.OnBrokerNextValidId(1).ok());
  EXPECT_EQ(Alloc(a), 1);
  EXPECT_EQ(Alloc(a), 2);
}

TEST(Unit_ARC_08, T04_NotReadyBeforeNextValidIdAndAfterDisconnect) {
  Trace({.req = "ARC-08", .ac = "ARC-08.AC2", .ex = "EX-AD-03", .type = 'U'});
  OrderIdAllocator a(OrderId{1200});
  auto r = a.Allocate();
  ASSERT_FALSE(r.ok());
  EXPECT_EQ(r.error().code, ErrorCode::OrderIdNotReady);
  ASSERT_TRUE(a.OnBrokerNextValidId(500).ok());
  EXPECT_EQ(Alloc(a), 1201);
  a.OnDisconnected();
  r = a.Allocate();
  ASSERT_FALSE(r.ok());
  EXPECT_EQ(r.error().code, ErrorCode::OrderIdNotReady);
  EXPECT_EQ(a.LocalMax(), std::optional<OrderId>(1201)) << "断线不丢失已用最大值";
  ASSERT_TRUE(a.OnBrokerNextValidId(5).ok());
  EXPECT_EQ(Alloc(a), 1202);
}

TEST(Unit_ARC_08, T05_NonPositiveNextValidIdRejected) {
  Trace({.req = "ARC-08", .ac = "ARC-08.AC2", .type = 'U'});
  OrderIdAllocator a(std::nullopt);
  EXPECT_EQ(a.OnBrokerNextValidId(0).code(), ErrorCode::InvalidArgument);
  EXPECT_EQ(a.OnBrokerNextValidId(-5).code(), ErrorCode::InvalidArgument);
  EXPECT_EQ(a.Allocate().code(), ErrorCode::OrderIdNotReady);
}

TEST(Unit_ARC_08, T06_TdIb28ReplayNeverReusesIds) {
  Trace({.req = "ARC-08,TST-08", .ac = "ARC-08.AC2", .ex = "EX-AD-03", .dataset = "TD-IB-28", .type = 'U'});
  const auto jsonl = ReadTestDataFile("TD-IB/TD-IB-28-next-valid-id-below-local-max.jsonl");
  const auto meta = ReadTestDataFile("TD-IB/TD-IB-28-next-valid-id-below-local-max.meta.json");
  ASSERT_TRUE(jsonl.ok() && meta.ok());
  const auto script = fakes::ParseTdIbScript(jsonl.value(), meta.value());
  ASSERT_TRUE(script.ok()) << script.error().message;
  const auto& fin = script.value().meta.expectedFinalState;

  OrderIdAllocator alloc(OrderId{fin.at("persistedLocalMaxBefore").get<OrderId>()});
  AllocatorFeeder feeder(alloc);
  fakes::FakeClock clock(Utc(2026, 3, 9, 13, 0));
  fakes::FakeBroker broker(clock);
  broker.SetListener(&feeder);
  ASSERT_TRUE(broker.LoadScript(script.value()).ok());
  ASSERT_TRUE(broker.StartScript().ok());

  ASSERT_TRUE(broker.Connect(BrokerConnectParams{}).ok());
  ASSERT_TRUE(clock.AdvanceBy(Duration{0}).ok());
  std::vector<OrderId> first;
  for (std::size_t i = 0; i < fin.at("allocatedAfterConnect1").size(); ++i) first.push_back(Alloc(alloc));
  EXPECT_EQ(first, fin.at("allocatedAfterConnect1").get<std::vector<OrderId>>());

  ASSERT_TRUE(clock.AdvanceBy(Seconds(1)).ok());  // connectionClosed
  const auto notReady = alloc.Allocate();
  ASSERT_FALSE(notReady.ok());
  EXPECT_EQ(notReady.error().code, ErrorCode::OrderIdNotReady);

  ASSERT_TRUE(broker.Connect(BrokerConnectParams{}).ok());
  ASSERT_TRUE(clock.AdvanceBy(Duration{0}).ok());
  std::vector<OrderId> second;
  for (std::size_t i = 0; i < fin.at("allocatedAfterConnect2").size(); ++i) second.push_back(Alloc(alloc));
  EXPECT_EQ(second, fin.at("allocatedAfterConnect2").get<std::vector<OrderId>>());
  EXPECT_EQ(alloc.LocalMax(), std::optional<OrderId>(fin.at("localMaxAtEnd").get<OrderId>()));
  EXPECT_EQ(broker.RemainingScriptSteps(), 0u);
}
