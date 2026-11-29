/// @file PF_20_SupplementTest.cpp
/// @brief P0 实现阶段补充（TST-01①）：抑制决定的英文名（PF-20 日志"已抑制"记录用；越界值 "?"）。

#include <gtest/gtest.h>

#include "EnumNames.h"
#include "Trace.h"
#include "domain/rebalance/TriggerSuppressor.h"

using namespace ts;
using namespace ts::testing;

TEST(Unit_PF_20, T90_SuppressionDecisionNames) {
  Trace({.req = "PF-20", .type = 'U'});
  const auto names = AllEnumNames<SuppressionDecision>([](SuppressionDecision d) { return ToString(d); });
  const std::map<long long, std::string> expected = {{0, "Emit"},
                                                     {1, "SuppressedPendingEvent"},
                                                     {2, "SuppressedCooldown"},
                                                     {3, "DeferredToNextOpen"},
                                                     {4, "SuppressedPlanExecuting"},
                                                     {5, "SuppressedClassPaused"},
                                                     {6, "SuppressedReadOnly"}};
  EXPECT_EQ(names, expected);
}
