#include "domain/portfolio/IntraClassAllocation.h"

#include "domain/common/Stub.h"

namespace ts {

std::vector<MemberWeight> ToMemberWeights(const std::vector<IntraClassWeight>& /*weights*/) { return {}; }
Result<std::vector<MemberTarget>> AllocateClassTarget(AssetClass /*cls*/, Money /*classTarget*/,
                                                      const std::vector<MemberWeight>& /*weights*/, Money /*cashBuffer*/) {
  TS_NOT_IMPLEMENTED();
}
Money MaxOfFloorAndNavPct(Money /*floor*/, Ratio /*pctOfNav*/, Money /*netLiquidation*/) { return Money{}; }

}  // namespace ts
