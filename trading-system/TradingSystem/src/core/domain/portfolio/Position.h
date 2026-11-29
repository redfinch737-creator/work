#pragma once
/// @file Position.h
/// @brief 单个标的的层账本：三层股数、层额度、层现金、止损锚点、Swing 入场价、券商成本价（§4.1、PF-07、PF-08）。
///
/// 规则摘要：
/// - §4.1：Core = 持股中扣除 Swing、Intraday 后的部分；**小数股部分固定在 Core**，不参与卖出计算，保护单取整数部分。
/// - §4.1：层内卖出所得进入该层现金；层内买入只能用该层现金；层现金计入该标的所属类别，不计入 C 类。
/// - PF-08①：成本价 = 券商平均成本，只用于显示与对账（本系统不计算，只保存券商给的值）。
/// - PF-08②：止损锚点 = Core + Swing 的加权平均入场价；买入时按加权平均更新、卖出不变、不受再平衡基准影响。
///           EX-PF-08：100 股锚点 200，买入 50 股 @300 → 233.33；卖出后不变。适用哪些买入见待澄清 Q-08。
/// - PF-08③：Swing 入场价 = Swing 层加权平均买入价；从 Core 划给 Swing 的股数以划拨时刻最新价为入场价。
/// - 日内额度 = 前一交易日收盘后 Intraday 层应有的股数（PF-07）；AS-01 未确认前日内层锁定为 0（PF-14，P1a 界面）。

#include <cstdint>
#include <optional>

#include "domain/common/Result.h"
#include "domain/numeric/FixedPoint.h"
#include "domain/portfolio/PortfolioTypes.h"

namespace ts {

/// @brief 买入的来源（决定是否更新止损锚点，见待澄清 Q-08）。
enum class BuySource : std::uint8_t {
  Rebalance,       ///< 再平衡买入 Core（§4.2 第 4 行：锚点按加权平均更新）
  ManualToCore,    ///< 手动交易归层到 Core（PF-09①，P3b）
  SwingStrategy,   ///< 波段策略买入 Swing（P2/P3）
  IntradayRebuy,   ///< 日内回补（AUT-05，P4）
  InitialBuild,    ///< 初始建仓（PF-17，P3b）
};

/// @brief 一个标的的层账本状态。所有字段由业务线程修改（ARC-04②）。
struct InstrumentPosition {
  InstrumentId instrument{};
  AssetClass assetClass{AssetClass::A};

  Quantity core{};            ///< 含小数股部分
  Quantity swing{};           ///< 整数股（PF-14：整数股）
  Quantity intraday{};        ///< 当前日内层实际股数（盘中可能 < 额度）
  Quantity intradayQuota{};   ///< 日内额度（前一交易日收盘后的 Intraday 应有股数）
  bool intradayEnabledToday{false};  ///< PF-07.AC2：开盘后启动且无前一日持仓时为 false

  Money swingCash{};          ///< Swing 层现金
  Money intradayCash{};       ///< Intraday 层现金（收盘结算后）

  std::optional<Price> stopAnchor;  ///< 止损锚点（PF-08②）；无 Core/Swing 持股时为空
  std::optional<Price> swingEntry;  ///< Swing 入场价（PF-08③）；无 Swing 持股时为空
  std::optional<Price> brokerAvgCost;  ///< 券商平均成本（PF-08①），只显示与对账
};

/// @brief 总持股 = Core + Swing + Intraday。@throws NumericError(Overflow)
Quantity TotalShares(const InstrumentPosition& p);

/// @brief 某层的整数股（§4.1 小数股：只有 Core 可能含小数部分）。@req §4.1 @ex EX-PF-15
std::int64_t WholeSharesInLayer(const InstrumentPosition& p, Layer layer) noexcept;

/// @brief 某层可卖整数股 = 该层整数股 − 该层已有在途卖单数量（§4.1、RSK-04；保护单不扣，见两步法 P3a）。
/// @param pendingSellShares 该层在途卖单股数（整数）
/// @return ≥ 0；结果为负时返回 0。@ex EX-PF-15（10.5432 股 → 可卖 10）
std::int64_t SellableShares(const InstrumentPosition& p, Layer layer, std::int64_t pendingSellShares) noexcept;

/// @brief 记一笔买入成交到指定层。
/// @details
///   - Core / Swing 买入：按 Q-08 澄清结果决定是否更新止损锚点（新锚点 = (旧锚点 × 旧 Core+Swing 股数 + 价格 × 股数) ÷ 新股数，Price 精度 10⁻⁴、四舍五入远离零）；
///   - Swing 买入：Swing 入场价按加权平均更新；扣减 Swing 层现金（层内买入只能用层现金，不足返回错误）；
///   - Intraday 买入：扣减 Intraday 层现金（盘中现金差额不参与触发，PF-07）。
/// @return 失败：InvalidArgument（qty ≤ 0、price ≤ 0）、IntradayLayerDisabled、InsufficientShares/InvalidArgument（层现金不足）
/// @throws NumericError(Overflow)
/// @req PF-08②③, §4.1, §4.2 第 4 行 @ex EX-PF-08
Status ApplyBuyFill(InstrumentPosition& p, Layer layer, Quantity qty, Price price, BuySource source);

/// @brief 记一笔卖出成交（从指定层扣股数）。止损锚点不变（PF-08②）；Swing/Intraday 卖出所得进入该层现金（§4.1）；
///        Core 卖出所得进入自由现金（不在本结构内，由调用方记账）。
/// @return 失败：InvalidArgument、InsufficientShares（超过该层整数股；Core 的小数部分不可卖）
/// @throws NumericError(Overflow)
/// @req PF-08②, §4.1 @ex EX-PF-01, EX-PF-08（卖出后锚点不变）, EX-PF-15
Status ApplySellFill(InstrumentPosition& p, Layer layer, Quantity qty, Price price);

/// @brief 从 Core 划给 Swing（PF-14 拖动，P1a 界面）：记录 Swing 入场价（PF-08③，划拨时刻最新价；已有 Swing 持股时的合并方式见待澄清 Q-09）。
/// @return 失败：InvalidArgument（非整数股、≤ 0）、InsufficientShares（Core 整数股不足）
/// @req PF-08③
Status TransferCoreToSwing(InstrumentPosition& p, std::int64_t shares, Price latestPrice);

/// @brief 再平衡完成或对账后，用券商口径更新成本价（PF-08①、PF-08.AC2）。只保存，不计算。
void SetBrokerAverageCost(InstrumentPosition& p, std::optional<Price> brokerAvgCost) noexcept;

/// @brief 止损价（方式①）= 锚点 × (1 − Z)（§4.2 第 2 行）。
/// @return 无锚点时 NotFound。价格取整到 10⁻⁴（四舍五入远离零）；按最小价位取整的规则见待澄清 Q-08（EX-PF-08 写的是 221.67）。
/// @req PF-08②, RSK-01（P3a 使用）@ex EX-PF-08（233.33 × 0.95）
Result<Price> StopPriceFromAnchor(const InstrumentPosition& p, Ratio stopLossPct);

}  // namespace ts
