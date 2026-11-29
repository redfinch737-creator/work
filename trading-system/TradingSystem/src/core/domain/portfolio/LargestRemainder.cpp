#include "domain/portfolio/LargestRemainder.h"

#include "domain/common/Stub.h"

namespace ts {

Result<std::vector<int>> LargestRemainderPercent(std::span<const Ratio> /*shares*/) { TS_NOT_IMPLEMENTED(); }
Result<TargetPercent> SuggestInitialTarget(const PerClass<Money>& /*classValues*/) { TS_NOT_IMPLEMENTED(); }
Result<std::vector<int>> EqualWeightPercents(std::size_t /*n*/) { TS_NOT_IMPLEMENTED(); }
Result<std::vector<int>> SuggestWeightsFromValues(std::span<const Money> /*memberValues*/) { TS_NOT_IMPLEMENTED(); }

}  // namespace ts
