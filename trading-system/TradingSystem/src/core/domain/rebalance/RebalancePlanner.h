#pragma once
/// @file RebalancePlanner.h
/// @brief 再平衡计划计算（PF-10，全部用 PF-07 口径）。
///
/// 规则（PF-10）：
/// ① 各类目标市值 = 总净值 × 有效目标；
/// ② 类内按类内权重分到各标的（CASH 为 C 类成员；CASH 目标不低于现金缓冲，PF-05）；
/// ③ 每个标的的 Core 目标市值 = 标的目标 − 该标的非 Core 部分（Swing 持股市值 + Swing 层现金 + 日内额度市值 + Intraday 层现金）；
///    某标的结果 < 0 时取 0，超出部分从同类其他标的的目标中按其类内权重扣减，重复直到无负值；
///    多个负值 / 多轮扣减的唯一读法（07 §1.4）：先用精确有理数迭代确定"承担集合" S（同类非 CASH、未被取 0、权重 > 0 的成员；
///    某成员按精确值承担后会变负则也取 0、退出承担集合，其 raw 原值计入超出额），确定后对 S 的每个成员一次计算
///    round(D × wᵢ ÷ W_S) 扣减（D = 全部被取 0 成员 raw 之和的相反数），只取整一次、不分配残差；结果与成员顺序无关；
///    同类全部为 0 仍不够时（承担集合为空），事件中说明"该类因 Swing/Intraday 过大无法达标"，并对该类暂停触发器直到层设置改变（unreachable）；
/// ④ 实数差额 d = Core 目标市值 / 当前价 − Core 当前股数；买入取 floor(d)，卖出取 ceil(|d|) 且不超过 Core 当前整数股数；
/// ⑤ 差额市值 < 最小交易额的条目不下单；
/// ⑥ 预估手续费计入现金需求；
/// ⑦ 执行顺序先卖后买（RSK-11）；
/// ⑧ 每类给出"计划后预计偏离"；任一类 ≥ 1 个百分点时必须带原因代码（PlanReason 枚举内）。
/// 另：PF-08⑤ 本地净值与券商净值偏差 > 0.5% 时**不生成计划**；冻结标的不出现在任何买入计划中（§4.2 第 13 行）；
///     过期价格标的不生成订单（PF-08④）。
///
/// 已澄清的细节（06-p0-clarifications）：Q-03（目标为 0 的类只卖 Core 全部整数股，Swing / Intraday 走 PF-10③）、Q-04（CASH 提升到缓冲的
/// 扣减）、Q-05（类内分配不分配残差；PF-10③ 扣减按承担集合权重归一，07 §1.4）、Q-07（d 用精确有理数一次 floor / ceil；最小交易额按取整后金额、
/// 严格小于才不下单）、Q-17（计划阶段不缩减买单，现金缺口标 CASH_INSUFFICIENT）、Q-18（IBKR Pro Fixed 手续费）、Q-27（条目顺序、
/// 计划后预计市值与偏离、成员与类别原因代码）。

#include <set>

#include "domain/common/Result.h"
#include "domain/numeric/FixedPoint.h"
#include "domain/portfolio/Valuation.h"
#include "domain/rebalance/EffectiveTarget.h"
#include "domain/rebalance/RebalancePlan.h"

namespace ts {

/// @brief 预估手续费（PF-10⑥）。生产实现 = FixedFeeEstimator（06 Q-18）；TD-PF 样本用 tests/fakes/FakeFeeEstimator（默认 0）。
class IFeeEstimator {
 public:
  virtual ~IFeeEstimator() = default;
  /// @return 预估手续费（≥ 0）
  [[nodiscard]] virtual Money Estimate(InstrumentId instrument, Side side, std::int64_t shares, Price price) const = 0;
};

/// @brief IBKR Pro Fixed（06 Q-18）：fee = min(max(shares × perShare, minPerOrder), shares × price × maxPctOfValue)，
///        各项精确计算，最后一次四舍五入远离零到 10⁻⁴。shares ≤ 0 或 price ≤ 0 时返回 0。@throws NumericError(Overflow)
/// @req PF-10⑥（06 IR-01）
class FixedFeeEstimator final : public IFeeEstimator {
 public:
  FixedFeeEstimator(Price perShare, Money minPerOrder, Ratio maxPctOfValue);  // 前置条件：三者 ≥ 0（由配置解析保证）
  [[nodiscard]] Money Estimate(InstrumentId instrument, Side side, std::int64_t shares, Price price) const override;

 private:
  Price perShare_;
  Money minPerOrder_;
  Ratio maxPctOfValue_;
};

/// @brief 计划计算参数（取自 TradingConfig，默认值见 §4.6）。
struct PlannerConfig {
  Money minTradeFloor{Money::FromRaw(200 * 10'000)};      ///< 最小交易额下限 200 美元（PF-10⑤）
  Ratio minTradePctOfNav{Ratio::FromRaw(2'000)};          ///< 净值 0.2%
  Money cashBufferFloor{Money::FromRaw(500 * 10'000)};    ///< 现金缓冲下限 500 美元（PF-05、RSK-05⑧）
  Ratio cashBufferPctOfNav{Ratio::FromRaw(5'000)};        ///< 净值 0.5%
  Ratio netLiqTolerance{Ratio::FromRaw(5'000)};           ///< PF-08⑤ 0.5%
  Ratio reasonRequiredDeviationPp{Ratio::FromRaw(10'000)};///< PF-10⑧ 1 个百分点
};

/// @brief 计划计算输入。
struct PlannerInput {
  PortfolioSnapshot snapshot;      ///< 必须带 brokerNetLiquidation（PF-08⑤）
  EffectiveTarget target;          ///< ComputeEffectiveTarget 的结果
  TimestampUtc now{};
};

/// @brief 再平衡计划计算器（纯函数，无状态）。
/// @req PF-10, PF-10.AC1（TD-PF 全部样本）, PF-10.AC2（EX-PF-06）, PF-10.AC3, PF-08⑤/PF-08.AC4, PF-03（某类为 0）
/// @ex EX-PF-06, EX-PF-07（计划为空）, EX-PF-13, EX-PF-15
class RebalancePlanner {
 public:
  RebalancePlanner(PlannerConfig config, const IFeeEstimator& fees);

  /// @brief 计算计划。
  /// @return 成功：计划（可为空计划，PF-20 规则 4 由调用方处理）。
  ///         失败：NetLiqDeviation（PF-08⑤，不生成计划）、InvalidArgument（快照缺券商净值 / 持仓不在有效目标的任何类内 /
  ///         有效目标类内列表缺少持仓标的）、EmptyPortfolio。
  /// @throws NumericError(Overflow)（由 app::CalculationGuard 捕获，ARC-05）
  [[nodiscard]] Result<RebalancePlan> Compute(const PlannerInput& input) const;

 private:
  PlannerConfig config_;
  const IFeeEstimator& fees_;
};

}  // namespace ts
