/// @file PF_08_SupplementTest.cpp
/// @brief P0 实现阶段补充（TST-01①）：StopPriceFromAnchor 的参数校验（止损比例须在 [0, 1)，最小价位须 > 0；06 IR-06）。

#include <gtest/gtest.h>

#include "TestHelpers.h"
#include "Trace.h"
#include "domain/portfolio/Position.h"

using namespace ts;
using namespace ts::testing;

TEST(Unit_PF_08, T90_StopPriceRejectsOutOfRangeStopLossAndTick) {
  Trace({.req = "PF-08", .type = 'U'});
  InstrumentPosition p;
  p.core = Shares(10);
  p.stopAnchor = Px(100);
  EXPECT_EQ(StopPriceFromAnchor(p, Pp(-1)).code(), ErrorCode::InvalidArgument);
  EXPECT_EQ(StopPriceFromAnchor(p, Pp(100)).code(), ErrorCode::InvalidArgument);
  EXPECT_EQ(StopPriceFromAnchor(p, Pp(5), PxRaw(0)).code(), ErrorCode::InvalidArgument);
  const auto zero = StopPriceFromAnchor(p, Pp(0));
  ASSERT_TRUE(zero.ok());
  EXPECT_EQ(zero.value(), Px(100));
}

TEST(Unit_PF_08, T91_StopPriceIr06ExplicitTickAndSubDollarInference) {
  Trace({.req = "PF-08", .type = 'U'});
  InstrumentPosition p;
  p.core = Shares(10);
  // 06 IR-06 算例 1：锚点 1.0526、Z 5% → 精确值 0.99997 < 1 → 价位 0.0001 → 向上取 1.0000
  p.stopAnchor = PxRaw(10'526);
  auto r = StopPriceFromAnchor(p, Pp(5));
  ASSERT_TRUE(r.ok());
  EXPECT_EQ(r.value(), PxRaw(10'000));
  // 06 IR-06 算例 2：锚点 233.3333、minTick = 0.05 → 221.666635 → 221.70
  p.stopAnchor = PxRaw(2'333'333);
  r = StopPriceFromAnchor(p, Pp(5), PxRaw(500));
  ASSERT_TRUE(r.ok());
  EXPECT_EQ(r.value(), PxRaw(2'217'000));
}
