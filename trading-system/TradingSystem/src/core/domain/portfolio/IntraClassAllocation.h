#pragma once
/// @file IntraClassAllocation.h
/// @brief 类内分配：把一个类别的目标市值按类内权重分到各成员（PF-05、PF-10②），含 CASH 现金缓冲下限。
///
/// 规则（PF-05）：CASH 是 C 类的显式成员；CASH 的目标金额不得低于现金缓冲（§4.6：max(500 美元, 净值 0.5%)），
/// 低于时被提升到缓冲值并说明（PF-05.AC3）。提升额从 C 类其他（权重 > 0 的）成员按权重扣，扣不完则 C 类超出目标（06 Q-04）。

#include <optional>
#include <string>
#include <vector>

#include "domain/common/Result.h"
#include "domain/numeric/FixedPoint.h"
#include "domain/portfolio/PortfolioTypes.h"
#include "domain/portfolio/Target.h"

namespace ts {

/// @brief 类内一个成员的权重（Ratio，类内和 = 1.0）。由整数权重转换而来，或由有效目标计算（RSK-12）得到。
struct MemberWeight {
  ClassMember member{};
  Ratio weight{};  ///< 类内比例，1.0 = 100%
};

/// @brief 整数百分比权重 → MemberWeight（percent / 100）。
/// @throws NumericError(Overflow)
std::vector<MemberWeight> ToMemberWeights(const std::vector<IntraClassWeight>& weights);

/// @brief 一个成员分到的目标金额。
struct MemberTarget {
  ClassMember member{};
  Money target{};
  bool raisedToCashBuffer{false};  ///< PF-05.AC3：CASH 目标被提升到缓冲值
  std::string note;                ///< 提升说明（显示在计划与事件中）
};

/// @brief 把类别目标市值按权重分到成员。
/// @param cls 类别（只有 C 类适用现金缓冲）
/// @param classTarget 类别目标市值（PF-10① 的结果）
/// @param weights 类内权重，和 = 1.0
/// @param cashBuffer 现金缓冲金额（由调用方按 §4.6 用净值算好）；仅当 cls == C 且成员含 CASH 时生效
/// @return 与 weights 同序的成员目标；金额 = classTarget × weight（四舍五入远离零）。
///         失败：WeightsSumNot100（权重和 ≠ 1.0）、CashMemberMisplaced。
/// @throws NumericError(Overflow)
/// @note 各成员取整后的合计可能与 classTarget 相差几个 raw 单位，残差不分配（06 Q-05）。
/// @req PF-05.AC2（C 类 TLT 50 / CASH 50、目标 30,000 → 15,000 / 15,000）, PF-05.AC3, PF-10②
Result<std::vector<MemberTarget>> AllocateClassTarget(AssetClass cls, Money classTarget,
                                                      const std::vector<MemberWeight>& weights, Money cashBuffer);

/// @brief §4.6 "max(下限金额, 净值 × 比例)" 形式的参数求值（最小交易额、现金缓冲）。@throws NumericError(Overflow)
/// @req PF-10⑤, RSK-05⑧, PF-05
Money MaxOfFloorAndNavPct(Money floor, Ratio pctOfNav, Money netLiquidation);

}  // namespace ts
