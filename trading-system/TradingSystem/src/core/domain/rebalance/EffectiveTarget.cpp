#include "domain/rebalance/EffectiveTarget.h"

#include <algorithm>

#include "domain/numeric/Int128.h"

namespace ts {

namespace {

/// 把一组非负整数份额按比例换成和恰好 = 1.000000 的 Ratio（最大余数法，余数相同按列表顺序，06 Q-16）。
/// total == 0 时全部为 0（类别份额为 0 的类，冻结条目保留）。
std::vector<Ratio> NormalizeLargestRemainder(const std::vector<std::int64_t>& parts, std::int64_t total) {
  std::vector<Ratio> out(parts.size());
  if (total == 0) return out;
  std::vector<std::int64_t> remainders(parts.size());
  std::int64_t assigned = 0;
  for (std::size_t i = 0; i < parts.size(); ++i) {
    const std::int64_t floor = int128::MulDiv(parts[i], Ratio::kScale, total, RoundingMode::Floor);
    out[i] = Ratio::FromRaw(floor);
    assigned += floor;
    remainders[i] = int128::CheckedMul(parts[i], Ratio::kScale) - int128::CheckedMul(floor, total);
  }
  std::vector<std::size_t> order(parts.size());
  for (std::size_t i = 0; i < order.size(); ++i) order[i] = i;
  std::stable_sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) { return remainders[a] > remainders[b]; });
  for (std::int64_t k = 0; k < Ratio::kScale - assigned; ++k) {
    out[order[static_cast<std::size_t>(k)]] += Ratio::FromRaw(1);
  }
  return out;
}

}  // namespace

Result<EffectiveTarget> ComputeEffectiveTarget(const TargetVersion& target, const std::set<InstrumentId>& frozen,
                                               FrozenAllocationMode mode) {
  if (auto s = ValidateTargetPercent(target.abc); !s) return MakeError(ErrorCode::InvalidArgument, s.error().message);
  for (const auto cls : kAllClasses) {
    if (auto s = ValidateIntraClassWeights(cls, target.weights[cls], target.abc.percent[cls]); !s) {
      return MakeError(ErrorCode::InvalidArgument, s.error().message);
    }
  }
  // 成员占净值份额，单位 10⁻⁴（= 类别百分比 × 类内百分比，整数精确）；类别份额同单位
  PerClass<std::vector<ClassMember>> members;
  PerClass<std::vector<std::int64_t>> shares;
  PerClass<std::int64_t> classShare;
  for (const auto cls : kAllClasses) {
    classShare[cls] = static_cast<std::int64_t>(target.abc.percent[cls]) * 100;
    for (const auto& w : target.weights[cls]) {
      members[cls].push_back(w.member);
      shares[cls].push_back(static_cast<std::int64_t>(target.abc.percent[cls]) * w.percent);
    }
  }
  for (const InstrumentId id : frozen) {
    bool found = false;
    for (const auto cls : kAllClasses) {
      found = found || std::find(members[cls].begin(), members[cls].end(), ClassMember::Of(id)) != members[cls].end();
    }
    if (!found) return MakeError(ErrorCode::InvalidArgument, "ComputeEffectiveTarget: frozen instrument not in any class");
  }
  for (const auto cls : kAllClasses) {
    std::int64_t frozenShare = 0;
    std::int64_t othersShare = 0;
    for (std::size_t i = 0; i < members[cls].size(); ++i) {
      const ClassMember& m = members[cls][i];
      if (!m.IsCash() && frozen.count(m.instrument) != 0) {
        frozenShare += shares[cls][i];
        shares[cls][i] = 0;  // 冻结标的保留在列表中、权重 0（PF-10 输出 FROZEN_SYMBOL）
      } else if (!m.IsCash()) {
        othersShare += shares[cls][i];
      }
    }
    if (frozenShare == 0) continue;
    // RSK-12②：自动分给同类其他未冻结标的（类别份额不变）；同类没有可分对象时退回现金占位（06 Q-16）
    if (mode == FrozenAllocationMode::RedistributeInClass && othersShare > 0) continue;  // 重算类内权重时自然按比例分配
    // 现金占位（AS-09 默认）：冻结份额从原类移到 C 类，由 CASH 吸收
    classShare[cls] -= frozenShare;
    classShare[AssetClass::C] += frozenShare;
    auto& cMembers = members[AssetClass::C];
    const auto cash = std::find(cMembers.begin(), cMembers.end(), ClassMember::Cash());
    if (cash == cMembers.end()) {
      cMembers.push_back(ClassMember::Cash());
      shares[AssetClass::C].push_back(frozenShare);
    } else {
      shares[AssetClass::C][static_cast<std::size_t>(cash - cMembers.begin())] += frozenShare;
    }
  }
  EffectiveTarget et;
  et.targetVersion = target.version;
  et.frozen = frozen;
  for (const auto cls : kAllClasses) {
    et.classShare[cls] = Ratio::FromRaw(classShare[cls] * 100);
    std::int64_t total = 0;
    for (const auto s : shares[cls]) total += s;
    const auto weights = NormalizeLargestRemainder(shares[cls], total);
    for (std::size_t i = 0; i < members[cls].size(); ++i) et.memberWeights[cls].push_back(MemberWeight{members[cls][i], weights[i]});
  }
  return et;
}

}  // namespace ts
