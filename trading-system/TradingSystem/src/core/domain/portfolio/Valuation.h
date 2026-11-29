#pragma once
/// @file Valuation.h
/// @brief 组合快照、市值口径（PF-07、§4.1）、总净值与券商净值核对（PF-08⑤）。
///
/// 口径（§4.1，PF-07）：
/// - 类别市值 = Σ 该类各标的（Core 持股市值 + Swing 持股市值 + Swing 层现金 + 日内额度 × 当前价 + Intraday 层现金）；C 类另加 CASH。
/// - 自由现金（CASH）= 账户现金 − Σ 全部层现金 − 在途买单占用。自由现金 < 0 时告警，并禁止一切用自由现金的买入。
/// - 层现金在类内流动，不改变类别比例：波段卖出、日内买卖都不会触发再平衡（EX-PF-01、EX-PF-02）。
/// - 盘中日内买卖产生的现金差额不参与触发，收盘后结算进 Intraday 层现金（PF-07）。
/// - Actual = 各类市值 ÷ 三类合计（Ratio，10⁻⁶，四舍五入远离零）。
///
/// 总净值（PF-08⑤）= Σ 各层持股 × 当前价 + 账户现金（含未结算）− 借款（应为 0）。
/// 注意：总净值用**实际**持股（含盘中日内层实际股数），类别市值用**日内额度**；两者盘中可能不同，这是规格书的有意设计。

#include <map>
#include <optional>
#include <vector>

#include "domain/common/Result.h"
#include "domain/numeric/FixedPoint.h"
#include "domain/portfolio/PortfolioTypes.h"
#include "domain/portfolio/Position.h"
#include "domain/pricing/PriceResolver.h"
#include "domain/time/Time.h"

namespace ts {

/// @brief 估值所需的组合快照（某一时刻）。
struct PortfolioSnapshot {
  TimestampUtc asOf{};
  Money accountCash{};             ///< 账户现金（含未结算）
  Money pendingBuyReservation{};   ///< 在途买单占用（用自由现金的买单）
  Money borrowed{};                ///< 借款（RSK-11：应为 0）
  std::vector<InstrumentPosition> positions;
  std::map<InstrumentId, ResolvedPrice> prices;  ///< 每个持仓标的的当前价（ResolveCurrentPrice 的结果）
  std::optional<Money> brokerNetLiquidation;     ///< 券商 NetLiquidation（PF-08⑤ 核对用）
};

/// @brief 一个标的的估值明细。
struct InstrumentValuation {
  InstrumentId instrument{};
  AssetClass assetClass{AssetClass::A};
  Money coreValue{};          ///< Core 持股 × 当前价（含小数股）
  Money swingValue{};         ///< Swing 持股 × 当前价
  Money swingCash{};
  Money intradayQuotaValue{}; ///< 日内额度 × 当前价
  Money intradayCash{};
  Money classContribution{};  ///< 上面五项之和（计入所属类别）
  Money nonCoreValue{};       ///< PF-10③ 用：swingValue + swingCash + intradayQuotaValue + intradayCash
  bool priceUsableForTriggers{true};
  bool priceUsableForOrders{true};
};

/// @brief 组合估值结果。
struct PortfolioValuation {
  PerClass<Money> classValue{};    ///< 各类市值（C 类含 CASH）
  Money classTotal{};              ///< 三类合计
  Money freeCash{};                ///< 自由现金（可能为负）
  bool freeCashNegative{false};    ///< §4.1：为真时告警并禁止用自由现金买入
  PerClass<Ratio> actual{};        ///< Actual 比例
  PerClass<bool> classEvaluable{}; ///< 该类所有标的价格都可用于触发（PF-06：含过期行情标的的类别本次不评估；休市全部为 false）
  std::vector<InstrumentValuation> items;
};

/// @brief 计算 PF-07 口径的组合估值。
/// @return 失败：InvalidArgument（持仓缺少当前价、同一标的出现两次）、EmptyPortfolio（三类合计 ≤ 0 时无法算 Actual）。
/// @throws NumericError(Overflow)
/// @req PF-07, PF-07.AC1, §4.1 @ex EX-PF-01, EX-PF-02
Result<PortfolioValuation> ValuePortfolio(const PortfolioSnapshot& snapshot);

/// @brief 总净值（PF-08⑤）。@return 失败：InvalidArgument（缺当前价）。@throws NumericError(Overflow)
/// @req PF-08⑤
Result<Money> ComputeNetLiquidation(const PortfolioSnapshot& snapshot);

/// @brief 本地净值与券商 NetLiquidation 核对（PF-08⑤：相差 > 0.5% 时不生成再平衡计划并告警）。
/// @param tolerance 允许偏差（§4.6 默认 0.5%）
/// @return 成功 = 在容差内；失败：NetLiqDeviation（message 中写偏差值）、InvalidArgument（券商净值 ≤ 0）。
///         偏差 = |本地 − 券商| ÷ 券商净值，**严格大于**容差才失败，精确整数比较（06 Q-10）。
/// @req PF-08⑤, PF-08.AC4（偏差 0.6% 时计划不生成）
Status CheckNetLiquidationDeviation(Money localNetLiq, Money brokerNetLiq, Ratio tolerance);

}  // namespace ts
