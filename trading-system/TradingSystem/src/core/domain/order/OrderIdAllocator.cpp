#include "domain/order/OrderIdAllocator.h"

#include "domain/common/Stub.h"

namespace ts {

OrderIdAllocator::OrderIdAllocator(std::optional<OrderId> persistedLocalMax) : localMax_(persistedLocalMax) {}
Status OrderIdAllocator::OnBrokerNextValidId(OrderId /*id*/) { TS_NOT_IMPLEMENTED(); }
Result<OrderId> OrderIdAllocator::Allocate() { TS_NOT_IMPLEMENTED(); }
std::optional<OrderId> OrderIdAllocator::LocalMax() const noexcept { return localMax_; }
void OrderIdAllocator::OnDisconnected() noexcept {}

}  // namespace ts
