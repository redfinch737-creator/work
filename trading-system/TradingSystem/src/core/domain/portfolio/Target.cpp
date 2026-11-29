#include "domain/portfolio/Target.h"

#include "domain/common/Stub.h"

namespace ts {

Status ValidateTargetPercent(const TargetPercent& /*target*/) { TS_NOT_IMPLEMENTED(); }
Status ValidateIntraClassWeights(AssetClass /*cls*/, const std::vector<IntraClassWeight>& /*weights*/,
                                 int /*classTargetPercent*/) {
  TS_NOT_IMPLEMENTED();
}

Result<std::int64_t> TargetHistory::AddVersion(const TargetPercent& /*abc*/,
                                               const PerClass<std::vector<IntraClassWeight>>& /*weights*/,
                                               TimestampUtc /*effectiveAt*/, std::string /*reason*/) {
  TS_NOT_IMPLEMENTED();
}
Result<TargetVersion> TargetHistory::Current() const { TS_NOT_IMPLEMENTED(); }
Result<TargetVersion> TargetHistory::Get(std::int64_t /*version*/) const { TS_NOT_IMPLEMENTED(); }
Result<TargetVersion> TargetHistory::EffectiveAt(TimestampUtc /*t*/) const { TS_NOT_IMPLEMENTED(); }
Status TargetHistory::Restore(std::vector<TargetVersion> /*versions*/) { TS_NOT_IMPLEMENTED(); }

}  // namespace ts
