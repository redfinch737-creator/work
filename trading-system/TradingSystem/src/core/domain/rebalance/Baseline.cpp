#include "domain/rebalance/Baseline.h"

namespace ts {

namespace {
Status NegativeAmount() { return MakeError(ErrorCode::InvalidArgument, "ClassFlowAccumulator: amount must be >= 0"); }
}  // namespace

Status ClassFlowAccumulator::RecordTrade(AssetClass cls, Side side, Money amount, CashLeg leg) {
  if (amount.IsNegative()) return NegativeAmount();
  // 层现金在类内流动不计；C 类标的用自由现金买卖是 C 类内部（CASH ↔ 标的）流动，也不计（PF-06②）
  if (leg == CashLeg::LayerCash || cls == AssetClass::C) return OkStatus();
  const Money signedAmount = side == Side::Buy ? amount : -amount;
  netInflow_[cls] += signedAmount;
  netInflow_[AssetClass::C] -= signedAmount;
  return OkStatus();
}

Status ClassFlowAccumulator::RecordTransferIn(Money amount) {
  if (amount.IsNegative()) return NegativeAmount();
  netInflow_[AssetClass::C] += amount;
  return OkStatus();
}

Status ClassFlowAccumulator::RecordTransferOut(Money amount) {
  if (amount.IsNegative()) return NegativeAmount();
  netInflow_[AssetClass::C] -= amount;
  return OkStatus();
}

Status ClassFlowAccumulator::RecordCashDividend(AssetClass stockClass, Money amount) {
  if (amount.IsNegative()) return NegativeAmount();
  netInflow_[AssetClass::C] += amount;  // 分红到账计为 C 类流入（PF-13）
  dividends_[stockClass] += amount;     // 股票所在类加回分红
  return OkStatus();
}

void ClassFlowAccumulator::Reset() noexcept {
  netInflow_ = PerClass<Money>{};
  dividends_ = PerClass<Money>{};
}

PerClass<Money> ComputeClassPnL(const PerClass<Money>& currentClassValue, const RebalanceBaseline& baseline,
                                const ClassFlowAccumulator& flows) {
  // PF-06②：盈亏 = 当前类别市值 − 基准市值 − 期间净流入 + 期间该类标的收到的现金分红
  PerClass<Money> pnl;
  for (const auto cls : kAllClasses) {
    pnl[cls] = currentClassValue[cls] - baseline.classValue[cls] - flows.NetInflow()[cls] + flows.DividendsAddBack()[cls];
  }
  return pnl;
}

RebalanceBaseline MakeBaselineAtCompletion(TimestampUtc completedAt, const PerClass<Money>& classValueAtCompletion) {
  return RebalanceBaseline{completedAt, classValueAtCompletion};
}

}  // namespace ts
