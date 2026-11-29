#pragma once
/// @file Target.h
/// @brief A:B:C 目标比例（Target）与版本历史（PF-03），以及类内权重的存放结构（PF-05）。
///
/// 规则（PF-03）：每类为 0–100 的整数，A + B + C = 100；有版本号与生效时间，修改生成新版本（版本号 +1，旧版本可查）。
/// 某类为 0 表示该类目标为空：该类 Core 层全部整数股列入卖出计划，Swing / Intraday 走 PF-10③（报 LAYER_OVERWEIGHT 并暂停该类触发器，06 Q-03）。
/// 类内权重（PF-05）：整数百分比，和 = 100；CASH 只能出现在 C 类。

#include <cstdint>
#include <string>
#include <vector>

#include "domain/common/Result.h"
#include "domain/portfolio/PortfolioTypes.h"
#include "domain/time/Time.h"

namespace ts {

/// @brief A:B:C 整数百分比。
struct TargetPercent {
  PerClass<int> percent{};  ///< 0–100，和 = 100
  friend constexpr bool operator==(const TargetPercent&, const TargetPercent&) = default;
};

/// @brief 校验 Target。
/// @return 成功 = 合法；失败：TargetComponentOutOfRange（某类 < 0 或 > 100）、TargetSumNot100。
/// @req PF-03, PF-03.AC1（40/30/31 被拒）, PF-03.AC2（0/0/100 被接受）@ex EX-NM-03, EX-NM-04
Status ValidateTargetPercent(const TargetPercent& target);

/// @brief 一个类内成员的整数权重。
struct IntraClassWeight {
  ClassMember member{};
  int percent{0};  ///< 0–100
  friend constexpr bool operator==(const IntraClassWeight&, const IntraClassWeight&) = default;
};

/// @brief 校验某类的类内权重。
/// @return 失败：WeightComponentOutOfRange、WeightsSumNot100、AlreadyExists（成员重复）、
///         CashMemberMisplaced（CASH 出现在 A/B 类）。空列表：该类 Target 为 0 时允许（返回成功），否则 WeightsSumNot100。
/// @param classTargetPercent 该类的 Target 百分比（用于判断空列表是否允许）
/// @req PF-05
Status ValidateIntraClassWeights(AssetClass cls, const std::vector<IntraClassWeight>& weights, int classTargetPercent);

/// @brief 一个 Target 版本：A:B:C + 各类的类内权重。PF-09③、PF-18 也会生成新版本（P3b）。
struct TargetVersion {
  std::int64_t version{0};          ///< 从 1 开始，每次修改 +1
  TimestampUtc effectiveAt{};       ///< 生效时间
  TargetPercent abc{};
  PerClass<std::vector<IntraClassWeight>> weights{};
  std::string reason;               ///< 生成原因（"初始建议确认"、"手动修改"……），记入日志
};

/// @brief Target 版本历史（内存态；持久化经 IStorage，由应用层负责）。
/// @req PF-03, PF-03.AC3
class TargetHistory {
 public:
  /// @brief 追加一个新版本，版本号 = 上一版本 + 1（第一版为 1）。
  /// @return 新版本号。失败：ValidateTargetPercent / ValidateIntraClassWeights 的错误；
  ///         InvalidArgument（effectiveAt 早于上一版本）。失败时历史不变。
  /// @req PF-03.AC1..AC3
  Result<std::int64_t> AddVersion(const TargetPercent& abc, const PerClass<std::vector<IntraClassWeight>>& weights,
                                  TimestampUtc effectiveAt, std::string reason);

  /// @brief 当前（最新）版本。@return 失败：NotFound（尚无版本）
  [[nodiscard]] Result<TargetVersion> Current() const;

  /// @brief 指定版本。@return 失败：NotFound
  /// @req PF-03.AC3（旧版本可查）
  [[nodiscard]] Result<TargetVersion> Get(std::int64_t version) const;

  /// @brief 在时刻 t 生效的版本（effectiveAt ≤ t 的最新版本）。@return 失败：NotFound
  [[nodiscard]] Result<TargetVersion> EffectiveAt(TimestampUtc t) const;

  [[nodiscard]] const std::vector<TargetVersion>& All() const noexcept { return versions_; }

  /// @brief 从持久化数据恢复（版本必须连续递增）。@return 失败：InvalidArgument
  Status Restore(std::vector<TargetVersion> versions);

 private:
  std::vector<TargetVersion> versions_;
};

}  // namespace ts
