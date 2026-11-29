#include "domain/order/OrderStateMachine.h"

#include <array>
#include <string>

namespace ts {

std::string_view ToString(OrderStatus s) noexcept {
  switch (s) {
    case OrderStatus::Created: return "Created";
    case OrderStatus::ApiPending: return "ApiPending";
    case OrderStatus::PendingSubmit: return "PendingSubmit";
    case OrderStatus::PreSubmitted: return "PreSubmitted";
    case OrderStatus::Submitted: return "Submitted";
    case OrderStatus::PendingCancel: return "PendingCancel";
    case OrderStatus::PreCancelled: return "PreCancelled";
    case OrderStatus::ApiCancelled: return "ApiCancelled";
    case OrderStatus::Cancelled: return "Cancelled";
    case OrderStatus::Filled: return "Filled";
    case OrderStatus::Inactive: return "Inactive";
    case OrderStatus::Unknown: return "Unknown";
  }
  return "?";
}

std::string_view ToString(OrderAction a) noexcept {
  switch (a) {
    case OrderAction::StartAckTimer: return "StartAckTimer";
    case OrderAction::StopAckTimer: return "StopAckTimer";
    case OrderAction::StartCancelTimer: return "StartCancelTimer";
    case OrderAction::QueryOpenOrdersAndExecutions: return "QueryOpenOrdersAndExecutions";
    case OrderAction::BlockSymbolAutoOrders: return "BlockSymbolAutoOrders";
    case OrderAction::UnblockSymbolAutoOrders: return "UnblockSymbolAutoOrders";
    case OrderAction::BookExecution: return "BookExecution";
    case OrderAction::ReplaceExecution: return "ReplaceExecution";
    case OrderAction::MarkPlanItemFailed: return "MarkPlanItemFailed";
    case OrderAction::MarkPlanItemDone: return "MarkPlanItemDone";
    case OrderAction::UpdatePlanRemaining: return "UpdatePlanRemaining";
    case OrderAction::RestoreProtectiveQty: return "RestoreProtectiveQty";
    case OrderAction::Alert: return "Alert";
    case OrderAction::AddWarningFlag: return "AddWarningFlag";
    case OrderAction::RecordNewParams: return "RecordNewParams";
    case OrderAction::MarkPendingVerification: return "MarkPendingVerification";
    case OrderAction::Log: return "Log";
    case OrderAction::IgnoreDuplicate: return "IgnoreDuplicate";
  }
  return "?";
}

Result<OrderStatus> ParseBrokerOrderStatus(std::string_view text) {
  // 券商只会发 IBKR 状态；Created / Unknown 是本地状态，不接受
  constexpr std::array kBrokerStatuses = {OrderStatus::ApiPending,   OrderStatus::PendingSubmit, OrderStatus::PreSubmitted,
                                          OrderStatus::Submitted,    OrderStatus::PendingCancel, OrderStatus::PreCancelled,
                                          OrderStatus::ApiCancelled, OrderStatus::Cancelled,     OrderStatus::Filled,
                                          OrderStatus::Inactive};
  for (const auto st : kBrokerStatuses) {
    if (ToString(st) == text) return st;
  }
  return MakeError(ErrorCode::ParseError, "unknown IBKR order status: " + std::string(text));
}

bool IsWorking(OrderStatus s) noexcept {
  return s == OrderStatus::ApiPending || s == OrderStatus::PendingSubmit || s == OrderStatus::PreSubmitted ||
         s == OrderStatus::Submitted;
}

bool IsTerminal(OrderStatus s) noexcept {
  return s == OrderStatus::Filled || s == OrderStatus::Cancelled || s == OrderStatus::ApiCancelled || s == OrderStatus::Inactive;
}

namespace {

using A = OrderAction;
using S = OrderStatus;

/// 第 9、10、14 行的"可记账的活动状态"：任一工作状态、PendingCancel、PreCancelled。
bool IsActive(S s) noexcept { return IsWorking(s) || s == S::PendingCancel || s == S::PreCancelled; }

Error Illegal(std::string what) { return MakeError(ErrorCode::IllegalOrderInput, "OrderStateMachine: " + what); }

/// 转换结果的构造器。
struct Builder {
  TransitionResult r;
  const OrderRecord& rec;

  Builder(const OrderRecord& record, int row) : rec(record) {
    r.from = record.status;
    r.to = record.status;
    r.tableRow = row;
  }
  Builder& To(S s) {
    r.to = s;
    return *this;
  }
  Builder& Do(A a) {
    r.actions.push_back(a);
    return *this;
  }
  Builder& Alert(std::string text) {
    r.actions.push_back(A::Alert);
    r.alertText = std::move(text);
    return *this;
  }
  /// 第 13、17、18 行"未成交部分加回保护单（若为卖单）"
  Builder& RestoreIfSell() {
    if (rec.side == Side::Sell) r.actions.push_back(A::RestoreProtectiveQty);
    return *this;
  }
  /// 06 C-02 通用规则：任何使订单离开 Unknown 的转换都附加 UnblockSymbolAutoOrders
  Builder& UnblockIfLeavingUnknown() {
    if (r.from == S::Unknown && r.to != S::Unknown) r.actions.push_back(A::UnblockSymbolAutoOrders);
    return *this;
  }
};

/// 合法转换：把新状态写回记录。
TransitionResult Commit(OrderRecord& rec, TransitionResult t) {
  rec.status = t.to;
  return t;
}

/// 表外非法组合（06 Q-19#5、C-02）：状态不变、告警、legal = false。第 25 行同样处理（行号 25）。
TransitionResult IllegalTransition(const OrderRecord& rec, int row, std::string what) {
  Builder b(rec, row);
  b.Alert("illegal order transition: " + what);
  b.r.legal = false;
  return b.r;
}

/// Unknown 收到 orderStatus 或查询结果"找到"（第 7、17、18 行；06 Q-19#4、C-02）。
TransitionResult FromUnknown(const OrderRecord& rec, S st, bool atSessionClose) {
  if (st == S::ApiCancelled) {
    return Builder(rec, 17).To(st).RestoreIfSell().Do(A::UpdatePlanRemaining).UnblockIfLeavingUnknown().r;
  }
  if (st == S::Inactive) {
    return Builder(rec, 18).To(st).Alert("order inactive").Do(A::MarkPlanItemFailed).RestoreIfSell().UnblockIfLeavingUnknown().r;
  }
  Builder b(rec, 7);
  b.To(st).Do(A::UnblockSymbolAutoOrders);
  if (st == S::Filled) b.Do(A::MarkPlanItemDone);
  if (st == S::Cancelled) {
    b.RestoreIfSell().Do(A::UpdatePlanRemaining);
    if (!atSessionClose) b.Alert("order cancelled by broker");
  }
  return b.r;
}

TransitionResult OnBrokerStatus(const OrderRecord& rec, S st, bool atSessionClose) {
  const S s = rec.status;
  if (s == S::Created) return IllegalTransition(rec, 0, "Created received orderStatus");  // 06 C-02
  if (IsTerminal(s)) {
    if (st == s) return Builder(rec, 26).Do(A::IgnoreDuplicate).r;
    if (s == S::Filled) return IllegalTransition(rec, 25, "Filled received non-Filled status");
    if (s == S::Inactive && IsWorking(st)) return Builder(rec, 24).To(st).Alert("Inactive order became working again (RT-16)").r;
    return IllegalTransition(rec, 0, "terminal order received a different status");
  }
  if (s == S::Unknown) return FromUnknown(rec, st, atSessionClose);
  // 以下 s ∈ 工作状态 ∪ {PendingCancel, PreCancelled}
  if (st == S::ApiCancelled) return Builder(rec, 17).To(st).RestoreIfSell().Do(A::UpdatePlanRemaining).r;
  if (st == S::Inactive) return Builder(rec, 18).To(st).Alert("order inactive").Do(A::MarkPlanItemFailed).RestoreIfSell().r;
  if (st == S::Filled) return Builder(rec, 10).To(st).Do(A::MarkPlanItemDone).r;
  if (st == S::Cancelled) {
    if (IsWorking(s) && atSessionClose) return Builder(rec, 22).To(st).Do(A::UpdatePlanRemaining).r;  // 第 22 行：正常终结，不告警
    Builder b(rec, 13);
    b.To(st).RestoreIfSell().Do(A::UpdatePlanRemaining);
    if (IsWorking(s)) b.Alert("order cancelled by broker");  // 06 Q-19#2：券商主动撤单，动作同第 13 行 + 告警
    return b.r;
  }
  if (s == S::PendingSubmit && st == S::ApiPending) return Builder(rec, 3).To(st).r;
  if ((s == S::PendingSubmit || s == S::ApiPending) && st == S::PreSubmitted) return Builder(rec, 4).To(st).Do(A::StopAckTimer).r;
  if ((s == S::PendingSubmit || s == S::ApiPending || s == S::PreSubmitted) && st == S::Submitted) {
    return Builder(rec, 5).To(st).Do(A::StopAckTimer).r;
  }
  if (s == S::PendingCancel && st == S::PreCancelled) return Builder(rec, 12).To(st).r;
  return IllegalTransition(rec, 0, std::string(ToString(s)) + " received " + std::string(ToString(st)));
}

Result<TransitionResult> OnExecution(OrderRecord& rec, const ExecutionReport& e) {
  if (e.orderId != rec.orderId) return Illegal("execution belongs to another order");
  if (e.shares <= Quantity{}) return Illegal("execution shares must be > 0");
  if (rec.executions.count(e.execId) != 0 || rec.supersededExecutions.count(e.execId) != 0) {
    return Builder(rec, 27).Do(A::IgnoreDuplicate).r;  // 第 27 行：同一 execId 幂等忽略（OMS-03）
  }
  const Quantity filled = rec.filledQty + e.shares;
  if (filled > rec.totalQty) return Illegal("cumulative fills exceed order quantity");
  const S s = rec.status;
  const bool complete = filled == rec.totalQty;
  Builder b(rec, 0);
  b.Do(A::BookExecution);  // 06 Q-19#1：成交永不丢
  if (IsActive(s)) {
    if (complete) {
      b.r.tableRow = 10;
      b.To(S::Filled).Do(A::MarkPlanItemDone);
    } else {
      b.r.tableRow = IsWorking(s) ? 9 : 14;
    }
  } else if (s == S::Cancelled || s == S::ApiCancelled) {
    b.r.tableRow = 23;
    b.Alert("fill after cancel (EX-AD-09)").Do(A::UpdatePlanRemaining);
  } else if (complete && s != S::Filled) {
    // Created / Unknown / Inactive 收到使累计 = 订单量的成交：同第 10 行（06 C-02）
    b.r.tableRow = 10;
    b.To(S::Filled).Do(A::MarkPlanItemDone).UnblockIfLeavingUnknown().Alert("fill received in state " + std::string(ToString(s)));
  } else {
    b.Alert("fill received in state " + std::string(ToString(s)));  // 表外合法例外：记账 + 告警，状态不变（row 0）
  }
  rec.executions[e.execId] = e;
  rec.filledQty = filled;
  rec.status = b.r.to;
  return b.r;
}

Result<TransitionResult> OnCorrection(OrderRecord& rec, const ExecutionReport& e) {
  if (e.orderId != rec.orderId) return Illegal("correction belongs to another order");
  if (e.shares <= Quantity{}) return Illegal("correction shares must be > 0");
  if (!e.correctsExecId || rec.executions.count(*e.correctsExecId) == 0) return Illegal("correction refers to an unknown execId");
  if (rec.executions.count(e.execId) != 0 || rec.supersededExecutions.count(e.execId) != 0) {
    return Builder(rec, 27).Do(A::IgnoreDuplicate).r;
  }
  const ExecutionReport original = rec.executions.at(*e.correctsExecId);
  const Quantity filled = rec.filledQty - original.shares + e.shares;
  if (filled > rec.totalQty) return Illegal("corrected fills exceed order quantity");
  // 第 28 行：替换原成交记录并保留原值，持仓与现金只反映一次
  rec.supersededExecutions[original.execId] = original;
  rec.executions.erase(original.execId);
  rec.executions[e.execId] = e;
  rec.filledQty = filled;
  return Builder(rec, 28).Do(A::ReplaceExecution).r;
}

}  // namespace

Result<TransitionResult> OrderStateMachine::Apply(OrderRecord& record, const OrderInput& input) {
  const S s = record.status;
  switch (input.kind) {
    case OrderInputKind::SendSucceeded:
      if (s != S::Created) return IllegalTransition(record, 0, "SendSucceeded outside Created");
      return Commit(record, Builder(record, 1).To(S::PendingSubmit).Do(A::StartAckTimer).r);
    case OrderInputKind::LocalAbort:
      if (s != S::Created) return IllegalTransition(record, 0, "LocalAbort outside Created");
      return Commit(record, Builder(record, 2).To(S::Cancelled).Do(A::Log).Do(A::MarkPlanItemFailed).r);
    case OrderInputKind::AckTimeout:
      if (s != S::PendingSubmit) return IllegalTransition(record, 0, "AckTimeout outside PendingSubmit");
      return Commit(record, Builder(record, 6).To(S::Unknown).Do(A::QueryOpenOrdersAndExecutions).Do(A::BlockSymbolAutoOrders).r);
    case OrderInputKind::CancelTimeout:
      if (s != S::PendingCancel) return IllegalTransition(record, 0, "CancelTimeout outside PendingCancel");
      return Commit(record, Builder(record, 16).To(S::Unknown).Do(A::QueryOpenOrdersAndExecutions).r);
    case OrderInputKind::CancelRequested:
      if (s != S::PreSubmitted && s != S::Submitted) return IllegalTransition(record, 0, "cancel requested in " + std::string(ToString(s)));
      return Commit(record, Builder(record, 11).To(S::PendingCancel).Do(A::StartCancelTimer).r);
    case OrderInputKind::Warning:
      record.warning = true;  // 第 19 行：任一状态（含 Created，06 C-02）
      return Builder(record, 19).Do(A::AddWarningFlag).Alert("broker warning " + std::to_string(input.errorCode)).r;
    case OrderInputKind::ParamsChanged: {
      if (!input.newParams) return Illegal("ParamsChanged without newParams");
      if (!IsWorking(s)) return IllegalTransition(record, 0, "params changed outside a working state");
      record.params = *input.newParams;  // 第 20 行：记录新参数，不改回（价格偏离上限告警由 P3a 的 OMS 判断）
      return Builder(record, 20).Do(A::RecordNewParams).r;
    }
    case OrderInputKind::SocketDisconnected:
      if (!IsWorking(s)) return IllegalTransition(record, 0, "socket disconnect outside a working state");
      record.pendingVerification = true;
      return Builder(record, 21).Do(A::MarkPendingVerification).r;
    case OrderInputKind::BrokerReject: {
      if (s == S::Created || IsTerminal(s)) return IllegalTransition(record, 0, "broker reject in " + std::string(ToString(s)));
      return Commit(record, Builder(record, 18).To(S::Inactive).Alert("broker rejected order, code " + std::to_string(input.errorCode))
                                .Do(A::MarkPlanItemFailed).RestoreIfSell().UnblockIfLeavingUnknown().r);
    }
    case OrderInputKind::CancelRejected: {
      if (!input.brokerStatus) return Illegal("CancelRejected without latest broker status");
      if (s != S::PendingCancel && s != S::PreCancelled) return IllegalTransition(record, 0, "cancel rejected outside PendingCancel");
      // 第 15 行（PreCancelled 同第 15 行，06 Q-19#3）：以券商最新状态为准，只记录
      return Commit(record, Builder(record, 15).To(*input.brokerStatus).Do(A::Log).r);
    }
    case OrderInputKind::QueryResult: {
      if (s != S::Unknown) return IllegalTransition(record, 0, "query result outside Unknown");
      if (input.queryFound) {
        if (!input.brokerStatus) return Illegal("QueryResult found without broker status");
        return Commit(record, FromUnknown(record, *input.brokerStatus, input.atSessionClose));
      }
      if (input.queryAttempt == 1) return Builder(record, 8).r;  // 第 8 行第 1 次未找到：保持 Unknown，t₀ + 10 秒再查（06 Q-19#7）
      if (input.queryAttempt != 2) return Illegal("queryAttempt must be 1 or 2");
      return Commit(record, Builder(record, 8).To(S::Cancelled).Alert("order did not reach broker").Do(A::MarkPlanItemFailed)
          .Do(A::UnblockSymbolAutoOrders).r);
    }
    case OrderInputKind::BrokerStatus: {
      if (!input.brokerStatus) return Illegal("BrokerStatus without status");
      const auto t = OnBrokerStatus(record, *input.brokerStatus, input.atSessionClose);
      if (t.legal) record.status = t.to;
      return t;
    }
    case OrderInputKind::Execution:
      if (!input.execution) return Illegal("Execution without execution report");
      return OnExecution(record, *input.execution);
    case OrderInputKind::ExecutionCorrection:
      if (!input.execution) return Illegal("ExecutionCorrection without execution report");
      return OnCorrection(record, *input.execution);
  }
  return Illegal("unknown input kind");
}

Status OrderStateMachine::CheckNewAutoOrderAllowed(const std::vector<OrderRecord>& ordersOfSymbol) {
  for (const auto& o : ordersOfSymbol) {
    if (o.status == S::Unknown) {
      return MakeError(ErrorCode::OrderStateUnknown, "ORDER_STATE_UNKNOWN: order " + std::to_string(o.orderId) + " is Unknown (§4.4#29)");
    }
  }
  return OkStatus();
}

}  // namespace ts
