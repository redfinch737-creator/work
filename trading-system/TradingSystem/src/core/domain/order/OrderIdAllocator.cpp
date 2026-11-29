#include "domain/order/OrderIdAllocator.h"

#include <algorithm>

namespace ts {

OrderIdAllocator::OrderIdAllocator(std::optional<OrderId> persistedLocalMax) : localMax_(persistedLocalMax) {}

Status OrderIdAllocator::OnBrokerNextValidId(OrderId id) {
  if (id <= 0) return MakeError(ErrorCode::InvalidArgument, "nextValidId must be > 0");
  brokerNext_ = id;
  return OkStatus();
}

Result<OrderId> OrderIdAllocator::Allocate() {
  if (!brokerNext_) return MakeError(ErrorCode::OrderIdNotReady, "ORDER_ID_NOT_READY: nextValidId not received on this connection");
  // ARC-08③：max(券商 nextValidId, 本地已用最大值 + 1)（EX-AD-03）
  const OrderId id = localMax_ ? std::max(*brokerNext_, *localMax_ + 1) : *brokerNext_;
  localMax_ = id;
  return id;
}

std::optional<OrderId> OrderIdAllocator::LocalMax() const noexcept { return localMax_; }

void OrderIdAllocator::OnDisconnected() noexcept { brokerNext_.reset(); }

}  // namespace ts
