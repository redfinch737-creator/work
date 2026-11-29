#pragma once
/// @file RebalancePlan.h
/// @brief 再平衡计划的数据结构（PF-10 的输出；TD-PF 预期 JSON 与之逐字段对应，见 testdata/TD-PF/README.md）。

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "domain/numeric/FixedPoint.h"
#include "domain/portfolio/PortfolioTypes.h"
#include "domain/time/Time.h"

namespace ts {

/// @brief PF-10⑧ 计划后预计偏离 ≥ 1 个百分点时必须带的原因代码（取值**仅限**以下 7 个）。
enum class PlanReason : std::uint8_t {
  CORE_INSUFFICIENT,  ///< Core 股数不够卖
  LAYER_OVERWEIGHT,   ///< Swing/Intraday 过大，Core 目标为负（PF-10③）
  INTEGER_SHARES,     ///< 整数股取整造成的残差
  CASH_INSUFFICIENT,  ///< 现金不足以完成买入（含手续费、现金缓冲）
  BELOW_MIN_TRADE,    ///< 差额低于最小交易额（PF-10⑤）
  STALE_PRICE,        ///< 价格过期，该标的不生成订单（PF-08④）
  FROZEN_SYMBOL,      ///< 止损冻结标的（RSK-12）
};

std::string_view ToString(PlanReason r) noexcept;

/// @brief 计划中的一个下单条目（只针对 Core 层，PF-10③④）。
struct PlanItem {
  int sequence{0};              ///< 执行顺序：先卖后买（PF-10⑦、RSK-11），从 1 开始
  InstrumentId instrument{};
  AssetClass assetClass{AssetClass::A};
  Side side{Side::Buy};
  std::int64_t shares{0};       ///< 整数股，> 0（买 floor(d)，卖 ceil(|d|) 且 ≤ Core 整数股，PF-10④）
  Price referencePrice{};       ///< 计算用当前价
  Money estimatedAmount{};      ///< shares × referencePrice
  Money estimatedFee{};         ///< PF-10⑥
};

/// @brief 每个类内成员的计算明细（便于逐字段比对 TD-PF 预期 JSON，也用于事件详情 EVT-02）。
struct MemberPlanDetail {
  ClassMember member{};
  AssetClass assetClass{AssetClass::A};
  Money memberTarget{};          ///< PF-10②：类目标 × 类内权重（CASH 已应用现金缓冲）
  Money nonCoreValue{};          ///< PF-10③：Swing 持股市值 + Swing 层现金 + 日内额度市值 + Intraday 层现金
  Money coreTargetRaw{};         ///< PF-10③：memberTarget − nonCoreValue（可能为负）
  Money coreTargetFinal{};       ///< PF-10③：负值取 0 并在同类其他标的中按权重扣减之后
  Quantity currentCore{};
  std::optional<Quantity> realDelta;  ///< PF-10④ 实数差额 d（Quantity 精度显示用；取整用精确有理数，06 Q-07；价格不可用于下单时为空）
  std::int64_t plannedShares{0};      ///< 带符号：买为正、卖为负、不下单为 0
  std::vector<PlanReason> reasons;    ///< 该成员未下单或未完全达标的原因
  std::string note;                   ///< 如 CASH 提升到现金缓冲的说明（PF-05.AC3）
};

/// @brief 每个类别的汇总（PF-10⑧）。
struct ClassPlanSummary {
  AssetClass assetClass{AssetClass::A};
  Money targetValue{};          ///< 净值 × 有效目标（PF-10①）
  Money currentValue{};         ///< 计划前类别市值
  Money projectedValue{};       ///< 计划后预计类别市值（按参考价，扣除预估手续费）
  Ratio projectedDeviationPp{}; ///< |计划后比例 − 有效目标|
  std::vector<PlanReason> reasons;  ///< projectedDeviationPp ≥ 1 个百分点时非空（PF-10.AC3）
  bool unreachable{false};      ///< PF-10③：同类全部为 0 仍不够 → "该类因 Swing/Intraday 过大无法达标"，并暂停该类触发器（PF-20 规则 7）
};

/// @brief 一份再平衡计划。
struct RebalancePlan {
  TimestampUtc createdAt{};
  std::int64_t targetVersion{0};
  Money netLiquidation{};
  Money minTradeAmount{};       ///< 本次使用的最小交易额（§4.6 max(200, 净值 0.2%)）
  Money cashBuffer{};           ///< 本次使用的现金缓冲（§4.6 max(500, 净值 0.5%)）
  std::vector<PlanItem> items;  ///< 已按 sequence 排序：全部卖出在前，买入在后
  PerClass<ClassPlanSummary> classes{};
  std::vector<MemberPlanDetail> members;  ///< 顺序：A 类成员（按类内列表顺序）→ B → C（CASH 在 C 类中的列表位置）
  Money totalEstimatedFee{};

  /// @brief PF-20 规则 4：全部条目低于最小交易额或差额为 0 → 计划为空。
  [[nodiscard]] bool IsEmpty() const noexcept { return items.empty(); }
};

}  // namespace ts
