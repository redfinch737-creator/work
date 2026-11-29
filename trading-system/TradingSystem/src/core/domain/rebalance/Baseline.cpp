#include "domain/rebalance/Baseline.h"

#include "domain/common/Stub.h"

namespace ts {

Status ClassFlowAccumulator::RecordTrade(AssetClass /*cls*/, Side /*side*/, Money /*amount*/, CashLeg /*leg*/) { TS_NOT_IMPLEMENTED(); }
Status ClassFlowAccumulator::RecordTransferIn(Money /*amount*/) { TS_NOT_IMPLEMENTED(); }
Status ClassFlowAccumulator::RecordTransferOut(Money /*amount*/) { TS_NOT_IMPLEMENTED(); }
Status ClassFlowAccumulator::RecordCashDividend(AssetClass /*stockClass*/, Money /*amount*/) { TS_NOT_IMPLEMENTED(); }
void ClassFlowAccumulator::Reset() noexcept {}

PerClass<Money> ComputeClassPnL(const PerClass<Money>& /*currentClassValue*/, const RebalanceBaseline& /*baseline*/,
                                const ClassFlowAccumulator& /*flows*/) {
  return PerClass<Money>{};
}

RebalanceBaseline MakeBaselineAtCompletion(TimestampUtc /*completedAt*/, const PerClass<Money>& /*classValueAtCompletion*/) {
  return RebalanceBaseline{};
}

}  // namespace ts
