#include "FakeBroker.h"

#include <utility>

#include "domain/common/Stub.h"

namespace ts::fakes {

// ============ P0 空实现：不记录请求、不回调 ============
FakeBroker::FakeBroker(FakeClock& clock, FaultRegistry* faults) : clock_(clock), faults_(faults) {}

void FakeBroker::SetListener(IBrokerListener* listener) { listener_ = listener; }
Status FakeBroker::Connect(const BrokerConnectParams& /*params*/) { TS_NOT_IMPLEMENTED(); }
void FakeBroker::Disconnect() {}
bool FakeBroker::IsConnected() const { return connected_; }
Status FakeBroker::PlaceOrder(const OrderRequest& /*order*/) { TS_NOT_IMPLEMENTED(); }
Status FakeBroker::ModifyOrder(const OrderRequest& /*order*/) { TS_NOT_IMPLEMENTED(); }
Status FakeBroker::CancelOrder(OrderId /*orderId*/) { TS_NOT_IMPLEMENTED(); }
Status FakeBroker::RequestOpenOrders() { TS_NOT_IMPLEMENTED(); }
Status FakeBroker::RequestExecutions(std::int64_t /*reqId*/, const ExecutionFilter& /*filter*/) { TS_NOT_IMPLEMENTED(); }
Status FakeBroker::RequestPositions() { TS_NOT_IMPLEMENTED(); }
Status FakeBroker::RequestCurrentTime() { TS_NOT_IMPLEMENTED(); }

void FakeBroker::SetHandshake(OrderId nextValidId, std::vector<std::string> managedAccounts) {
  handshakeNextValidId_ = nextValidId;
  handshakeAccounts_ = std::move(managedAccounts);
}
void FakeBroker::SetAutoHandshake(bool enabled) noexcept { autoHandshake_ = enabled; }
void FakeBroker::FailNextConnect(int errorCode) { failNextConnect_ = errorCode; }

Status FakeBroker::LoadScript(const TdIbScript& /*script*/) { TS_NOT_IMPLEMENTED(); }
Status FakeBroker::StartScript() { TS_NOT_IMPLEMENTED(); }
std::size_t FakeBroker::RemainingScriptSteps() const noexcept { return 0; }

void FakeBroker::EmitConnected() {}
void FakeBroker::EmitConnectionClosed() {}
void FakeBroker::EmitNextValidId(OrderId /*id*/) {}
void FakeBroker::EmitManagedAccounts(const std::vector<std::string>& /*accounts*/) {}
void FakeBroker::EmitOrderStatus(const BrokerOrderStatus& /*status*/) {}
void FakeBroker::EmitOpenOrder(const BrokerOpenOrder& /*order*/) {}
void FakeBroker::EmitExecution(const ExecutionReport& /*exec*/) {}
void FakeBroker::EmitCommission(const CommissionReport& /*report*/) {}
void FakeBroker::EmitPosition(const BrokerPosition& /*position*/) {}
void FakeBroker::EmitError(const BrokerError& /*error*/) {}

const std::vector<RecordedBrokerRequest>& FakeBroker::Requests() const noexcept { return requests_; }
std::size_t FakeBroker::CountRequests(BrokerRequestKind /*kind*/) const noexcept { return 0; }
std::size_t FakeBroker::OrderEntryRequestCount() const noexcept { return 0; }
std::size_t FakeBroker::NonConnectionRequestCount() const noexcept { return 0; }
void FakeBroker::ClearRequests() noexcept { requests_.clear(); }

}  // namespace ts::fakes
