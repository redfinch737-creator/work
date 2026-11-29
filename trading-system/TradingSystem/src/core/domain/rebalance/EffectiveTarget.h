#pragma once
/// @file EffectiveTarget.h
/// @brief 有效目标 = Target 扣除止损冻结的"现金占位"后的实际计算用目标（§1 术语、RSK-12②）。
///
/// 规则（RSK-12，P3a 冻结 / P3b 计划联动；P0 的 PF-10 计划计算需要它作为输入，TD-PF 含"止损冻结标的"样本）：
/// - 默认"现金占位"（AS-09）：被冻结标的的目标份额暂时记入 C 类 CASH，不自动买同类其他股票；
/// - 可选"自动分给同类其他标的"（按类内权重）；
/// - 没有止损冻结时，有效目标 = Target。
/// EX-RS-03：B 类只有 TSLA（Target 40/30/30），TSLA 冻结 → 有效目标 40/0/60。

#include <cstdint>
#include <set>
#include <vector>

#include "domain/common/Result.h"
#include "domain/numeric/FixedPoint.h"
#include "domain/portfolio/IntraClassAllocation.h"
#include "domain/portfolio/PortfolioTypes.h"
#include "domain/portfolio/Target.h"

namespace ts {

/// @brief 冻结标的份额的处理方式（RSK-12②）。
enum class FrozenAllocationMode : std::uint8_t {
  CashPlaceholder,      ///< 默认：记入 C 类 CASH
  RedistributeInClass,  ///< 按类内权重分给同类其他未冻结标的；同类没有其他未冻结标的时退回 CashPlaceholder（06 Q-16）
};

/// @brief 有效目标：各类占净值比例 + 各类的类内权重（Ratio，类内和 = 1.0；类别比例为 0 时类内列表可空）。
struct EffectiveTarget {
  std::int64_t targetVersion{0};
  PerClass<Ratio> classShare{};                       ///< 和 = 1.0
  PerClass<std::vector<MemberWeight>> memberWeights{};  ///< 冻结标的权重为 0（保留条目，便于 PF-10 输出 FROZEN_SYMBOL）
  std::set<InstrumentId> frozen;                       ///< 参与计算的冻结标的
};

/// @brief 计算有效目标。
/// @param target 当前 Target 版本（整数百分比与整数类内权重）
/// @param frozen 处于止损冻结的标的（RSK-12）
/// @return 失败：InvalidArgument（target 自身不合法、冻结标的不在任何类内）。
///         无冻结时：classShare = percent / 100，memberWeights = 整数权重 / 100。
///         有冻结时（06 Q-16）：类内权重 = 成员占净值份额 ÷ 新类别份额，最大余数法取到 10⁻⁶ 使每类和 = 1.000000（余数相同按列表顺序）；
///         现金占位时冻结份额移到 C 类 CASH（C 类无 CASH 成员时追加）；自动分给同类时按同类其余成员份额比例重新归一。
/// @throws NumericError(Overflow)
/// @req RSK-12②（P3a）, PF-10①（P0）, §1"有效目标" @ex EX-RS-03（P3b 验收）
Result<EffectiveTarget> ComputeEffectiveTarget(const TargetVersion& target, const std::set<InstrumentId>& frozen,
                                               FrozenAllocationMode mode);

}  // namespace ts
