/// @file ARC_04_SupplementTest.cpp
/// @brief P0 实现阶段补充（TST-01①）：业务事件类别的英文名（日志用；越界值 "?"）。

#include <gtest/gtest.h>

#include "EnumNames.h"
#include "Trace.h"
#include "domain/events/BusinessEvent.h"

using namespace ts;
using namespace ts::testing;

TEST(Unit_ARC_04, T90_EventCategoryNames) {
  Trace({.req = "ARC-04", .type = 'U'});
  const auto names = AllEnumNames<EventCategory>([](EventCategory c) { return ToString(c); });
  const std::map<long long, std::string> expected = {{0, "BrokerReport"}, {1, "MarketData"}, {2, "BarClose"}, {3, "Timer"}, {4, "UserAction"}};
  EXPECT_EQ(names, expected);
}
