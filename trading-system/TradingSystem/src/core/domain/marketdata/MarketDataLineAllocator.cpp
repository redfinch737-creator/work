#include "domain/marketdata/MarketDataLineAllocator.h"

#include "domain/common/Stub.h"

namespace ts {

// P0 骨架（DAT-12 在 P1b 实现）
MarketDataLineAllocator::MarketDataLineAllocator(int budget) : budget_(budget) {}
LineAllocation MarketDataLineAllocator::Allocate(const std::vector<LineRequest>& /*requests*/) const { return {}; }
Status MarketDataLineAllocator::ReduceBudget(int /*newBudget*/) { TS_NOT_IMPLEMENTED(); }
int MarketDataLineAllocator::Budget() const noexcept { return budget_; }

}  // namespace ts
