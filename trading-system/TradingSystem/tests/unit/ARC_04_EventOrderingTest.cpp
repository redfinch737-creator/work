/// @file ARC_04_EventOrderingTest.cpp
/// @brief ARC-04.AC2：同一时间戳的 5 类事件打乱输入顺序运行 10 次，处理顺序相同（EX-AD-12）；
///        排序键 (时间戳, 类别优先级, 入队序号)，优先级：券商回报 > 行情 > K 线收盘 > 定时器 > 用户操作。

#include <gtest/gtest.h>

#include <algorithm>
#include <random>
#include <string>
#include <vector>

#include "FakeClock.h"
#include "TestHelpers.h"
#include "Trace.h"
#include "app/ReplayEngine.h"
#include "domain/events/BusinessEvent.h"

using namespace ts;
using namespace ts::testing;

namespace {

BusinessEvent Ev(TimestampUtc t, EventCategory c, std::string name, std::uint64_t seq = 0) {
  BusinessEvent e;
  e.time = t;
  e.category = c;
  e.name = std::move(name);
  e.sequence = seq;
  return e;
}

class RecordingHandler final : public app::IBusinessEventHandler {
 public:
  explicit RecordingHandler(const IClock* clock = nullptr) : clock_(clock) {}
  Status Handle(const BusinessEvent& e) override {
    names.push_back(e.name);
    if (clock_ != nullptr) clockAtHandle.push_back(clock_->NowUtc());
    if (failOn == e.name) return MakeError(ErrorCode::IoError, "handler failed");
    return OkStatus();
  }
  std::vector<std::string> names;
  std::vector<TimestampUtc> clockAtHandle;
  std::string failOn;

 private:
  const IClock* clock_;
};

}  // namespace

TEST(Unit_ARC_04, T01_EventOrderLessIsTimeThenCategoryThenSequence) {
  Trace({.req = "ARC-04", .ac = "ARC-04.AC2", .ex = "EX-AD-12", .type = 'U'});
  const auto t = Utc(2026, 3, 9, 15, 0);
  EXPECT_TRUE(EventOrderLess(Ev(t, EventCategory::UserAction, "a", 1), Ev(t + Duration{1}, EventCategory::BrokerReport, "b", 0)));
  EXPECT_TRUE(EventOrderLess(Ev(t, EventCategory::BrokerReport, "a", 9), Ev(t, EventCategory::MarketData, "b", 1)));
  EXPECT_TRUE(EventOrderLess(Ev(t, EventCategory::MarketData, "a", 9), Ev(t, EventCategory::BarClose, "b", 1)));
  EXPECT_TRUE(EventOrderLess(Ev(t, EventCategory::BarClose, "a", 9), Ev(t, EventCategory::Timer, "b", 1)));
  EXPECT_TRUE(EventOrderLess(Ev(t, EventCategory::Timer, "a", 9), Ev(t, EventCategory::UserAction, "b", 1)));
  EXPECT_TRUE(EventOrderLess(Ev(t, EventCategory::Timer, "a", 1), Ev(t, EventCategory::Timer, "b", 2)));
  EXPECT_FALSE(EventOrderLess(Ev(t, EventCategory::Timer, "a", 2), Ev(t, EventCategory::Timer, "b", 2)));
  EXPECT_FALSE(EventOrderLess(Ev(t, EventCategory::MarketData, "a", 1), Ev(t, EventCategory::BrokerReport, "b", 9)));
}

TEST(Unit_ARC_04, T02_QueueAssignsSequenceAndPopsInOrder) {
  Trace({.req = "ARC-04", .ac = "ARC-04.AC2", .type = 'U'});
  BusinessEventQueue q;
  const auto t = Utc(2026, 3, 9, 15, 0);
  EXPECT_EQ(q.Post(Ev(t, EventCategory::UserAction, "u", 777)), 1u);  // 调用方填的序号被覆盖
  EXPECT_EQ(q.Post(Ev(t, EventCategory::BrokerReport, "b")), 2u);
  EXPECT_EQ(q.Post(Ev(t + Seconds(5), EventCategory::BrokerReport, "late")), 3u);
  EXPECT_EQ(q.Post(Ev(t, EventCategory::UserAction, "u2")), 4u);
  EXPECT_EQ(q.Size(), 4u);
  EXPECT_FALSE(q.PopDue(t - Duration{1}).has_value());
  auto e = q.PopDue(t);
  ASSERT_TRUE(e.has_value());
  EXPECT_EQ(e->name, "b");
  EXPECT_EQ(e->sequence, 2u);
  e = q.PopDue(t);
  ASSERT_TRUE(e.has_value());
  EXPECT_EQ(e->name, "u");
  EXPECT_EQ(e->sequence, 1u);
  e = q.PopDue(t);
  ASSERT_TRUE(e.has_value());
  EXPECT_EQ(e->name, "u2");
  EXPECT_FALSE(q.PopDue(t).has_value());
  e = q.PopNext();
  ASSERT_TRUE(e.has_value());
  EXPECT_EQ(e->name, "late");
  EXPECT_FALSE(q.PopNext().has_value());
  EXPECT_EQ(q.Size(), 0u);
}

TEST(Unit_ARC_04, T03_FiveCategoriesShuffledTenTimesProcessedIdentically) {
  Trace({.req = "ARC-04", .ac = "ARC-04.AC2", .ex = "EX-AD-12", .type = 'U'});
  const auto t = Utc(2026, 3, 9, 15, 0);
  std::vector<BusinessEvent> base = {
      Ev(t, EventCategory::UserAction, "user:approve"), Ev(t, EventCategory::Timer, "timer:rebalance_eval"),
      Ev(t, EventCategory::BarClose, "bar_close_1m"),   Ev(t, EventCategory::MarketData, "tick:SPY"),
      Ev(t, EventCategory::BrokerReport, "execDetails"),
  };
  const std::vector<std::string> expected = {"execDetails", "tick:SPY", "bar_close_1m", "timer:rebalance_eval", "user:approve"};
  std::mt19937 rng(20261129u);  // 固定种子：可复现
  for (int run = 0; run < 10; ++run) {
    std::vector<BusinessEvent> shuffled = base;
    std::shuffle(shuffled.begin(), shuffled.end(), rng);
    fakes::FakeClock clock(t - Minutes(1));
    BusinessEventQueue queue;
    app::ReplayEngine engine(clock, queue);
    RecordingHandler h;
    ASSERT_TRUE(engine.Run(app::ReplayScript{shuffled}, h).ok()) << "run " << run;
    EXPECT_EQ(h.names, expected) << "run " << run;
    ASSERT_EQ(engine.Processed().size(), 5u);
    for (std::size_t i = 0; i < 5; ++i) {
      EXPECT_EQ(engine.Processed()[i].name, expected[i]);
      EXPECT_EQ(engine.Processed()[i].time, t);
      EXPECT_EQ(static_cast<int>(engine.Processed()[i].category), static_cast<int>(i));
    }
  }
}

TEST(Unit_ARC_04, T04_SameTimeSameCategoryKeepsScriptOrder) {
  Trace({.req = "ARC-04", .ac = "ARC-04.AC2", .ex = "EX-AD-12", .type = 'U'});
  const auto t = Utc(2026, 3, 9, 15, 0);
  fakes::FakeClock clock(t);
  BusinessEventQueue queue;
  app::ReplayEngine engine(clock, queue);
  RecordingHandler h;
  const app::ReplayScript script{{Ev(t, EventCategory::BrokerReport, "orderStatus#1"), Ev(t, EventCategory::BrokerReport, "orderStatus#2"),
                                  Ev(t, EventCategory::BrokerReport, "orderStatus#3")}};
  ASSERT_TRUE(engine.Run(script, h).ok());
  EXPECT_EQ(h.names, (std::vector<std::string>{"orderStatus#1", "orderStatus#2", "orderStatus#3"}));
  ASSERT_EQ(engine.Processed().size(), 3u);
  EXPECT_LT(engine.Processed()[0].sequence, engine.Processed()[1].sequence);
  EXPECT_LT(engine.Processed()[1].sequence, engine.Processed()[2].sequence);
}

TEST(Unit_ARC_04, T05_ClockAdvancedToEventTimeAndTimersFireInBetween) {
  Trace({.req = "ARC-04,NFR-08", .ac = "ARC-04.AC2", .type = 'U'});
  const auto t0 = Utc(2026, 3, 9, 15, 0);
  fakes::FakeClock clock(t0);
  BusinessEventQueue queue;
  app::ReplayEngine engine(clock, queue);
  RecordingHandler h(&clock);
  clock.ScheduleAt(t0 + Seconds(5), [&](TimerId, TimestampUtc) { h.names.push_back("timer@5s"); });
  const app::ReplayScript script{{Ev(t0 + Seconds(10), EventCategory::MarketData, "tick@10s"), Ev(t0 + Seconds(2), EventCategory::MarketData, "tick@2s")}};
  ASSERT_TRUE(engine.Run(script, h).ok());
  EXPECT_EQ(h.names, (std::vector<std::string>{"tick@2s", "timer@5s", "tick@10s"}));
  ASSERT_EQ(h.clockAtHandle.size(), 2u);
  EXPECT_EQ(h.clockAtHandle[0], t0 + Seconds(2));
  EXPECT_EQ(h.clockAtHandle[1], t0 + Seconds(10));
  EXPECT_EQ(clock.NowUtc(), t0 + Seconds(10));
}

TEST(Unit_ARC_04, T06_ReplayRejectsPastEventsAndPropagatesHandlerError) {
  Trace({.req = "ARC-04", .ac = "ARC-04.AC2", .type = 'U'});
  const auto t0 = Utc(2026, 3, 9, 15, 0);
  {
    fakes::FakeClock clock(t0);
    BusinessEventQueue queue;
    app::ReplayEngine engine(clock, queue);
    RecordingHandler h;
    const Status s = engine.Run(app::ReplayScript{{Ev(t0 - Seconds(1), EventCategory::Timer, "past")}}, h);
    ASSERT_FALSE(s.ok());
    EXPECT_EQ(s.error().code, ErrorCode::InvalidArgument);
  }
  {
    fakes::FakeClock clock(t0);
    BusinessEventQueue queue;
    app::ReplayEngine engine(clock, queue);
    RecordingHandler h;
    h.failOn = "second";
    const app::ReplayScript script{{Ev(t0, EventCategory::Timer, "first"), Ev(t0 + Seconds(1), EventCategory::Timer, "second"),
                                    Ev(t0 + Seconds(2), EventCategory::Timer, "third")}};
    const Status s = engine.Run(script, h);
    ASSERT_FALSE(s.ok());
    EXPECT_EQ(s.error().code, ErrorCode::IoError);
    EXPECT_EQ(h.names, (std::vector<std::string>{"first", "second"})) << "handler 失败后回放中止";
  }
}
