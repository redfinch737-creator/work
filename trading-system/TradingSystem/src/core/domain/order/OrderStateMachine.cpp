#include "domain/order/OrderStateMachine.h"

#include "domain/common/Stub.h"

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

Result<OrderStatus> ParseBrokerOrderStatus(std::string_view /*text*/) { TS_NOT_IMPLEMENTED(); }
bool IsWorking(OrderStatus /*s*/) noexcept { return false; }
bool IsTerminal(OrderStatus /*s*/) noexcept { return false; }

Result<TransitionResult> OrderStateMachine::Apply(OrderRecord& /*record*/, const OrderInput& /*input*/) { TS_NOT_IMPLEMENTED(); }
Status OrderStateMachine::CheckNewAutoOrderAllowed(const std::vector<OrderRecord>& /*ordersOfSymbol*/) { TS_NOT_IMPLEMENTED(); }

}  // namespace ts
