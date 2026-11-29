#pragma once
/// @file Baseline.h
/// @brief 再平衡基准与"自上次再平衡以来的类别盈亏"（PF-06②）。
///
/// 公式（规格书 §3.4 "PF-06② 类别盈亏公式"）：
/// - 类别盈亏 = 当前类别市值 − 基准市值 − 期间净流入 + 期间该类标的收到的现金分红。
/// - 期间净流入：
///   - A、B 类 = 买入该类标的金额 − 卖出该类标的金额（**层现金在类内流动，不算流入流出**）；
///   - C 类 = 其他类卖出转入 CASH 的金额 − 其他类买入从 CASH 支出的金额 + 资金转入 − 资金转出 + 分红到账。
///   - 手续费不扣回（算作亏损）。
/// - 基准市值与基准时间只在"再平衡完成"时重置（已成交标的按成交均价，其余按当时价格重算）；
///   资金转入转出、公司行动、手动交易**不重置**。PF-20 第 4 条：计划为空也视为一次再平衡完成。
/// - 成本价不参与触发（EX-PF-04）。

#include <optional>

#include "domain/common/Result.h"
#include "domain/numeric/FixedPoint.h"
#include "domain/portfolio/PortfolioTypes.h"
#include "domain/time/Time.h"

namespace ts {

/// @brief 再平衡基准（§1 术语）。
struct RebalanceBaseline {
  TimestampUtc at{};
  PerClass<Money> classValue{};
};

/// @brief 一笔交易的资金来源 / 去向（决定是否算作类别流入流出）。
enum class CashLeg : std::uint8_t {
  FreeCash,   ///< 用自由现金买 / 卖出所得进自由现金：A/B 类计流入流出，C 类反向计
  LayerCash,  ///< 用层现金买 / 卖出所得进层现金：类内流动，不计（§4.1）
};

/// @brief 自上次基准以来的资金流动累计。基准重置时清零。
class ClassFlowAccumulator {
 public:
  /// @brief 记一笔成交。cls = 标的所在类别；amount = 成交金额（正数，不含手续费）。
  /// @details 规则：cls 为 A/B 且 leg = FreeCash：买入 → cls 流入 +amount、C 流入 −amount；卖出反之。
  ///          cls 为 C（如 TLT）且 leg = FreeCash：C 类内部流动（CASH ↔ TLT），不计。
  ///          leg = LayerCash：不计。
  /// @return 失败：InvalidArgument（amount < 0）
  /// @req PF-06② @ex EX-PF-03
  Status RecordTrade(AssetClass cls, Side side, Money amount, CashLeg leg);

  /// @brief 资金转入（C 类流入，PF-11 不重置基准）。@return 失败：InvalidArgument（amount < 0）
  Status RecordTransferIn(Money amount);
  /// @brief 资金转出（C 类流出，PF-12③ 不重置基准）。
  Status RecordTransferOut(Money amount);

  /// @brief 现金分红到账：C 类流入 +amount，股票所在类别"加回分红"+amount（PF-13）。
  /// @param stockClass 发放分红的标的所在类别（可以是 C，如 TLT）
  Status RecordCashDividend(AssetClass stockClass, Money amount);

  [[nodiscard]] const PerClass<Money>& NetInflow() const noexcept { return netInflow_; }
  [[nodiscard]] const PerClass<Money>& DividendsAddBack() const noexcept { return dividends_; }

  /// @brief 基准重置时调用。
  void Reset() noexcept;

 private:
  PerClass<Money> netInflow_{};
  PerClass<Money> dividends_{};
};

/// @brief 计算各类"自上次再平衡以来的盈亏"。
/// @return 盈亏（可正可负）。@throws NumericError(Overflow)
/// @req PF-06②, PF-06.AC2/AC3 @ex EX-PF-03（40,000 − 30,000 − 10,000 = 0）, EX-PF-04, EX-PF-07, EX-PF-17（P1b）
PerClass<Money> ComputeClassPnL(const PerClass<Money>& currentClassValue, const RebalanceBaseline& baseline,
                                const ClassFlowAccumulator& flows);

/// @brief 再平衡完成（或 PF-20 第 4 条计划为空）时生成新基准。
/// @param classValueAtCompletion 已成交标的按成交均价、其余按当时价格重算后的类别市值（调用方负责按此口径算好）
/// @req PF-06②, PF-08.AC2, PF-20 第 4 条 @ex EX-PF-07
RebalanceBaseline MakeBaselineAtCompletion(TimestampUtc completedAt, const PerClass<Money>& classValueAtCompletion);

}  // namespace ts
