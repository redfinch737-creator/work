/// @file OMS_02_OrderStateMachineTest.cpp
/// @brief §4.4 订单状态转换表逐行测试（OMS-02，验收在 P3a；按 p0-worklist 建议 P0 先写）：每行至少 1 个测试，断言状态机返回的命中行号
///        TransitionResult::tableRow；另按 06-p0-clarifications Q-19 为表外组合各写 1 个测试（T30..T37）。

#include <gtest/gtest.h>

#include <algorithm>
#include <initializer_list>

#include "TestHelpers.h"
#include "Trace.h"
#include "domain/order/OrderStateMachine.h"

using namespace ts;
using namespace ts::testing;

namespace {

constexpr OrderId kId = 1001;

OrderRecord Rec(OrderStatus st, Side side = Side::Buy, std::int64_t qty = 100, std::int64_t filled = 0) {
  OrderRecord r;
  r.orderId = kId;
  r.instrument = Con(900000101);
  r.side = side;
  r.source = OrderSource::Rebalance;
  r.totalQty = Shares(qty);
  r.filledQty = Shares(filled);
  r.status = st;
  r.params.totalShares = qty;
  r.params.limitPrice = Px(100);
  return r;
}

ExecutionReport Exec(std::string execId, std::int64_t shares, OrderId orderId = kId) {
  ExecutionReport e;
  e.execId = std::move(execId);
  e.orderId = orderId;
  e.instrument = Con(900000101);
  e.side = Side::Buy;
  e.shares = Shares(shares);
  e.price = Px(100);
  e.time = Utc(2026, 3, 9, 15, 0);
  e.account = "DU0000001";
  return e;
}

OrderInput In(OrderInputKind k) {
  OrderInput i;
  i.kind = k;
  return i;
}
OrderInput StatusIn(OrderStatus s, bool atClose = false) {
  OrderInput i = In(OrderInputKind::BrokerStatus);
  i.brokerStatus = s;
  i.atSessionClose = atClose;
  return i;
}
OrderInput ExecIn(ExecutionReport e) {
  OrderInput i = In(OrderInputKind::Execution);
  i.execution = std::move(e);
  return i;
}

TransitionResult Apply(OrderRecord& r, const OrderInput& in) {
  const auto t = OrderStateMachine::Apply(r, in);
  EXPECT_TRUE(t.ok()) << (t.ok() ? "" : t.error().message);
  return t.ok() ? t.value() : TransitionResult{};
}

bool Has(const TransitionResult& t, OrderAction a) { return std::find(t.actions.begin(), t.actions.end(), a) != t.actions.end(); }

void ExpectRow(const TransitionResult& t, int row, OrderStatus from, OrderStatus to) {
  EXPECT_EQ(t.tableRow, row);
  EXPECT_EQ(t.from, from);
  EXPECT_EQ(t.to, to);
  EXPECT_TRUE(t.legal);
}

const std::initializer_list<OrderStatus> kWorking = {OrderStatus::ApiPending, OrderStatus::PendingSubmit, OrderStatus::PreSubmitted,
                                                     OrderStatus::Submitted};
const std::initializer_list<OrderStatus> kTerminal = {OrderStatus::Filled, OrderStatus::Cancelled, OrderStatus::ApiCancelled,
                                                      OrderStatus::Inactive};

#define TS_OMS_TRACE(rowtext) Trace({.req = "OMS-02", .ac = "OMS-02.AC1", .rule = rowtext, .type = 'U'})

}  // namespace

TEST(Unit_OMS_02, T00_WorkingAndTerminalSets) {
  TS_OMS_TRACE("§4.4 状态说明");
  for (const auto s : kWorking) EXPECT_TRUE(IsWorking(s)) << ToString(s);
  for (const auto s : kTerminal) EXPECT_TRUE(IsTerminal(s)) << ToString(s);
  for (const auto s : {OrderStatus::Created, OrderStatus::PendingCancel, OrderStatus::PreCancelled, OrderStatus::Unknown}) {
    EXPECT_FALSE(IsWorking(s)) << ToString(s);
    EXPECT_FALSE(IsTerminal(s)) << ToString(s);
  }
  const auto p = ParseBrokerOrderStatus("PreSubmitted");
  ASSERT_TRUE(p.ok());
  EXPECT_EQ(p.value(), OrderStatus::PreSubmitted);
  EXPECT_EQ(ParseBrokerOrderStatus("Bogus").code(), ErrorCode::ParseError);
}

TEST(Unit_OMS_02, T01_Row1_CreatedSendSucceeded) {
  TS_OMS_TRACE("§4.4#1");
  auto r = Rec(OrderStatus::Created);
  const auto t = Apply(r, In(OrderInputKind::SendSucceeded));
  ExpectRow(t, 1, OrderStatus::Created, OrderStatus::PendingSubmit);
  EXPECT_TRUE(Has(t, OrderAction::StartAckTimer));
  EXPECT_EQ(r.status, OrderStatus::PendingSubmit);
}

TEST(Unit_OMS_02, T02_Row2_CreatedLocalAbort) {
  TS_OMS_TRACE("§4.4#2");
  auto r = Rec(OrderStatus::Created);
  const auto t = Apply(r, In(OrderInputKind::LocalAbort));
  ExpectRow(t, 2, OrderStatus::Created, OrderStatus::Cancelled);
  EXPECT_TRUE(Has(t, OrderAction::Log));
  EXPECT_TRUE(Has(t, OrderAction::MarkPlanItemFailed));
}

TEST(Unit_OMS_02, T03_Row3_PendingSubmitApiPending) {
  TS_OMS_TRACE("§4.4#3");
  auto r = Rec(OrderStatus::PendingSubmit);
  ExpectRow(Apply(r, StatusIn(OrderStatus::ApiPending)), 3, OrderStatus::PendingSubmit, OrderStatus::ApiPending);
}

TEST(Unit_OMS_02, T04_Row4_PreSubmittedStopsAckTimer) {
  TS_OMS_TRACE("§4.4#4");
  for (const auto from : {OrderStatus::PendingSubmit, OrderStatus::ApiPending}) {
    auto r = Rec(from);
    const auto t = Apply(r, StatusIn(OrderStatus::PreSubmitted));
    ExpectRow(t, 4, from, OrderStatus::PreSubmitted);
    EXPECT_TRUE(Has(t, OrderAction::StopAckTimer));
  }
}

TEST(Unit_OMS_02, T05_Row5_SubmittedStopsAckTimer) {
  TS_OMS_TRACE("§4.4#5");
  for (const auto from : {OrderStatus::PendingSubmit, OrderStatus::ApiPending, OrderStatus::PreSubmitted}) {
    auto r = Rec(from);
    const auto t = Apply(r, StatusIn(OrderStatus::Submitted));
    ExpectRow(t, 5, from, OrderStatus::Submitted);
    EXPECT_TRUE(Has(t, OrderAction::StopAckTimer));
  }
}

TEST(Unit_OMS_02, T06_Row6_AckTimeoutToUnknown) {
  TS_OMS_TRACE("§4.4#6");
  auto r = Rec(OrderStatus::PendingSubmit);
  const auto t = Apply(r, In(OrderInputKind::AckTimeout));
  ExpectRow(t, 6, OrderStatus::PendingSubmit, OrderStatus::Unknown);
  EXPECT_TRUE(Has(t, OrderAction::QueryOpenOrdersAndExecutions));
  EXPECT_TRUE(Has(t, OrderAction::BlockSymbolAutoOrders));
}

TEST(Unit_OMS_02, T07_Row7_UnknownQueryFound) {
  TS_OMS_TRACE("§4.4#7");
  auto r = Rec(OrderStatus::Unknown);
  OrderInput q = In(OrderInputKind::QueryResult);
  q.queryFound = true;
  q.queryAttempt = 1;
  q.brokerStatus = OrderStatus::Submitted;
  const auto t = Apply(r, q);
  ExpectRow(t, 7, OrderStatus::Unknown, OrderStatus::Submitted);
  EXPECT_TRUE(Has(t, OrderAction::UnblockSymbolAutoOrders));
}

TEST(Unit_OMS_02, T08_Row8_UnknownNotFoundTwice) {
  // Q-19 第 7 条：第 1 次未找到 → 保持 Unknown；第 2 次仍未找到 → 第 8 行
  TS_OMS_TRACE("§4.4#8");
  auto r = Rec(OrderStatus::Unknown);
  OrderInput q = In(OrderInputKind::QueryResult);
  q.queryFound = false;
  q.queryAttempt = 1;
  auto t = Apply(r, q);
  EXPECT_EQ(t.to, OrderStatus::Unknown);
  EXPECT_TRUE(t.legal);
  EXPECT_FALSE(Has(t, OrderAction::UnblockSymbolAutoOrders));
  q.queryAttempt = 2;
  t = Apply(r, q);
  ExpectRow(t, 8, OrderStatus::Unknown, OrderStatus::Cancelled);
  EXPECT_TRUE(Has(t, OrderAction::Alert));
  EXPECT_TRUE(Has(t, OrderAction::MarkPlanItemFailed));
  EXPECT_TRUE(Has(t, OrderAction::UnblockSymbolAutoOrders));
}

TEST(Unit_OMS_02, T09_Row9_PartialFillInWorkingState) {
  TS_OMS_TRACE("§4.4#9");
  for (const auto from : kWorking) {
    auto r = Rec(from);
    const auto t = Apply(r, ExecIn(Exec("E1", 40)));
    ExpectRow(t, 9, from, from);
    EXPECT_TRUE(Has(t, OrderAction::BookExecution));
    EXPECT_EQ(r.filledQty, Shares(40));
    EXPECT_EQ(r.executions.count("E1"), 1u);
  }
}

TEST(Unit_OMS_02, T10_Row10_FullFillOrFilledStatus) {
  TS_OMS_TRACE("§4.4#10");
  {
    auto r = Rec(OrderStatus::Submitted, Side::Buy, 100, 60);
    r.executions["E0"] = Exec("E0", 60);
    const auto t = Apply(r, ExecIn(Exec("E1", 40)));
    ExpectRow(t, 10, OrderStatus::Submitted, OrderStatus::Filled);
    EXPECT_TRUE(Has(t, OrderAction::BookExecution));
    EXPECT_TRUE(Has(t, OrderAction::MarkPlanItemDone));
    EXPECT_EQ(r.filledQty, Shares(100));
  }
  for (const auto from : {OrderStatus::PreSubmitted, OrderStatus::PendingCancel, OrderStatus::PreCancelled}) {
    auto r = Rec(from);
    OrderInput s = StatusIn(OrderStatus::Filled);
    s.brokerFilledQty = Shares(100);
    const auto t = Apply(r, s);
    ExpectRow(t, 10, from, OrderStatus::Filled);
    EXPECT_TRUE(Has(t, OrderAction::MarkPlanItemDone));
    EXPECT_EQ(r.filledQty, Shares(0)) << "成交数量以 execDetails 为准，orderStatus 只用于状态";
  }
}

TEST(Unit_OMS_02, T11_Row11_CancelRequested) {
  TS_OMS_TRACE("§4.4#11");
  for (const auto from : {OrderStatus::PreSubmitted, OrderStatus::Submitted}) {
    auto r = Rec(from);
    const auto t = Apply(r, In(OrderInputKind::CancelRequested));
    ExpectRow(t, 11, from, OrderStatus::PendingCancel);
    EXPECT_TRUE(Has(t, OrderAction::StartCancelTimer));
  }
}

TEST(Unit_OMS_02, T12_Row12_PendingCancelToPreCancelled) {
  TS_OMS_TRACE("§4.4#12");
  auto r = Rec(OrderStatus::PendingCancel);
  ExpectRow(Apply(r, StatusIn(OrderStatus::PreCancelled)), 12, OrderStatus::PendingCancel, OrderStatus::PreCancelled);
}

TEST(Unit_OMS_02, T13_Row13_CancelConfirmedRestoresProtectionForSell) {
  TS_OMS_TRACE("§4.4#13");
  for (const auto from : {OrderStatus::PendingCancel, OrderStatus::PreCancelled}) {
    auto r = Rec(from, Side::Sell, 100, 30);
    const auto t = Apply(r, StatusIn(OrderStatus::Cancelled));
    ExpectRow(t, 13, from, OrderStatus::Cancelled);
    EXPECT_TRUE(Has(t, OrderAction::RestoreProtectiveQty));
    EXPECT_TRUE(Has(t, OrderAction::UpdatePlanRemaining));
    EXPECT_FALSE(Has(t, OrderAction::Alert));
  }
  auto buy = Rec(OrderStatus::PendingCancel, Side::Buy);
  const auto t = Apply(buy, StatusIn(OrderStatus::Cancelled));
  EXPECT_EQ(t.tableRow, 13);
  EXPECT_FALSE(Has(t, OrderAction::RestoreProtectiveQty)) << "买单没有要加回的保护单";
}

TEST(Unit_OMS_02, T14_Row14_FillDuringCancelIsBooked) {
  TS_OMS_TRACE("§4.4#14");
  for (const auto from : {OrderStatus::PendingCancel, OrderStatus::PreCancelled}) {
    auto r = Rec(from);
    const auto t = Apply(r, ExecIn(Exec("E9", 20)));
    ExpectRow(t, 14, from, from);
    EXPECT_TRUE(Has(t, OrderAction::BookExecution));
    EXPECT_EQ(r.filledQty, Shares(20));
  }
}

TEST(Unit_OMS_02, T15_Row15_CancelRejectedFollowsBrokerState) {
  TS_OMS_TRACE("§4.4#15");
  for (const auto latest : {OrderStatus::Submitted, OrderStatus::Filled}) {
    auto r = Rec(OrderStatus::PendingCancel);
    OrderInput in = In(OrderInputKind::CancelRejected);
    in.errorCode = 161;
    in.brokerStatus = latest;
    const auto t = Apply(r, in);
    ExpectRow(t, 15, OrderStatus::PendingCancel, latest);
    EXPECT_TRUE(Has(t, OrderAction::Log));
    EXPECT_FALSE(Has(t, OrderAction::Alert)) << "只记录不报错";
  }
}

TEST(Unit_OMS_02, T16_Row16_CancelTimeoutToUnknown) {
  TS_OMS_TRACE("§4.4#16");
  auto r = Rec(OrderStatus::PendingCancel);
  const auto t = Apply(r, In(OrderInputKind::CancelTimeout));
  ExpectRow(t, 16, OrderStatus::PendingCancel, OrderStatus::Unknown);
  EXPECT_TRUE(Has(t, OrderAction::QueryOpenOrdersAndExecutions));
}

TEST(Unit_OMS_02, T17_Row17_ApiCancelledFromNonTerminal) {
  // 06 C-02：第 17 行"任一非终态" = 除 Created 外的非终态（含 Unknown，离开 Unknown 附加 UnblockSymbolAutoOrders）
  TS_OMS_TRACE("§4.4#17");
  for (const auto from : {OrderStatus::ApiPending, OrderStatus::PendingSubmit, OrderStatus::PreSubmitted, OrderStatus::Submitted,
                          OrderStatus::PendingCancel, OrderStatus::PreCancelled}) {
    auto r = Rec(from, Side::Sell);
    const auto t = Apply(r, StatusIn(OrderStatus::ApiCancelled));
    ExpectRow(t, 17, from, OrderStatus::ApiCancelled);
    EXPECT_TRUE(Has(t, OrderAction::RestoreProtectiveQty));
    EXPECT_TRUE(Has(t, OrderAction::UpdatePlanRemaining));
  }
  {
    auto r = Rec(OrderStatus::Unknown, Side::Sell);
    const auto t = Apply(r, StatusIn(OrderStatus::ApiCancelled));
    ExpectRow(t, 17, OrderStatus::Unknown, OrderStatus::ApiCancelled);
    EXPECT_TRUE(Has(t, OrderAction::UnblockSymbolAutoOrders));
    EXPECT_TRUE(Has(t, OrderAction::RestoreProtectiveQty));
  }
  {
    auto r = Rec(OrderStatus::Created, Side::Sell);
    const auto t = Apply(r, StatusIn(OrderStatus::ApiCancelled));
    EXPECT_EQ(t.tableRow, 0);
    EXPECT_FALSE(t.legal);
    EXPECT_EQ(t.to, OrderStatus::Created);
    EXPECT_EQ(r.status, OrderStatus::Created);
    EXPECT_TRUE(Has(t, OrderAction::Alert));
  }
}

TEST(Unit_OMS_02, T18_Row18_BrokerRejectOrInactive) {
  TS_OMS_TRACE("§4.4#18");
  for (const auto from : {OrderStatus::PendingSubmit, OrderStatus::Submitted, OrderStatus::PendingCancel}) {
    auto r = Rec(from, Side::Sell);
    OrderInput rej = In(OrderInputKind::BrokerReject);
    rej.errorCode = 201;
    const auto t = Apply(r, rej);
    ExpectRow(t, 18, from, OrderStatus::Inactive);
    EXPECT_TRUE(Has(t, OrderAction::Alert));
    EXPECT_TRUE(Has(t, OrderAction::MarkPlanItemFailed));
    EXPECT_TRUE(Has(t, OrderAction::RestoreProtectiveQty));
  }
  auto r = Rec(OrderStatus::Submitted);
  const auto t = Apply(r, StatusIn(OrderStatus::Inactive));
  ExpectRow(t, 18, OrderStatus::Submitted, OrderStatus::Inactive);
  EXPECT_TRUE(Has(t, OrderAction::Alert));
  // 06 C-02：Unknown 收到拒单 → 第 18 行并解除禁令；Created 收到拒单 → 非法（行号 0、状态不变）
  OrderInput rej = In(OrderInputKind::BrokerReject);
  rej.errorCode = 201;
  {
    auto u = Rec(OrderStatus::Unknown, Side::Sell);
    const auto tu = Apply(u, rej);
    ExpectRow(tu, 18, OrderStatus::Unknown, OrderStatus::Inactive);
    EXPECT_TRUE(Has(tu, OrderAction::UnblockSymbolAutoOrders));
    EXPECT_TRUE(Has(tu, OrderAction::MarkPlanItemFailed));
  }
  {
    auto c = Rec(OrderStatus::Created);
    const auto tc = Apply(c, rej);
    EXPECT_EQ(tc.tableRow, 0);
    EXPECT_FALSE(tc.legal);
    EXPECT_EQ(c.status, OrderStatus::Created);
  }
}

TEST(Unit_OMS_02, T19_Row19_WarningAddsFlagInAnyState) {
  TS_OMS_TRACE("§4.4#19");
  for (const auto from : {OrderStatus::Submitted, OrderStatus::PendingCancel, OrderStatus::Filled, OrderStatus::Unknown}) {
    auto r = Rec(from);
    OrderInput w = In(OrderInputKind::Warning);
    w.errorCode = 399;
    const auto t = Apply(r, w);
    ExpectRow(t, 19, from, from);
    EXPECT_TRUE(Has(t, OrderAction::AddWarningFlag));
    EXPECT_TRUE(Has(t, OrderAction::Alert));
    EXPECT_TRUE(r.warning);
  }
}

TEST(Unit_OMS_02, T20_Row20_BrokerChangedParamsAreRecorded) {
  TS_OMS_TRACE("§4.4#20");
  auto r = Rec(OrderStatus::Submitted);
  OrderInput in = In(OrderInputKind::ParamsChanged);
  in.newParams = BrokerOrderParams{100, Px(101), std::nullopt};
  const auto t = Apply(r, in);
  ExpectRow(t, 20, OrderStatus::Submitted, OrderStatus::Submitted);
  EXPECT_TRUE(Has(t, OrderAction::RecordNewParams));
  EXPECT_EQ(r.params.limitPrice, std::optional<Price>(Px(101))) << "记录新参数，不改回";
}

TEST(Unit_OMS_02, T21_Row21_SocketDisconnectMarksPendingVerification) {
  TS_OMS_TRACE("§4.4#21");
  for (const auto from : kWorking) {
    auto r = Rec(from);
    const auto t = Apply(r, In(OrderInputKind::SocketDisconnected));
    ExpectRow(t, 21, from, from);
    EXPECT_TRUE(Has(t, OrderAction::MarkPendingVerification));
    EXPECT_TRUE(r.pendingVerification);
  }
}

TEST(Unit_OMS_02, T22_Row22_DayOrderCancelledAtCloseIsNormal) {
  TS_OMS_TRACE("§4.4#22");
  for (const auto from : kWorking) {
    auto r = Rec(from, Side::Sell);
    const auto t = Apply(r, StatusIn(OrderStatus::Cancelled, /*atClose=*/true));
    ExpectRow(t, 22, from, OrderStatus::Cancelled);
    EXPECT_TRUE(Has(t, OrderAction::UpdatePlanRemaining));
    EXPECT_FALSE(Has(t, OrderAction::Alert)) << "正常终结，不告警";
  }
}

TEST(Unit_OMS_02, T23_Row23_LateFillAfterCancelIsBookedWithAlert) {
  TS_OMS_TRACE("§4.4#23");
  for (const auto from : {OrderStatus::Cancelled, OrderStatus::ApiCancelled}) {
    auto r = Rec(from, Side::Buy, 100, 30);
    r.executions["E0"] = Exec("E0", 30);
    const auto t = Apply(r, ExecIn(Exec("E-late", 10)));
    ExpectRow(t, 23, from, from);
    EXPECT_TRUE(Has(t, OrderAction::BookExecution));
    EXPECT_TRUE(Has(t, OrderAction::Alert));
    EXPECT_TRUE(Has(t, OrderAction::UpdatePlanRemaining));
    EXPECT_EQ(r.filledQty, Shares(40));
    EXPECT_EQ(r.status, from) << "保持终态";
  }
}

TEST(Unit_OMS_02, T24_Row24_InactiveThenWorkingStatus) {
  TS_OMS_TRACE("§4.4#24");
  auto r = Rec(OrderStatus::Inactive);
  const auto t = Apply(r, StatusIn(OrderStatus::Submitted));
  ExpectRow(t, 24, OrderStatus::Inactive, OrderStatus::Submitted);
  EXPECT_TRUE(Has(t, OrderAction::Alert));
}

TEST(Unit_OMS_02, T25_Row25_FilledNeverRegresses) {
  TS_OMS_TRACE("§4.4#25");
  for (const auto msg : {OrderStatus::Submitted, OrderStatus::Cancelled, OrderStatus::PreSubmitted}) {
    auto r = Rec(OrderStatus::Filled, Side::Buy, 100, 100);
    const auto t = Apply(r, StatusIn(msg));
    EXPECT_EQ(t.tableRow, 25);
    EXPECT_FALSE(t.legal);
    EXPECT_EQ(t.to, OrderStatus::Filled);
    EXPECT_EQ(r.status, OrderStatus::Filled);
    EXPECT_TRUE(Has(t, OrderAction::Alert));
  }
}

TEST(Unit_OMS_02, T26_Row26_DuplicateTerminalStatusIgnored) {
  TS_OMS_TRACE("§4.4#26");
  for (const auto st : kTerminal) {
    auto r = Rec(st);
    const auto t = Apply(r, StatusIn(st));
    ExpectRow(t, 26, st, st);
    EXPECT_TRUE(Has(t, OrderAction::IgnoreDuplicate));
    EXPECT_FALSE(Has(t, OrderAction::Alert));
  }
}

TEST(Unit_OMS_02, T27_Row27_DuplicateExecIdIgnored) {
  TS_OMS_TRACE("§4.4#27");
  for (const auto st : {OrderStatus::Submitted, OrderStatus::PendingCancel, OrderStatus::Cancelled}) {
    auto r = Rec(st, Side::Buy, 100, 40);
    r.executions["E1"] = Exec("E1", 40);
    const auto t = Apply(r, ExecIn(Exec("E1", 40)));
    ExpectRow(t, 27, st, st);
    EXPECT_TRUE(Has(t, OrderAction::IgnoreDuplicate));
    EXPECT_FALSE(Has(t, OrderAction::BookExecution));
    EXPECT_EQ(r.filledQty, Shares(40)) << "只反映一次";
    EXPECT_EQ(r.executions.size(), 1u);
  }
}

TEST(Unit_OMS_02, T28_Row28_ExecutionCorrectionReplacesAndKeepsOriginal) {
  TS_OMS_TRACE("§4.4#28");
  auto r = Rec(OrderStatus::Submitted, Side::Buy, 100, 40);
  r.executions["E1"] = Exec("E1", 40);
  auto corr = Exec("E1.c", 35);
  corr.correctsExecId = "E1";
  OrderInput in = In(OrderInputKind::ExecutionCorrection);
  in.execution = corr;
  const auto t = Apply(r, in);
  ExpectRow(t, 28, OrderStatus::Submitted, OrderStatus::Submitted);
  EXPECT_TRUE(Has(t, OrderAction::ReplaceExecution));
  EXPECT_EQ(r.filledQty, Shares(35)) << "持仓只反映一次（按更正后）";
  EXPECT_EQ(r.executions.count("E1.c"), 1u);
  EXPECT_EQ(r.executions.count("E1"), 0u);
  ASSERT_EQ(r.supersededExecutions.count("E1"), 1u) << "保留原值";
  EXPECT_EQ(r.supersededExecutions.at("E1").shares, Shares(40));
}

TEST(Unit_OMS_02, T29_Row29_NoNewAutoOrderWhileSymbolHasUnknownOrder) {
  TS_OMS_TRACE("§4.4#29");
  EXPECT_TRUE(OrderStateMachine::CheckNewAutoOrderAllowed({Rec(OrderStatus::Submitted), Rec(OrderStatus::Filled)}).ok());
  EXPECT_TRUE(OrderStateMachine::CheckNewAutoOrderAllowed({}).ok());
  EXPECT_EQ(OrderStateMachine::CheckNewAutoOrderAllowed({Rec(OrderStatus::Submitted), Rec(OrderStatus::Unknown)}).code(),
            ErrorCode::OrderStateUnknown);
}

// ---------------------------------------------------------------- Q-19 表外组合（各 1 个测试）
TEST(Unit_OMS_02, T30_Q19_FillInUnknownIsBookedWithAlert) {
  // Q-19 第 1 条：成交永不丢——Unknown 期间收到 execDetails 50 股（订单 100）→ 记账 + 告警，仍 Unknown（06 C-02：行号 0）
  TS_OMS_TRACE("§4.4 表外（Q-19#1）");
  auto r = Rec(OrderStatus::Unknown);
  const auto t = Apply(r, ExecIn(Exec("E1", 50)));
  EXPECT_EQ(t.tableRow, 0);
  EXPECT_TRUE(t.legal);
  EXPECT_EQ(t.to, OrderStatus::Unknown);
  EXPECT_TRUE(Has(t, OrderAction::BookExecution));
  EXPECT_TRUE(Has(t, OrderAction::Alert));
  EXPECT_EQ(r.filledQty, Shares(50));
}

TEST(Unit_OMS_02, T31_Q19_FillCompletingUnknownOrderGoesFilled) {
  TS_OMS_TRACE("§4.4 表外（Q-19#1）");
  auto r = Rec(OrderStatus::Unknown);
  const auto t = Apply(r, ExecIn(Exec("E1", 100)));
  EXPECT_EQ(t.tableRow, 10);  // 06 C-02："同第 10 行"
  EXPECT_TRUE(t.legal);
  EXPECT_EQ(t.to, OrderStatus::Filled);
  EXPECT_TRUE(Has(t, OrderAction::BookExecution));
  EXPECT_TRUE(Has(t, OrderAction::MarkPlanItemDone));
  EXPECT_TRUE(Has(t, OrderAction::UnblockSymbolAutoOrders));
  EXPECT_TRUE(Has(t, OrderAction::Alert));
}

TEST(Unit_OMS_02, T32_Q19_FillInCreatedIsBookedWithAlert) {
  TS_OMS_TRACE("§4.4 表外（Q-19#1）");
  auto r = Rec(OrderStatus::Created);
  const auto t = Apply(r, ExecIn(Exec("E1", 10)));
  EXPECT_EQ(t.tableRow, 0);  // 06 C-02：合法的表外例外
  EXPECT_TRUE(t.legal);
  EXPECT_TRUE(Has(t, OrderAction::BookExecution));
  EXPECT_TRUE(Has(t, OrderAction::Alert));
  EXPECT_EQ(r.filledQty, Shares(10));
  EXPECT_EQ(r.status, OrderStatus::Created);
}

TEST(Unit_OMS_02, T33_Q19_BrokerInitiatedCancelOutsideCloseAlerts) {
  // Q-19 第 2、6 条：工作状态收到 Cancelled 且不是收盘撤销 → Cancelled + 告警 + 动作同第 13 行
  TS_OMS_TRACE("§4.4 表外（Q-19#2）");
  auto r = Rec(OrderStatus::Submitted, Side::Sell);
  const auto t = Apply(r, StatusIn(OrderStatus::Cancelled, /*atClose=*/false));
  EXPECT_EQ(t.tableRow, 13);  // 06 C-02："动作同第 13 行"
  EXPECT_TRUE(t.legal);
  EXPECT_EQ(t.to, OrderStatus::Cancelled);
  EXPECT_TRUE(Has(t, OrderAction::Alert));
  EXPECT_TRUE(Has(t, OrderAction::RestoreProtectiveQty));
  EXPECT_TRUE(Has(t, OrderAction::UpdatePlanRemaining));
}

TEST(Unit_OMS_02, T34_Q19_PreCancelledCancelRejectedSameAsRow15) {
  TS_OMS_TRACE("§4.4 表外（Q-19#3）→ #15");
  auto r = Rec(OrderStatus::PreCancelled);
  OrderInput in = In(OrderInputKind::CancelRejected);
  in.errorCode = 10148;
  in.brokerStatus = OrderStatus::Filled;
  const auto t = Apply(r, in);
  ExpectRow(t, 15, OrderStatus::PreCancelled, OrderStatus::Filled);
  EXPECT_TRUE(Has(t, OrderAction::Log));
}

TEST(Unit_OMS_02, T35_Q19_UnknownReceivingStatusSameAsRow7) {
  TS_OMS_TRACE("§4.4 表外（Q-19#4）→ #7");
  auto r = Rec(OrderStatus::Unknown);
  const auto t = Apply(r, StatusIn(OrderStatus::Submitted));
  ExpectRow(t, 7, OrderStatus::Unknown, OrderStatus::Submitted);
  EXPECT_TRUE(Has(t, OrderAction::UnblockSymbolAutoOrders));
}

TEST(Unit_OMS_02, T36_Q19_OtherUnlistedCombinationsAreIllegal) {
  TS_OMS_TRACE("§4.4 表外（Q-19#5）");
  {
    auto r = Rec(OrderStatus::Created);
    const auto t = Apply(r, StatusIn(OrderStatus::Submitted));
    EXPECT_EQ(t.tableRow, 0);
    EXPECT_FALSE(t.legal);
    EXPECT_EQ(t.to, OrderStatus::Created);
    EXPECT_TRUE(Has(t, OrderAction::Alert));
    EXPECT_EQ(r.status, OrderStatus::Created);
  }
  {
    auto r = Rec(OrderStatus::Cancelled);
    const auto t = Apply(r, StatusIn(OrderStatus::Submitted));
    EXPECT_EQ(t.tableRow, 0);
    EXPECT_FALSE(t.legal);
    EXPECT_EQ(r.status, OrderStatus::Cancelled);
  }
  {
    auto r = Rec(OrderStatus::Submitted);
    const auto t = Apply(r, In(OrderInputKind::SendSucceeded));
    EXPECT_EQ(t.tableRow, 0);
    EXPECT_FALSE(t.legal);
  }
}

TEST(Unit_OMS_02, T37_InvalidInputsRejectedAndRecordUnchanged) {
  TS_OMS_TRACE("§4.4 输入校验");
  const auto check = [](OrderRecord r, const OrderInput& in) {
    const OrderRecord before = r;
    const auto t = OrderStateMachine::Apply(r, in);
    ASSERT_FALSE(t.ok());
    EXPECT_EQ(t.error().code, ErrorCode::IllegalOrderInput);
    EXPECT_EQ(r.status, before.status);
    EXPECT_EQ(r.filledQty, before.filledQty);
  };
  check(Rec(OrderStatus::Submitted), ExecIn(Exec("E1", 0)));                // 成交股数 ≤ 0
  check(Rec(OrderStatus::Submitted), ExecIn(Exec("E1", 10, 9999)));          // 成交属于别的订单
  check(Rec(OrderStatus::Submitted, Side::Buy, 100, 90), ExecIn(Exec("E2", 20)));  // 累计超过订单量
  check(Rec(OrderStatus::Submitted), In(OrderInputKind::Execution));          // 缺 execution
  check(Rec(OrderStatus::Submitted), In(OrderInputKind::BrokerStatus));       // 缺 brokerStatus
}

// ================================================================ P0 修复轮（07 §2.3，A4-15..A4-17 / D-05）
TEST(Unit_OMS_02, T38_Row11_CancelRequestedOutsidePreSubmittedOrSubmittedIsIllegal) {
  // A4-15（M:OMS-15、06 Q-19#5）：第 11 行只列 PreSubmitted / Submitted；PendingSubmit、ApiPending 收到"本系统发出撤单"
  // 是表外组合 → legal = false、tableRow = 0、状态不变（含告警）
  TS_OMS_TRACE("§4.4#11 反例（Q-19#5）");
  for (const auto from : {OrderStatus::PendingSubmit, OrderStatus::ApiPending}) {
    auto r = Rec(from);
    const auto t = Apply(r, In(OrderInputKind::CancelRequested));
    EXPECT_FALSE(t.legal) << ToString(from);
    EXPECT_EQ(t.tableRow, 0) << ToString(from);
    EXPECT_EQ(t.to, from) << ToString(from);
    EXPECT_EQ(r.status, from) << ToString(from);
    EXPECT_FALSE(Has(t, OrderAction::StartCancelTimer)) << ToString(from);
    EXPECT_TRUE(Has(t, OrderAction::Alert)) << ToString(from);
  }
}

TEST(Unit_OMS_02, T39_Row18_OrderStatusInactiveMarksPlanItemFailed) {
  // A4-16（M:OMS-18）：工作状态 / PendingCancel / PreCancelled 收到 orderStatus = Inactive → 第 18 行：
  // 动作含 MarkPlanItemFailed 与 Alert；卖单另含 RestoreProtectiveQty，买单不含
  TS_OMS_TRACE("§4.4#18（orderStatus = Inactive）");
  for (const auto from : {OrderStatus::ApiPending, OrderStatus::PendingSubmit, OrderStatus::PreSubmitted, OrderStatus::Submitted,
                          OrderStatus::PendingCancel, OrderStatus::PreCancelled}) {
    for (const auto side : {Side::Sell, Side::Buy}) {
      auto r = Rec(from, side, 100, 30);
      const auto t = Apply(r, StatusIn(OrderStatus::Inactive));
      ExpectRow(t, 18, from, OrderStatus::Inactive);
      EXPECT_TRUE(Has(t, OrderAction::MarkPlanItemFailed)) << ToString(from);
      EXPECT_TRUE(Has(t, OrderAction::Alert)) << ToString(from);
      EXPECT_EQ(Has(t, OrderAction::RestoreProtectiveQty), side == Side::Sell) << ToString(from);
      EXPECT_EQ(r.status, OrderStatus::Inactive);
    }
  }
}

TEST(Unit_OMS_02, T40_PendingCancelCancelledAtCloseIsRow13NotRow22) {
  // A4-17（M:OMS-01）：第 22 行只适用于工作状态。PendingCancel / PreCancelled 收到 Cancelled，即使 atSessionClose = true，
  // 也按第 13 行处理（撤单确认）：卖单动作含 RestoreProtectiveQty、UpdatePlanRemaining，不告警
  TS_OMS_TRACE("§4.4#13,§4.4#22");
  for (const auto from : {OrderStatus::PendingCancel, OrderStatus::PreCancelled}) {
    auto r = Rec(from, Side::Sell, 100, 30);
    const auto t = Apply(r, StatusIn(OrderStatus::Cancelled, /*atClose=*/true));
    ExpectRow(t, 13, from, OrderStatus::Cancelled);
    EXPECT_TRUE(Has(t, OrderAction::RestoreProtectiveQty)) << ToString(from);
    EXPECT_TRUE(Has(t, OrderAction::UpdatePlanRemaining)) << ToString(from);
    EXPECT_FALSE(Has(t, OrderAction::Alert)) << ToString(from);
  }
}
