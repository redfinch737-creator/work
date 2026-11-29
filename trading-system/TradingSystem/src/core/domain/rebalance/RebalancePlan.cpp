#include "domain/rebalance/RebalancePlan.h"

namespace ts {

std::string_view ToString(PlanReason r) noexcept {
  switch (r) {
    case PlanReason::CORE_INSUFFICIENT: return "CORE_INSUFFICIENT";
    case PlanReason::LAYER_OVERWEIGHT: return "LAYER_OVERWEIGHT";
    case PlanReason::INTEGER_SHARES: return "INTEGER_SHARES";
    case PlanReason::CASH_INSUFFICIENT: return "CASH_INSUFFICIENT";
    case PlanReason::BELOW_MIN_TRADE: return "BELOW_MIN_TRADE";
    case PlanReason::STALE_PRICE: return "STALE_PRICE";
    case PlanReason::FROZEN_SYMBOL: return "FROZEN_SYMBOL";
  }
  return "?";
}

}  // namespace ts
