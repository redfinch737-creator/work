#include "domain/portfolio/Target.h"

#include <utility>

namespace ts {

Status ValidateTargetPercent(const TargetPercent& target) {
  int sum = 0;
  for (const auto cls : kAllClasses) {
    const int p = target.percent[cls];
    if (p < 0 || p > 100) {
      return MakeError(ErrorCode::TargetComponentOutOfRange, "PF-03: class " + std::string(ToString(cls)) + " must be 0–100");
    }
    sum += p;
  }
  if (sum != 100) return MakeError(ErrorCode::TargetSumNot100, "PF-03: A + B + C must be 100, got " + std::to_string(sum));
  return OkStatus();
}

Status ValidateIntraClassWeights(AssetClass cls, const std::vector<IntraClassWeight>& weights, int classTargetPercent) {
  if (weights.empty()) {
    // 06 Q-03 / PF-03.AC2：目标为 0 的类允许权重列表为空
    if (classTargetPercent == 0) return OkStatus();
    return MakeError(ErrorCode::WeightsSumNot100, "PF-05: class " + std::string(ToString(cls)) + " has no members");
  }
  int sum = 0;
  for (std::size_t i = 0; i < weights.size(); ++i) {
    const auto& w = weights[i];
    if (w.percent < 0 || w.percent > 100) return MakeError(ErrorCode::WeightComponentOutOfRange, "PF-05: weight must be 0–100");
    if (w.member.IsCash() && cls != AssetClass::C) return MakeError(ErrorCode::CashMemberMisplaced, "PF-05: CASH only in class C");
    for (std::size_t k = 0; k < i; ++k) {
      if (weights[k].member == w.member) return MakeError(ErrorCode::AlreadyExists, "PF-05: duplicate member");
    }
    sum += w.percent;
  }
  if (sum != 100) return MakeError(ErrorCode::WeightsSumNot100, "PF-05: weights must sum to 100, got " + std::to_string(sum));
  return OkStatus();
}

Result<std::int64_t> TargetHistory::AddVersion(const TargetPercent& abc, const PerClass<std::vector<IntraClassWeight>>& weights,
                                               TimestampUtc effectiveAt, std::string reason) {
  if (auto s = ValidateTargetPercent(abc); !s) return s.error();
  for (const auto cls : kAllClasses) {
    if (auto s = ValidateIntraClassWeights(cls, weights[cls], abc.percent[cls]); !s) return s.error();
  }
  if (!versions_.empty() && effectiveAt < versions_.back().effectiveAt) {
    return MakeError(ErrorCode::InvalidArgument, "PF-03: effectiveAt is earlier than the previous version");
  }
  TargetVersion v;
  v.version = versions_.empty() ? 1 : versions_.back().version + 1;
  v.effectiveAt = effectiveAt;
  v.abc = abc;
  v.weights = weights;
  v.reason = std::move(reason);
  versions_.push_back(std::move(v));
  return versions_.back().version;
}

Result<TargetVersion> TargetHistory::Current() const {
  if (versions_.empty()) return MakeError(ErrorCode::NotFound, "PF-03: no target version yet");
  return versions_.back();
}

Result<TargetVersion> TargetHistory::Get(std::int64_t version) const {
  for (const auto& v : versions_) {
    if (v.version == version) return v;
  }
  return MakeError(ErrorCode::NotFound, "PF-03: target version " + std::to_string(version) + " not found");
}

Result<TargetVersion> TargetHistory::EffectiveAt(TimestampUtc t) const {
  for (auto it = versions_.rbegin(); it != versions_.rend(); ++it) {
    if (it->effectiveAt <= t) return *it;
  }
  return MakeError(ErrorCode::NotFound, "PF-03: no target version effective at the given time");
}

Status TargetHistory::Restore(std::vector<TargetVersion> versions) {
  for (std::size_t i = 0; i < versions.size(); ++i) {
    if (versions[i].version != static_cast<std::int64_t>(i) + 1) {
      return MakeError(ErrorCode::InvalidArgument, "PF-03: restored versions must be 1, 2, 3, … without gaps");
    }
  }
  versions_ = std::move(versions);
  return OkStatus();
}

}  // namespace ts
