/// @file OMS_02_SupplementTest.cpp
/// @brief P0 实现阶段补充（TST-01①）：§4.4 状态机中 OMS_02 逐行测试未走到的组合——Unknown 收到 Inactive / 券商撤单（第 18、7 行，
///        06 C-02）、表外非法组合的兜底、重复成交更正（第 27 行），以及订单状态 / 动作的英文名。

#include <gtest/gtest.h>

#include <algorithm>
#include <set>

#include "EnumNames.h"
#include "TestHelpers.h"
#include "Trace.h"
#include "domain/order/OrderStateMachine.h"

using namespace ts;
using namespace ts::testing;

namespace {

constexpr OrderId kId = 2001;

OrderRecord Rec(OrderStatus st, Side side = Side::Buy) {
  OrderRecord r;
  r.orderId = kId;
  r.instrument = Con(900000101);
  r.side = side;
  r.source = OrderSource::Rebalance;
  r.totalQty = Shares(100);
  r.status = st;
  r.params.totalShares = 100;
  r.params.limitPrice = Px(100);
  return r;
}

ExecutionReport Exec(std::string execId, std::int64_t shares) {
  ExecutionReport e;
  e.execId = std::move(execId);
  e.orderId = kId;
  e.instrument = Con(900000101);
  e.side = Side::Buy;
  e.shares = Shares(shares);
  e.price = Px(100);
  e.time = Utc(2026, 3, 9, 15, 0);
  e.account = "DU0000001";
  return e;
}

OrderInput StatusIn(OrderStatus s, bool atClose = false) {
  OrderInput i;
  i.kind = OrderInputKind::BrokerStatus;
  i.brokerStatus = s;
  i.atSessionClose = atClose;
  return i;
}

bool Has(const TransitionResult& t, OrderAction a) { return std::find(t.actions.begin(), t.actions.end(), a) != t.actions.end(); }

}  // namespace

TEST(Unit_OMS_02, T90_UnknownReceivesInactiveRow18Unblocks) {
  Trace({.req = "OMS-02", .rule = "§4.4#18", .type = 'U'});
  OrderRecord r = Rec(OrderStatus::Unknown, Side::Sell);
  const auto t = OrderStateMachine::Apply(r, StatusIn(OrderStatus::Inactive));
  ASSERT_TRUE(t.ok());
  EXPECT_EQ(t.value().tableRow, 18);
  EXPECT_EQ(t.value().to, OrderStatus::Inactive);
  EXPECT_TRUE(Has(t.value(), OrderAction::MarkPlanItemFailed));
  EXPECT_TRUE(Has(t.value(), OrderAction::RestoreProtectiveQty));
  EXPECT_TRUE(Has(t.value(), OrderAction::UnblockSymbolAutoOrders));
  EXPECT_TRUE(Has(t.value(), OrderAction::Alert));
}

TEST(Unit_OMS_02, T91_UnknownReceivesBrokerCancelRow7AlertsUnlessAtClose) {
  Trace({.req = "OMS-02", .rule = "§4.4#7", .type = 'U'});
  {
    OrderRecord r = Rec(OrderStatus::Unknown, Side::Sell);
    const auto t = OrderStateMachine::Apply(r, StatusIn(OrderStatus::Cancelled));
    ASSERT_TRUE(t.ok());
    EXPECT_EQ(t.value().tableRow, 7);
    EXPECT_EQ(t.value().to, OrderStatus::Cancelled);
    EXPECT_TRUE(Has(t.value(), OrderAction::UnblockSymbolAutoOrders));
    EXPECT_TRUE(Has(t.value(), OrderAction::RestoreProtectiveQty));
    EXPECT_TRUE(Has(t.value(), OrderAction::UpdatePlanRemaining));
    EXPECT_TRUE(Has(t.value(), OrderAction::Alert));
  }
  {
    OrderRecord r = Rec(OrderStatus::Unknown);
    const auto t = OrderStateMachine::Apply(r, StatusIn(OrderStatus::Cancelled, /*atClose=*/true));
    ASSERT_TRUE(t.ok());
    EXPECT_EQ(t.value().tableRow, 7);
    EXPECT_FALSE(Has(t.value(), OrderAction::Alert));
  }
}

TEST(Unit_OMS_02, T92_UnlistedWorkingCombinationIsIllegal) {
  Trace({.req = "OMS-02", .rule = "§4.4", .type = 'U'});
  OrderRecord r = Rec(OrderStatus::Submitted);
  const auto t = OrderStateMachine::Apply(r, StatusIn(OrderStatus::PendingSubmit));
  ASSERT_TRUE(t.ok());
  EXPECT_EQ(t.value().tableRow, 0);
  EXPECT_FALSE(t.value().legal);
  EXPECT_EQ(t.value().to, OrderStatus::Submitted);
  EXPECT_TRUE(Has(t.value(), OrderAction::Alert));
  EXPECT_EQ(r.status, OrderStatus::Submitted);
}

TEST(Unit_OMS_02, T93_DuplicateCorrectionExecIdIgnoredRow27) {
  Trace({.req = "OMS-02,OMS-03", .rule = "§4.4#27", .type = 'U'});
  OrderRecord r = Rec(OrderStatus::Submitted);
  OrderInput fill;
  fill.kind = OrderInputKind::Execution;
  fill.execution = Exec("e1", 10);
  ASSERT_TRUE(OrderStateMachine::Apply(r, fill).ok());
  OrderInput corr;
  corr.kind = OrderInputKind::ExecutionCorrection;
  corr.execution = Exec("e1", 12);  // 更正的 execId 与已记账成交相同 → 重复，幂等忽略
  corr.execution->correctsExecId = "e1";
  const auto t = OrderStateMachine::Apply(r, corr);
  ASSERT_TRUE(t.ok());
  EXPECT_EQ(t.value().tableRow, 27);
  EXPECT_TRUE(Has(t.value(), OrderAction::IgnoreDuplicate));
  EXPECT_EQ(r.filledQty, Shares(10));
}

TEST(Unit_OMS_02, T94_OrderStatusAndActionNames) {
  Trace({.req = "OMS-02", .type = 'U'});
  const auto statuses = AllEnumNames<OrderStatus>([](OrderStatus s) { return ToString(s); });
  const std::map<long long, std::string> expected = {
      {0, "Created"},      {1, "ApiPending"},   {2, "PendingSubmit"}, {3, "PreSubmitted"}, {4, "Submitted"}, {5, "PendingCancel"},
      {6, "PreCancelled"}, {7, "ApiCancelled"}, {8, "Cancelled"},     {9, "Filled"},       {10, "Inactive"}, {11, "Unknown"}};
  EXPECT_EQ(statuses, expected);
  const auto actions = AllEnumNames<OrderAction>([](OrderAction a) { return ToString(a); });
  EXPECT_EQ(actions.size(), 18u);
  std::set<std::string> unique;
  for (const auto& [v, n] : actions) unique.insert(n);
  EXPECT_EQ(unique.size(), actions.size());
  EXPECT_EQ(ToString(OrderAction::StartAckTimer), "StartAckTimer");
  EXPECT_EQ(ToString(OrderAction::IgnoreDuplicate), "IgnoreDuplicate");
}

TEST(Unit_OMS_02, T95_UnknownInputKindRejected) {
  Trace({.req = "OMS-02", .type = 'U'});
  OrderRecord r = Rec(OrderStatus::Submitted);
  OrderInput in;
  in.kind = static_cast<OrderInputKind>(200);  // 越界的输入类别（例如持久化数据损坏）
  const auto t = OrderStateMachine::Apply(r, in);
  ASSERT_FALSE(t.ok());
  EXPECT_EQ(t.error().code, ErrorCode::IllegalOrderInput);
  EXPECT_EQ(r.status, OrderStatus::Submitted);
}
