#include "domain/portfolio/IntradayQuota.h"

namespace ts {

Result<IntradayQuotaDecision> DetermineIntradayQuota(const IntradayQuotaInput& input) {
  using Basis = IntradayQuotaDecision::Basis;
  IntradayQuotaDecision d;
  // 06 C-06 判定顺序：
  // 1. AS-01 锁定 → 额度 0、禁用
  if (input.intradayLayerLocked) {
    d.basis = Basis::Locked;
    return d;
  }
  // 2. 有前一日收盘快照 → 额度 = 快照（不论是否晚启动）
  if (input.prevCloseIntradayShares) {
    d.basis = Basis::PrevCloseSnapshot;
    d.quota = *input.prevCloseIntradayShares;
    d.intradayEnabled = true;
    return d;
  }
  // 3/4. 无快照：开盘前启动视同 4（当日尚无成交）；有设定与券商持仓时反推前一日收盘总持股
  //      T₀ = 券商当前总持股 − Σ当日买入 + Σ当日卖出（全部层，layer 不参与）
  if (input.configuredIntradayShares && input.brokerCurrentShares) {
    Quantity t0 = *input.brokerCurrentShares;
    if (input.startedAfterOpen) {
      for (const auto& f : input.todaysFills) {
        if (f.instrument != input.instrument) continue;
        t0 = f.side == Side::Buy ? t0 - f.qty : t0 + f.qty;
      }
    }
    if (t0.IsNegative()) {
      return MakeError(ErrorCode::InvalidArgument, "DetermineIntradayQuota: inferred previous close shares < 0");
    }
    if (t0 >= *input.configuredIntradayShares) {
      d.basis = Basis::InferredFromBrokerAndFills;
      d.quota = *input.configuredIntradayShares;
      d.intradayEnabled = true;
      return d;
    }
  }
  // 5. 推算不了或撑不起设定的额度 → 当天禁用（PF-07.AC2）
  d.basis = Basis::Unavailable;
  return d;
}

}  // namespace ts
