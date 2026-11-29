/// @file PF_10_FeeEstimatorTest.cpp
/// @brief PF-10⑥ 预估手续费的真实模型（06-p0-clarifications Q-18：IBKR Pro Fixed，min(max(股数 × 0.005, 1.00), 成交额 × 1%)，结果四舍五入到 10⁻⁴）。
///        接口按 06 IR-01（FixedFeeEstimator 放在 RebalancePlanner.h）。

#include <gtest/gtest.h>

#include "TestHelpers.h"
#include "Trace.h"
#include "domain/rebalance/RebalancePlanner.h"

TEST(Unit_PF_10, T31_FixedFeeEstimatorMatchesQ18Table) {
  ts::testing::Trace({.req = "PF-10", .ac = "PF-10.AC1", .type = 'U'});
  using namespace ts;
  using namespace ts::testing;
  const FixedFeeEstimator fee(PxRaw(50) /*0.005/股*/, Usd(1) /*每单最低*/, Pp(1) /*成交额 1%*/);
  EXPECT_EQ(fee.Estimate(Con(1), Side::Buy, 25, Px(400)), UsdRaw(10'000));        // 0.125 → 1.00（上限 100）→ 1.0000
  EXPECT_EQ(fee.Estimate(Con(1), Side::Buy, 1'000, Px(50)), UsdRaw(50'000));      // 5.00
  EXPECT_EQ(fee.Estimate(Con(1), Side::Buy, 1, Px(10)), UsdRaw(1'000));           // min(1.00, 0.10) = 0.1000
  EXPECT_EQ(fee.Estimate(Con(1), Side::Sell, 10, PxRaw(5'000)), UsdRaw(500));     // 0.50 × 10 = 5 → 1% = 0.0500
  EXPECT_EQ(fee.Estimate(Con(1), Side::Buy, 1, PxRaw(123'456)), UsdRaw(1'235));   // 12.3456 × 1% = 0.123456 → 0.1235
  EXPECT_EQ(fee.Estimate(Con(1), Side::Buy, 0, Px(10)), Usd(0));                  // IR-01：0 股 → 0
}
