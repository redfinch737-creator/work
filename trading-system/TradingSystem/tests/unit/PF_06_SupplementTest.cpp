/// @file PF_06_SupplementTest.cpp
/// @brief P0 实现阶段补充（TST-01①）：三类触发器通过基类接口报告的编号、种类与启用状态（TriggerSet 按这些字段登记与查找）。

#include <gtest/gtest.h>

#include <memory>

#include "TestHelpers.h"
#include "Trace.h"
#include "domain/rebalance/Triggers.h"

using namespace ts;
using namespace ts::testing;

TEST(Unit_PF_06, T90_TriggersReportIdKindAndEnabledThroughInterface) {
  Trace({.req = "PF-06", .type = 'U'});
  const std::unique_ptr<IRebalanceTrigger> wd = std::make_unique<WeightDeviationTrigger>("wd", Pp(5), false);
  const std::unique_ptr<IRebalanceTrigger> pnl = std::make_unique<ClassPnLTrigger>("pnl", Pp(10));
  const std::unique_ptr<IRebalanceTrigger> per =
      std::make_unique<PeriodicTrigger>("per", PeriodicInterval::Quarterly, EtTimeOfDay{10, 0, 0}, true);
  EXPECT_EQ(wd->Id(), "wd");
  EXPECT_EQ(wd->Kind(), TriggerKind::WeightDeviation);
  EXPECT_FALSE(wd->Enabled());
  EXPECT_EQ(pnl->Id(), "pnl");
  EXPECT_EQ(pnl->Kind(), TriggerKind::ClassPnL);
  EXPECT_TRUE(pnl->Enabled());
  EXPECT_EQ(per->Id(), "per");
  EXPECT_EQ(per->Kind(), TriggerKind::Periodic);
  EXPECT_TRUE(per->Enabled());
}
