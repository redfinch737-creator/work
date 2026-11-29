#include "domain/rebalance/RebalancePlanner.h"

#include <utility>

#include "domain/common/Stub.h"

namespace ts {

RebalancePlanner::RebalancePlanner(PlannerConfig config, const IFeeEstimator& fees) : config_(std::move(config)), fees_(fees) {}

Result<RebalancePlan> RebalancePlanner::Compute(const PlannerInput& /*input*/) const { TS_NOT_IMPLEMENTED(); }

}  // namespace ts
