#include "app/BrokerGuards.h"

#include <utility>

#include "domain/common/BuildInfo.h"
#include "domain/common/Stub.h"

namespace ts::app {

// ======================= AccountVerifiedBroker（P0 空实现）=======================
AccountVerifiedBroker::AccountVerifiedBroker(IBroker& inner, AccountConnectionConfig expected, INotifier& notifier,
                                             IAppEventSink& events)
    : inner_(inner), expected_(std::move(expected)), notifier_(notifier), events_(events) {}

bool AccountVerifiedBroker::AccountVerified() const noexcept { return verified_; }
void AccountVerifiedBroker::SetListener(IBrokerListener* listener) { outer_ = listener; }
Status AccountVerifiedBroker::Connect(const BrokerConnectParams& /*params*/) { TS_NOT_IMPLEMENTED(); }
void AccountVerifiedBroker::Disconnect() {}
bool AccountVerifiedBroker::IsConnected() const { return false; }
Status AccountVerifiedBroker::PlaceOrder(const OrderRequest& /*order*/) { TS_NOT_IMPLEMENTED(); }
Status AccountVerifiedBroker::ModifyOrder(const OrderRequest& /*order*/) { TS_NOT_IMPLEMENTED(); }
Status AccountVerifiedBroker::CancelOrder(OrderId /*orderId*/) { TS_NOT_IMPLEMENTED(); }
Status AccountVerifiedBroker::RequestOpenOrders() { TS_NOT_IMPLEMENTED(); }
Status AccountVerifiedBroker::RequestExecutions(std::int64_t /*reqId*/, const ExecutionFilter& /*filter*/) { TS_NOT_IMPLEMENTED(); }
Status AccountVerifiedBroker::RequestPositions() { TS_NOT_IMPLEMENTED(); }
Status AccountVerifiedBroker::RequestCurrentTime() { TS_NOT_IMPLEMENTED(); }

void AccountVerifiedBroker::OnConnected() {}
void AccountVerifiedBroker::OnConnectionClosed() {}
void AccountVerifiedBroker::OnNextValidId(OrderId /*id*/) {}
void AccountVerifiedBroker::OnManagedAccounts(const std::vector<std::string>& /*accounts*/) {}
void AccountVerifiedBroker::OnOrderStatus(const BrokerOrderStatus& /*status*/) {}
void AccountVerifiedBroker::OnOpenOrder(const BrokerOpenOrder& /*order*/) {}
void AccountVerifiedBroker::OnOpenOrderEnd() {}
void AccountVerifiedBroker::OnExecution(const ExecutionReport& /*exec*/) {}
void AccountVerifiedBroker::OnExecutionsEnd(std::int64_t /*reqId*/) {}
void AccountVerifiedBroker::OnCommission(const CommissionReport& /*report*/) {}
void AccountVerifiedBroker::OnPosition(const BrokerPosition& /*position*/) {}
void AccountVerifiedBroker::OnPositionEnd() {}
void AccountVerifiedBroker::OnError(const BrokerError& /*error*/) {}
void AccountVerifiedBroker::OnCurrentTime(TimestampUtc /*brokerTime*/) {}

// ======================= OrderEntryGuardBroker（P0 空实现）=======================
OrderEntryGuardBroker::OrderEntryGuardBroker(IBroker& inner) : inner_(inner) {}
bool OrderEntryGuardBroker::OrderEntryEnabled() noexcept { return OrderEntryCompiledIn(); }
void OrderEntryGuardBroker::SetListener(IBrokerListener* /*listener*/) {}
Status OrderEntryGuardBroker::Connect(const BrokerConnectParams& /*params*/) { TS_NOT_IMPLEMENTED(); }
void OrderEntryGuardBroker::Disconnect() {}
bool OrderEntryGuardBroker::IsConnected() const { return false; }
Status OrderEntryGuardBroker::PlaceOrder(const OrderRequest& /*order*/) { TS_NOT_IMPLEMENTED(); }
Status OrderEntryGuardBroker::ModifyOrder(const OrderRequest& /*order*/) { TS_NOT_IMPLEMENTED(); }
Status OrderEntryGuardBroker::CancelOrder(OrderId /*orderId*/) { TS_NOT_IMPLEMENTED(); }
Status OrderEntryGuardBroker::RequestOpenOrders() { TS_NOT_IMPLEMENTED(); }
Status OrderEntryGuardBroker::RequestExecutions(std::int64_t /*reqId*/, const ExecutionFilter& /*filter*/) { TS_NOT_IMPLEMENTED(); }
Status OrderEntryGuardBroker::RequestPositions() { TS_NOT_IMPLEMENTED(); }
Status OrderEntryGuardBroker::RequestCurrentTime() { TS_NOT_IMPLEMENTED(); }

}  // namespace ts::app
