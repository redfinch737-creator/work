#include "domain/rebalance/EffectiveTarget.h"

#include "domain/common/Stub.h"

namespace ts {

Result<EffectiveTarget> ComputeEffectiveTarget(const TargetVersion& /*target*/, const std::set<InstrumentId>& /*frozen*/,
                                               FrozenAllocationMode /*mode*/) {
  TS_NOT_IMPLEMENTED();
}

}  // namespace ts
