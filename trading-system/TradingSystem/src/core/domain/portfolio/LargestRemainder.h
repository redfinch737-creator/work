#pragma once
/// @file LargestRemainder.h
/// @brief 最大余数法取整为和 = 100 的整数百分比（PF-04、PF-05、PF-09③、PF-12(a)）。
///
/// 规则：
/// - PF-04：按当前市值（PF-07 口径）算比例，**先算到 10⁻⁶**（Ratio，四舍五入远离零），再用最大余数法取整到整数且和为 100；
///   余数相同时按 A → B → C 的顺序优先加 1。
/// - PF-05：类内等权，最大余数法，余数相同时按**列表顺序**。
/// 本模块统一为"余数相同时按输入下标从小到大"，调用方按 A→B→C 或列表顺序排好输入即可。

#include <cstddef>
#include <span>
#include <vector>

#include "domain/common/Result.h"
#include "domain/numeric/FixedPoint.h"
#include "domain/portfolio/PortfolioTypes.h"
#include "domain/portfolio/Target.h"

namespace ts {

/// @brief 把一组比例（Ratio，理论和 = 1.0）取整为和 = 100 的整数百分比。
/// @param shares 每项比例，已精确到 10⁻⁶；每项 ≥ 0。允许因前一步舍入导致和与 1.0 相差不超过 shares.size() 个 raw 单位。
/// @return 与输入同长度的整数百分比，和 = 100；余数相同按下标优先。
///         失败：InvalidArgument（空输入、负值、和偏离 1.0 超出允许范围）。
/// @req PF-04.AC1..AC4（33.4/33.3/33.3→34/33/33；50.5/49.5/0→51/49/0；33.3333/33.3333/33.3334→33/33/34；33.5/33.5/33.0→34/33/33）
Result<std::vector<int>> LargestRemainderPercent(std::span<const Ratio> shares);

/// @brief PF-04：首次运行时按各类当前市值给出 Target 第 1 版建议值。
/// @param classValues 各类市值（PF-07 口径，含 C 类 CASH）
/// @return 建议的 A:B:C。失败：EmptyPortfolio（总市值 ≤ 0）、InvalidArgument（某类市值为负）
/// @details 步骤：ratio_i = RatioOf(value_i, Σvalue)（10⁻⁶，四舍五入远离零）→ LargestRemainderPercent（A→B→C）。
/// @req PF-04, PF-04.AC1..AC4
Result<TargetPercent> SuggestInitialTarget(const PerClass<Money>& classValues);

/// @brief PF-05：n 个成员等权（最大余数法，余数相同时按列表顺序）。
/// @return 例如 n = 3 → {34, 33, 33}；n = 0 → InvalidArgument。
/// @req PF-05.AC1, PF-18.AC1（P3b 复用：TSLA/NVDA/QCOM → 34/33/33）
Result<std::vector<int>> EqualWeightPercents(std::size_t n);

/// @brief PF-05 / PF-04：按成员当前市值给出类内权重建议（如 C 类 CASH 以"自由现金占 C 类的比例"为建议值）。
/// @param memberValues 与成员列表同序的市值
/// @return 和 = 100 的整数权重（余数相同按列表顺序）。失败：EmptyPortfolio（总值 ≤ 0）、InvalidArgument
/// @note 首次运行（PF-04）所有类的类内权重建议值按当前市值（本函数）；PF-17 初始建仓、PF-18 增删标的用等权（06 Q-06）。
/// @req PF-05（CASH 建议值）
Result<std::vector<int>> SuggestWeightsFromValues(std::span<const Money> memberValues);

}  // namespace ts
