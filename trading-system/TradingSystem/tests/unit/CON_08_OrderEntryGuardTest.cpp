/// @file CON_08_OrderEntryGuardTest.cpp
/// @brief CON-08.AC1：P0–P2 构建中调用下单 / 改单 / 撤单返回 ORDER_DISABLED；CON-08.AC2：Fake 券商收到的下单请求数 = 0
///        （真实券商部分在 Windows P0 最小连接程序 / P1a 验证）。本构建 TS_ORDER_ENTRY_ENABLED=OFF。

#include <gtest/gtest.h>

#include "FakeBroker.h"
#include "FakeClock.h"
#include "FakeMiscPorts.h"
#include "FakeNotifier.h"
#include "TdIbScript.h"
#include "TestData.h"
#include "TestHelpers.h"
#include "Trace.h"
#include "app/BrokerGuards.h"
#include "domain/common/BuildInfo.h"

using namespace ts;
using namespace ts::testing;

namespace {

OrderRequest Order1001() {
  OrderRequest o;
  o.orderId = 1001;
  o.instrument = Con(900000101);
  o.side = Side::Buy;
  o.shares = 10;
  o.type = OrderType::Limit;
  o.limitPrice = Px(400);
  o.orderRef = "PPQ-R-1001";
  o.account = "DU0000001";
  return o;
}

}  // namespace

TEST(Unit_CON_08, T01_OrderEntryIsCompiledOutInThisBuild) {
  Trace({.req = "CON-08", .ac = "CON-08.AC1", .type = 'U'});
  EXPECT_FALSE(OrderEntryCompiledIn());
  EXPECT_FALSE(app::OrderEntryGuardBroker::OrderEntryEnabled());
}

TEST(Unit_CON_08, T02_PlaceModifyCancelReturnOrderDisabledWithoutReachingBroker) {
  Trace({.req = "CON-08", .ac = "CON-08.AC1,CON-08.AC2", .type = 'U'});
  fakes::FakeClock clock(Utc(2026, 3, 9, 14, 0));
  fakes::FakeBroker fake(clock);
  fake.SetHandshake(1001, {"DU0000001"});
  app::OrderEntryGuardBroker guard(fake);
  ASSERT_TRUE(guard.Connect(BrokerConnectParams{}).ok());
  ASSERT_TRUE(clock.AdvanceBy(Duration{0}).ok());
  EXPECT_EQ(guard.PlaceOrder(Order1001()).code(), ErrorCode::OrderDisabled);
  EXPECT_EQ(guard.ModifyOrder(Order1001()).code(), ErrorCode::OrderDisabled);
  EXPECT_EQ(guard.CancelOrder(1001).code(), ErrorCode::OrderDisabled);
  EXPECT_EQ(fake.OrderEntryRequestCount(), 0u);
  EXPECT_EQ(fake.CountRequests(fakes::BrokerRequestKind::PlaceOrder), 0u);
  EXPECT_EQ(fake.CountRequests(fakes::BrokerRequestKind::Connect), 1u);
}

TEST(Unit_CON_08, T03_ReadOnlyRequestsPassThrough) {
  Trace({.req = "CON-08", .ac = "CON-08.AC1", .type = 'U'});
  fakes::FakeClock clock(Utc(2026, 3, 9, 14, 0));
  fakes::FakeBroker fake(clock);
  fake.SetHandshake(1001, {"DU0000001"});
  app::OrderEntryGuardBroker guard(fake);
  ASSERT_TRUE(guard.Connect(BrokerConnectParams{}).ok());
  ASSERT_TRUE(clock.AdvanceBy(Duration{0}).ok());
  EXPECT_TRUE(guard.IsConnected());
  EXPECT_TRUE(guard.RequestPositions().ok());
  EXPECT_TRUE(guard.RequestOpenOrders().ok());
  EXPECT_TRUE(guard.RequestCurrentTime().ok());
  EXPECT_EQ(fake.CountRequests(fakes::BrokerRequestKind::RequestPositions), 1u);
  EXPECT_EQ(fake.CountRequests(fakes::BrokerRequestKind::RequestOpenOrders), 1u);
  EXPECT_EQ(fake.CountRequests(fakes::BrokerRequestKind::RequestCurrentTime), 1u);
}

TEST(Unit_CON_08, T04_FullDecoratorChainBlocksOrdersAndScriptNeverSeesPlaceOrder) {
  // 组装顺序 OrderEntryGuardBroker(AccountVerifiedBroker(FakeBroker))，回放 TD-IB-01：placeOrder#1 之后的 5 条回调都不应发出
  Trace({.req = "CON-08", .ac = "CON-08.AC2", .dataset = "TD-IB-01", .type = 'U'});
  const auto jsonl = ReadTestDataFile("TD-IB/TD-IB-01-normal-fill.jsonl");
  const auto meta = ReadTestDataFile("TD-IB/TD-IB-01-normal-fill.meta.json");
  ASSERT_TRUE(jsonl.ok() && meta.ok());
  const auto script = fakes::ParseTdIbScript(jsonl.value(), meta.value());
  ASSERT_TRUE(script.ok()) << script.error().message;
  fakes::FakeClock clock(Utc(2026, 3, 9, 14, 0));
  fakes::FakeBroker fake(clock);
  fakes::FakeNotifier notifier;
  fakes::FakeAppEventSink events;
  AccountConnectionConfig expected;
  expected.mode = RunMode::Paper;
  expected.accountId = "DU0000001";
  app::AccountVerifiedBroker verified(fake, expected, notifier, events);
  app::OrderEntryGuardBroker guard(verified);
  ASSERT_TRUE(fake.LoadScript(script.value()).ok());
  ASSERT_TRUE(guard.Connect(BrokerConnectParams{}).ok());
  ASSERT_TRUE(fake.StartScript().ok());
  ASSERT_TRUE(clock.AdvanceBy(Duration{0}).ok());
  ASSERT_TRUE(verified.AccountVerified());
  EXPECT_EQ(guard.PlaceOrder(Order1001()).code(), ErrorCode::OrderDisabled);
  ASSERT_TRUE(clock.AdvanceBy(Seconds(5)).ok());
  EXPECT_EQ(fake.OrderEntryRequestCount(), 0u);
  EXPECT_EQ(fake.RemainingScriptSteps(), 5u);
}
