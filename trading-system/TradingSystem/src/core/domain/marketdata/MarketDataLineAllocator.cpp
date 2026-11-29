#include "domain/marketdata/MarketDataLineAllocator.h"


namespace ts {

// 06 Q-25：DAT-12 推迟到 P1b（同一优先级内的分配顺序届时裁决）。P0 只保留接口：Allocate 返回空分配，ReduceBudget 返回 NotImplemented。
MarketDataLineAllocator::MarketDataLineAllocator(int budget) : budget_(budget) {}
LineAllocation MarketDataLineAllocator::Allocate(const std::vector<LineRequest>& /*requests*/) const { return {}; }
Status MarketDataLineAllocator::ReduceBudget(int /*newBudget*/) { return NotImplementedError("MarketDataLineAllocator::ReduceBudget (DAT-12, P1b)"); }
int MarketDataLineAllocator::Budget() const noexcept { return budget_; }

}  // namespace ts
