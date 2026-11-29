#include "domain/portfolio/IntraClassAllocation.h"

#include "domain/numeric/Int128.h"

namespace ts {

std::vector<MemberWeight> ToMemberWeights(const std::vector<IntraClassWeight>& weights) {
  std::vector<MemberWeight> out;
  out.reserve(weights.size());
  for (const auto& w : weights) out.push_back(MemberWeight{w.member, Ratio::FromRaw(int128::CheckedMul(w.percent, Ratio::kScale / 100))});
  return out;
}

Result<std::vector<MemberTarget>> AllocateClassTarget(AssetClass cls, Money classTarget, const std::vector<MemberWeight>& weights,
                                                      Money cashBuffer) {
  Ratio sum{};
  std::optional<std::size_t> cashIndex;
  for (std::size_t i = 0; i < weights.size(); ++i) {
    if (weights[i].member.IsCash()) {
      if (cls != AssetClass::C) return MakeError(ErrorCode::CashMemberMisplaced, "AllocateClassTarget: CASH only in class C");
      cashIndex = i;
    }
    sum += weights[i].weight;
  }
  if (sum != Ratio::FromRaw(Ratio::kScale)) return MakeError(ErrorCode::WeightsSumNot100, "AllocateClassTarget: weights must sum to 1.0");

  // PF-10②：成员目标 = 类目标 × 权重，各自一次四舍五入远离零，不分配残差（06 Q-05）
  std::vector<MemberTarget> out;
  out.reserve(weights.size());
  for (const auto& w : weights) out.push_back(MemberTarget{w.member, MulMoneyRatio(classTarget, w.weight), false, {}});

  // PF-05.AC3 / 06 Q-04：CASH 目标低于现金缓冲 → 提升到缓冲，提升额 R 从 C 类其他（未冻结 = 权重 > 0）成员按权重扣，
  // 每个成员扣 R × wᵢ ÷ Σw 一次取整、扣到 0 为止；扣不完的部分不再分配（C 类超出目标），不动 A / B 类
  if (cashIndex && out[*cashIndex].target < cashBuffer) {
    MemberTarget& cash = out[*cashIndex];
    const Money raise = cashBuffer - cash.target;
    const Money before = cash.target;
    cash.target = cashBuffer;
    cash.raisedToCashBuffer = true;
    const Ratio others = sum - weights[*cashIndex].weight;
    Money shortfall = raise;
    if (others > Ratio{}) {
      shortfall = Money{};
      for (std::size_t i = 0; i < out.size(); ++i) {
        if (i == *cashIndex || weights[i].weight.IsZero()) continue;
        const Money want = Money::FromRaw(int128::MulDiv(raise.raw(), weights[i].weight.raw(), others.raw()));
        const Money take = want <= out[i].target ? want : out[i].target;
        out[i].target -= take;
        shortfall += want - take;
      }
    }
    cash.note = "CASH 目标 " + before.ToString() + " 低于现金缓冲 " + cashBuffer.ToString() + "，已提升 " + raise.ToString() +
                (others > Ratio{} ? "（从同类其他成员按权重扣减）" : "（同类无其他成员可扣）");
    if (!shortfall.IsZero()) cash.note += "；其中 " + shortfall.ToString() + " 无法在 C 类内扣减";
  }
  return out;
}

Money MaxOfFloorAndNavPct(Money floor, Ratio pctOfNav, Money netLiquidation) {
  const Money byNav = MulMoneyRatio(netLiquidation, pctOfNav);
  return byNav > floor ? byNav : floor;
}

}  // namespace ts
