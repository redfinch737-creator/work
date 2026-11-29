/// @file PF_20_TriggerSuppressorTest.cpp
/// @brief PF-20 / §4.3 事件抑制与冷却：规则 1、2（EX-PF-05，Q-14）、3、5、6、7、8 与判定顺序 8→7→6→1→2→3；规则 4 见 PF_20_RebalanceMonitorTest。
///        "下一个交易日开盘"用 TD-CAL-01 日历。

#include <gtest/gtest.h>

#include "TestHelpers.h"
#include "Trace.h"
#include "domain/rebalance/TriggerSuppressor.h"

using namespace ts;
using namespace ts::testing;

namespace {

TriggerHit Hit(std::int64_t magnitudeRaw, AssetClass cls = AssetClass::A, std::string id = "wd",
               TriggerKind kind = TriggerKind::WeightDeviation) {
  TriggerHit h;
  h.triggerId = std::move(id);
  h.kind = kind;
  h.assetClass = cls;
  h.magnitude = RatioRaw(magnitudeRaw);
  return h;
}

SuppressionKey Key(AssetClass cls = AssetClass::A, std::string id = "wd") { return SuppressionKey{std::move(id), cls}; }

SuppressionDecision D(const TriggerSuppressor& s, const TriggerHit& h, TimestampUtc t, const SuppressionContext& ctx = {}) {
  const auto r = s.Decide(h, t, ctx);
  EXPECT_TRUE(r.ok()) << (r.ok() ? "" : r.error().message);
  return r.ok() ? r.value() : SuppressionDecision::SuppressedReadOnly;
}

struct SuppressorFixture {
  std::unique_ptr<DataTradingCalendar> cal = LoadTdCalendar();
  std::unique_ptr<TriggerSuppressor> s;
  SuppressorFixture() {
    if (cal) s = std::make_unique<TriggerSuppressor>(SuppressionConfig{}, *cal);
  }
};

#define TS_NEED_CAL(f) ASSERT_NE((f).cal, nullptr) << "TD-CAL-01 日历未能加载"

}  // namespace

TEST(Unit_PF_20, T01_AtMostOnePendingEventPerTriggerAndClass) {
  Trace({.req = "PF-20", .ac = "PF-20.AC1", .dataset = "TD-CAL-01", .rule = "§4.3#1", .type = 'U'});
  SuppressorFixture f;
  TS_NEED_CAL(f);
  const auto t = Utc(2026, 3, 9, 14, 0);
  EXPECT_EQ(D(*f.s, Hit(60'000), t), SuppressionDecision::Emit);
  ASSERT_TRUE(f.s->OnEventRaised(Key(), 1, RatioRaw(60'000), t).ok());
  EXPECT_EQ(f.s->PendingCount(Key()), 1u);
  for (int m = 1; m <= 60; ++m) {
    EXPECT_EQ(D(*f.s, Hit(60'000 + m * 100), t + Minutes(m)), SuppressionDecision::SuppressedPendingEvent);
    EXPECT_LE(f.s->PendingCount(Key()), 1u);
  }
  EXPECT_EQ(f.s->OnEventRaised(Key(), 2, RatioRaw(61'000), t + Minutes(61)).code(), ErrorCode::AlreadyExists);
  EXPECT_EQ(D(*f.s, Hit(60'000, AssetClass::C), t), SuppressionDecision::Emit) << "不同类别是不同的键";
  EXPECT_EQ(D(*f.s, Hit(100'000, AssetClass::A, "pnl", TriggerKind::ClassPnL), t), SuppressionDecision::Emit) << "不同触发器是不同的键";
}

TEST(Unit_PF_20, T02_RejectedEventCoolsDownForTheRestOfTheDay_ExPf05) {
  // EX-PF-05 / Q-14：3/9 10:00 ET 生成（5.2），10:05 否决 → 当天偏离保持 5.2 一律冷却；11:05 扩大到 7.3 → 新事件
  Trace({.req = "PF-20", .ac = "PF-20.AC2", .ex = "EX-PF-05", .dataset = "TD-CAL-01", .rule = "§4.3#2", .type = 'U'});
  SuppressorFixture f;
  TS_NEED_CAL(f);
  const auto raised = Utc(2026, 3, 9, 14, 0);  // 10:00 EDT
  ASSERT_EQ(D(*f.s, Hit(52'000), raised), SuppressionDecision::Emit);
  ASSERT_TRUE(f.s->OnEventRaised(Key(), 1, RatioRaw(52'000), raised).ok());
  ASSERT_TRUE(f.s->OnEventClosed(1, EventOutcome::Rejected, raised + Minutes(5)).ok());
  EXPECT_EQ(f.s->PendingCount(Key()), 0u);
  int emits = 0;
  for (auto t = raised + Minutes(6); t < Utc(2026, 3, 9, 20, 0); t = t + Minutes(1)) {
    emits += D(*f.s, Hit(52'000), t) == SuppressionDecision::Emit ? 1 : 0;
  }
  EXPECT_EQ(emits, 0) << "偏离 5.2 不变：当天只有最初的 1 个事件";
  EXPECT_TRUE(f.s->InCooldown(Key(), Utc(2026, 3, 9, 19, 59)));
  EXPECT_EQ(D(*f.s, Hit(73'000), Utc(2026, 3, 9, 15, 5)), SuppressionDecision::Emit) << "7.3 ≥ 5.2 + 2";
}

TEST(Unit_PF_20, T03_CooldownIncreaseThresholdIsInclusiveAndUsesAbsoluteValue) {
  Trace({.req = "PF-20", .ac = "PF-20.AC2", .ex = "EX-PF-05", .dataset = "TD-CAL-01", .rule = "§4.3#2", .type = 'U'});
  SuppressorFixture f;
  TS_NEED_CAL(f);
  const auto raised = Utc(2026, 3, 9, 14, 0);
  ASSERT_TRUE(f.s->OnEventRaised(Key(), 1, RatioRaw(52'000), raised).ok());
  ASSERT_TRUE(f.s->OnEventClosed(1, EventOutcome::Rejected, raised + Minutes(5)).ok());
  const auto t = Utc(2026, 3, 9, 15, 5);
  EXPECT_EQ(D(*f.s, Hit(72'000), t), SuppressionDecision::Emit) << "正好 +2 个百分点（≥ 含等于）";
  EXPECT_EQ(D(*f.s, Hit(71'900), t), SuppressionDecision::SuppressedCooldown);
  // 方向反转（修复轮 A4-12 / D-10①：输入不再与上一行相同）：+5.2 → 带符号 −7.2 个百分点。
  // 用权重偏离触发器从组合比例算出命中：A 类 Actual 0.328000、有效目标 0.400000 → Actual − 目标 = −0.072000，
  // magnitude = |−0.072000| = 0.072000（raw 72,000）≥ 5.2 + 2 → Emit
  WeightDeviationTrigger wd("wd", Pp(5));
  TriggerContext c;
  c.now = t + Minutes(1);
  c.actual[AssetClass::A] = RatioRaw(328'000);
  c.actual[AssetClass::B] = RatioRaw(336'000);
  c.actual[AssetClass::C] = RatioRaw(336'000);
  c.effectiveTarget[AssetClass::A] = RatioRaw(400'000);
  c.effectiveTarget[AssetClass::B] = RatioRaw(300'000);
  c.effectiveTarget[AssetClass::C] = RatioRaw(300'000);
  c.classValue[AssetClass::A] = Usd(32'800);
  c.classValue[AssetClass::B] = Usd(33'600);
  c.classValue[AssetClass::C] = Usd(33'600);
  c.classEvaluable[AssetClass::A] = true;  // 只评估 A（B、C 偏离 3.6pp 本来也不命中）
  const auto hits = wd.Evaluate(c);
  ASSERT_TRUE(hits.ok()) << hits.error().message;
  ASSERT_EQ(hits.value().size(), 1u);
  const TriggerHit& reversed = hits.value()[0];
  ASSERT_TRUE(reversed.assetClass.has_value());
  EXPECT_EQ(*reversed.assetClass, AssetClass::A);
  EXPECT_EQ(reversed.triggerId, "wd");
  EXPECT_EQ(reversed.magnitude, RatioRaw(72'000)) << "magnitude 为偏离的绝对值";
  EXPECT_LT(c.actual[AssetClass::A], c.effectiveTarget[AssetClass::A]) << "样本设计：偏离方向与上次 +5.2 相反";
  EXPECT_EQ(D(*f.s, reversed, t + Minutes(1)), SuppressionDecision::Emit);
}

TEST(Unit_PF_20, T04_CooldownEndsAtNextTradingDayOpen) {
  Trace({.req = "PF-20", .ac = "PF-20.AC2", .dataset = "TD-CAL-01", .rule = "§4.3#2,§4.5 h", .type = 'U'});
  SuppressorFixture f;
  TS_NEED_CAL(f);
  ASSERT_TRUE(f.s->OnEventRaised(Key(), 1, RatioRaw(52'000), Utc(2026, 3, 9, 14, 0)).ok());
  ASSERT_TRUE(f.s->OnEventClosed(1, EventOutcome::Rejected, Utc(2026, 3, 9, 14, 5)).ok());
  EXPECT_TRUE(f.s->InCooldown(Key(), Utc(2026, 3, 10, 13, 29, 59, 999)));
  EXPECT_FALSE(f.s->InCooldown(Key(), Utc(2026, 3, 10, 13, 30)));
  EXPECT_EQ(D(*f.s, Hit(52'000), Utc(2026, 3, 10, 13, 31)), SuppressionDecision::Emit);
  // 周五否决 → 冷却到下周一开盘
  ASSERT_TRUE(f.s->OnEventRaised(Key(AssetClass::B), 2, RatioRaw(52'000), Utc(2026, 3, 6, 15, 0)).ok());
  ASSERT_TRUE(f.s->OnEventClosed(2, EventOutcome::Rejected, Utc(2026, 3, 6, 15, 5)).ok());
  EXPECT_TRUE(f.s->InCooldown(Key(AssetClass::B), Utc(2026, 3, 9, 13, 29)));
  EXPECT_FALSE(f.s->InCooldown(Key(AssetClass::B), Utc(2026, 3, 9, 13, 30)));
  // 交易日以美东 04:00 为界：3/10 03:00Z（= 3/9 23:00 EDT）结束 → 交易日 3/9 → 3/10 开盘解除
  ASSERT_TRUE(f.s->OnEventRaised(Key(AssetClass::C), 3, RatioRaw(52'000), Utc(2026, 3, 9, 19, 0)).ok());
  ASSERT_TRUE(f.s->OnEventClosed(3, EventOutcome::TimeoutCancelled, Utc(2026, 3, 10, 3, 0)).ok());
  EXPECT_FALSE(f.s->InCooldown(Key(AssetClass::C), Utc(2026, 3, 10, 13, 30)));
  // 3/10 09:00Z（= 05:00 EDT，交易日 3/10）结束 → 3/11 开盘才解除
  ASSERT_TRUE(f.s->OnEventRaised(Key(AssetClass::A, "pnl"), 4, RatioRaw(100'000), Utc(2026, 3, 10, 8, 0)).ok());
  ASSERT_TRUE(f.s->OnEventClosed(4, EventOutcome::Voided, Utc(2026, 3, 10, 9, 0)).ok());
  EXPECT_TRUE(f.s->InCooldown(Key(AssetClass::A, "pnl"), Utc(2026, 3, 10, 13, 30)));
  EXPECT_FALSE(f.s->InCooldown(Key(AssetClass::A, "pnl"), Utc(2026, 3, 11, 13, 30)));
}

TEST(Unit_PF_20, T05_ApprovedEventDoesNotCoolDown) {
  Trace({.req = "PF-20", .ac = "PF-20.AC2", .dataset = "TD-CAL-01", .rule = "§4.3#2", .type = 'U'});
  SuppressorFixture f;
  TS_NEED_CAL(f);
  ASSERT_TRUE(f.s->OnEventRaised(Key(), 1, RatioRaw(52'000), Utc(2026, 3, 9, 14, 0)).ok());
  ASSERT_TRUE(f.s->OnEventClosed(1, EventOutcome::Approved, Utc(2026, 3, 9, 14, 5)).ok());
  EXPECT_FALSE(f.s->InCooldown(Key(), Utc(2026, 3, 9, 14, 6)));
  EXPECT_EQ(D(*f.s, Hit(52'000), Utc(2026, 3, 9, 14, 6)), SuppressionDecision::Emit);
  EXPECT_EQ(f.s->OnEventClosed(99, EventOutcome::Rejected, Utc(2026, 3, 9, 14, 7)).code(), ErrorCode::NotFound);
}

TEST(Unit_PF_20, T06_PnLCooldownNeedsHalfOfY) {
  // Q-14：盈亏触发器 10.0% 生成，冷却中 15.0% → 新事件；14.99% → 仍冷却
  Trace({.req = "PF-20", .ac = "PF-20.AC2", .dataset = "TD-CAL-01", .rule = "§4.3#2", .type = 'U'});
  SuppressorFixture f;
  TS_NEED_CAL(f);
  const auto pk = Key(AssetClass::B, "pnl");
  ASSERT_TRUE(f.s->OnEventRaised(pk, 1, RatioRaw(100'000), Utc(2026, 3, 9, 14, 0)).ok());
  ASSERT_TRUE(f.s->OnEventClosed(1, EventOutcome::Rejected, Utc(2026, 3, 9, 14, 5)).ok());
  const auto t = Utc(2026, 3, 9, 15, 0);
  EXPECT_EQ(D(*f.s, Hit(149'900, AssetClass::B, "pnl", TriggerKind::ClassPnL), t), SuppressionDecision::SuppressedCooldown);
  EXPECT_EQ(D(*f.s, Hit(150'000, AssetClass::B, "pnl", TriggerKind::ClassPnL), t), SuppressionDecision::Emit);
}

TEST(Unit_PF_20, T07_TriggerWithinLast30MinutesDeferredToNextOpen) {
  // §4.3#3：15:35 成立的触发推迟到下一交易日开盘后重新评估；提前收盘日按实际收盘（13:00）
  Trace({.req = "PF-20", .ac = "PF-20.AC3", .dataset = "TD-CAL-01", .rule = "§4.3#3,§4.5", .type = 'U'});
  SuppressorFixture f;
  TS_NEED_CAL(f);
  EXPECT_EQ(D(*f.s, Hit(60'000), Utc(2026, 3, 9, 19, 35)), SuppressionDecision::DeferredToNextOpen);  // 15:35 EDT
  EXPECT_EQ(D(*f.s, Hit(60'000), Utc(2026, 3, 9, 19, 29)), SuppressionDecision::Emit);               // 15:29 EDT
  EXPECT_EQ(D(*f.s, Hit(60'000), Utc(2026, 3, 10, 13, 31)), SuppressionDecision::Emit);              // 次日 09:31
  EXPECT_EQ(D(*f.s, Hit(60'000), Utc(2026, 11, 27, 17, 31)), SuppressionDecision::DeferredToNextOpen);  // 提前收盘日 12:31 EST
  EXPECT_EQ(D(*f.s, Hit(60'000), Utc(2026, 11, 27, 17, 29)), SuppressionDecision::Emit);               // 12:29 EST
  // 06 C-05：区间 [收盘 − 30 分钟, 收盘)，恰好收盘 − 30 分钟成立的触发也推迟
  EXPECT_EQ(D(*f.s, Hit(60'000), Utc(2026, 3, 9, 19, 30)), SuppressionDecision::DeferredToNextOpen);   // 15:30:00 EDT
  EXPECT_EQ(D(*f.s, Hit(60'000), Utc(2026, 11, 27, 17, 30)), SuppressionDecision::DeferredToNextOpen); // 提前收盘日 12:30:00 EST
}

TEST(Unit_PF_20, T08_PlanExecutingSuppressesSameClassOnly) {
  Trace({.req = "PF-20", .ac = "PF-20.AC6", .dataset = "TD-CAL-01", .rule = "§4.3#6", .type = 'U'});
  SuppressorFixture f;
  TS_NEED_CAL(f);
  SuppressionContext ctx;
  ctx.classPlanExecuting[AssetClass::A] = true;
  const auto t = Utc(2026, 3, 9, 15, 0);
  EXPECT_EQ(D(*f.s, Hit(60'000, AssetClass::A), t, ctx), SuppressionDecision::SuppressedPlanExecuting);
  EXPECT_EQ(D(*f.s, Hit(60'000, AssetClass::B), t, ctx), SuppressionDecision::Emit);
}

TEST(Unit_PF_20, T09_PausedClassProducesNoEventsUntilResumed) {
  Trace({.req = "PF-20", .ac = "PF-20.AC7", .dataset = "TD-CAL-01", .rule = "§4.3#7", .type = 'U'});
  SuppressorFixture f;
  TS_NEED_CAL(f);
  f.s->PauseClass(AssetClass::B, "该类因 Swing/Intraday 过大无法达标");
  EXPECT_TRUE(f.s->IsClassPaused(AssetClass::B));
  EXPECT_FALSE(f.s->IsClassPaused(AssetClass::A));
  const auto t = Utc(2026, 3, 9, 15, 0);
  for (int m = 0; m < 30; ++m) EXPECT_EQ(D(*f.s, Hit(90'000, AssetClass::B), t + Minutes(m)), SuppressionDecision::SuppressedClassPaused);
  f.s->ResumeClass(AssetClass::B);
  EXPECT_FALSE(f.s->IsClassPaused(AssetClass::B));
  EXPECT_EQ(D(*f.s, Hit(90'000, AssetClass::B), t + Minutes(31)), SuppressionDecision::Emit);
}

TEST(Unit_PF_20, T10_ReadOnlySuppressesEverything) {
  Trace({.req = "PF-20", .ac = "PF-20.AC8", .dataset = "TD-CAL-01", .rule = "§4.3#8", .type = 'U'});
  SuppressorFixture f;
  TS_NEED_CAL(f);
  SuppressionContext ctx;
  ctx.readOnly = true;
  const auto t = Utc(2026, 3, 9, 15, 0);
  for (const auto cls : kAllClasses) EXPECT_EQ(D(*f.s, Hit(60'000, cls), t, ctx), SuppressionDecision::SuppressedReadOnly);
}

TEST(Unit_PF_20, T11_DecisionOrder8_7_6_1_2_3) {
  Trace({.req = "PF-20", .ac = "PF-20.AC1,PF-20.AC2,PF-20.AC3,PF-20.AC6,PF-20.AC7,PF-20.AC8", .dataset = "TD-CAL-01",
         .rule = "§4.3", .type = 'U'});
  SuppressorFixture f;
  TS_NEED_CAL(f);
  const auto nearClose = Utc(2026, 3, 9, 19, 40);
  // 键 A：有未处理事件；键 B：冷却中
  ASSERT_TRUE(f.s->OnEventRaised(Key(AssetClass::A), 1, RatioRaw(60'000), Utc(2026, 3, 9, 14, 0)).ok());
  ASSERT_TRUE(f.s->OnEventRaised(Key(AssetClass::B), 2, RatioRaw(60'000), Utc(2026, 3, 9, 14, 0)).ok());
  ASSERT_TRUE(f.s->OnEventClosed(2, EventOutcome::Rejected, Utc(2026, 3, 9, 14, 5)).ok());
  f.s->PauseClass(AssetClass::A, "x");
  SuppressionContext all;
  all.readOnly = true;
  all.classPlanExecuting[AssetClass::A] = true;
  EXPECT_EQ(D(*f.s, Hit(60'000, AssetClass::A), nearClose, all), SuppressionDecision::SuppressedReadOnly);       // 8
  all.readOnly = false;
  EXPECT_EQ(D(*f.s, Hit(60'000, AssetClass::A), nearClose, all), SuppressionDecision::SuppressedClassPaused);    // 7
  f.s->ResumeClass(AssetClass::A);
  EXPECT_EQ(D(*f.s, Hit(60'000, AssetClass::A), nearClose, all), SuppressionDecision::SuppressedPlanExecuting);  // 6
  all.classPlanExecuting[AssetClass::A] = false;
  EXPECT_EQ(D(*f.s, Hit(60'000, AssetClass::A), nearClose, all), SuppressionDecision::SuppressedPendingEvent);   // 1
  EXPECT_EQ(D(*f.s, Hit(60'000, AssetClass::B), nearClose, all), SuppressionDecision::SuppressedCooldown);       // 2
  EXPECT_EQ(D(*f.s, Hit(60'000, AssetClass::C), nearClose, all), SuppressionDecision::DeferredToNextOpen);       // 3
  EXPECT_EQ(D(*f.s, Hit(60'000, AssetClass::C), Utc(2026, 3, 9, 15, 0), all), SuppressionDecision::Emit);
}

TEST(Unit_PF_20, T12_PeriodicTriggerKeyHasNoClass) {
  Trace({.req = "PF-20,PF-06", .ac = "PF-20.AC1", .dataset = "TD-CAL-01", .rule = "§4.3#1", .type = 'U'});
  SuppressorFixture f;
  TS_NEED_CAL(f);
  TriggerHit h;
  h.triggerId = "periodic";
  h.kind = TriggerKind::Periodic;
  const SuppressionKey key{"periodic", std::nullopt};
  const auto t = Utc(2026, 1, 2, 15, 0);
  EXPECT_EQ(D(*f.s, h, t), SuppressionDecision::Emit);
  ASSERT_TRUE(f.s->OnEventRaised(key, 7, RatioRaw(0), t).ok());
  EXPECT_EQ(f.s->PendingCount(key), 1u);
  EXPECT_EQ(D(*f.s, h, t + Minutes(1)), SuppressionDecision::SuppressedPendingEvent);
}

TEST(Unit_PF_20, T13_StrategyFiresAtMostOncePerBar) {
  Trace({.req = "PF-20", .ac = "PF-20.AC5", .rule = "§4.3#5", .type = 'U'});
  StrategyBarDeduper d;
  const auto bar = Utc(2026, 3, 9, 15, 0);
  EXPECT_TRUE(d.TryFire("swing-ma", Con(1), bar));
  for (int i = 0; i < 10; ++i) EXPECT_FALSE(d.TryFire("swing-ma", Con(1), bar)) << "同一根 bar 内反复成立";
  EXPECT_TRUE(d.TryFire("swing-ma", Con(2), bar));
  EXPECT_TRUE(d.TryFire("breakout", Con(1), bar));
  EXPECT_TRUE(d.TryFire("swing-ma", Con(1), bar + Minutes(1)));
  EXPECT_FALSE(d.TryFire("swing-ma", Con(1), bar + Minutes(1)));
  d.PurgeBefore(bar + Minutes(10));
  EXPECT_TRUE(d.TryFire("swing-ma", Con(1), bar + Minutes(10)));
}

TEST(Unit_PF_20, T14_EmptyPlanEntersCooldownPerQ16b) {
  // Q-16b（需求变更，需复核）：TriggerSuppressor::OnEmptyPlan(keys, magnitudes, at)（06 IR-02）
  Trace({.req = "PF-20", .ac = "PF-20.AC4", .dataset = "TD-CAL-01", .rule = "§4.3#4", .type = 'U'});
  SuppressorFixture f;
  TS_NEED_CAL(f);
  const auto t = Utc(2026, 3, 10, 14, 15);  // 10:15 EDT
  ASSERT_TRUE(f.s->OnEmptyPlan({Key(AssetClass::A), Key(AssetClass::C)}, {RatioRaw(60'000), RatioRaw(60'000)}, t).ok());
  EXPECT_TRUE(f.s->InCooldown(Key(AssetClass::A), t + Minutes(1)));
  EXPECT_EQ(D(*f.s, Hit(60'000, AssetClass::A), t + Minutes(1)), SuppressionDecision::SuppressedCooldown);
  EXPECT_EQ(D(*f.s, Hit(80'000, AssetClass::A), t + Minutes(2)), SuppressionDecision::Emit);   // 再扩大 ≥ 2
  EXPECT_FALSE(f.s->InCooldown(Key(AssetClass::A), Utc(2026, 3, 11, 13, 30)));                 // 次日开盘解除
}

// ================================================================ P0 修复轮（07 §2.3 / §7 A4-09..A4-11）
TEST(Unit_PF_20, T26_DecideAtExactNextOpenEmitsOneSecondEarlierStillCoolsDown) {
  // A4-09（M:PF20-03、06 Q-14③"时刻 ≥ 开盘即不在冷却中"）：2026-03-09 10:00 ET 生成、10:05 否决；
  // Decide 在 2026-03-10 09:30:00 ET（13:30:00 UTC）、同一 magnitude → Emit；09:29:59 ET → SuppressedCooldown
  Trace({.req = "PF-20", .ac = "PF-20.AC2", .dataset = "TD-CAL-01", .rule = "§4.3#2", .type = 'U'});
  SuppressorFixture f;
  TS_NEED_CAL(f);
  ASSERT_TRUE(f.s->OnEventRaised(Key(), 1, RatioRaw(52'000), Utc(2026, 3, 9, 14, 0)).ok());
  ASSERT_TRUE(f.s->OnEventClosed(1, EventOutcome::Rejected, Utc(2026, 3, 9, 14, 5)).ok());
  EXPECT_EQ(D(*f.s, Hit(52'000), Utc(2026, 3, 10, 13, 29, 59)), SuppressionDecision::SuppressedCooldown);
  EXPECT_EQ(D(*f.s, Hit(52'000), Utc(2026, 3, 10, 13, 30, 0)), SuppressionDecision::Emit);
}

TEST(Unit_PF_20, T27_NewEventClearsOldCooldownEvenIfApproved) {
  // A4-10（M:PF20-10、06 Q-14②）：e1 5.2pp 生成 → 否决（冷却，基准 5.2）→ 7.3pp 命中 → Emit → OnEventRaised(e2, 7.3pp)
  // → e2 同意（不产生新冷却）→ 之后 5.5pp 命中：旧冷却已在 e2 生成时清除 → Emit
  // （若旧冷却残留：5.5 < 5.2 + 2 → 会被错误抑制到次日开盘）
  Trace({.req = "PF-20", .ac = "PF-20.AC2", .ex = "EX-PF-05", .dataset = "TD-CAL-01", .rule = "§4.3#2", .type = 'U'});
  SuppressorFixture f;
  TS_NEED_CAL(f);
  ASSERT_EQ(D(*f.s, Hit(52'000), Utc(2026, 3, 9, 14, 0)), SuppressionDecision::Emit);       // 10:00 EDT
  ASSERT_TRUE(f.s->OnEventRaised(Key(), 1, RatioRaw(52'000), Utc(2026, 3, 9, 14, 0)).ok());
  ASSERT_TRUE(f.s->OnEventClosed(1, EventOutcome::Rejected, Utc(2026, 3, 9, 14, 5)).ok());
  ASSERT_EQ(D(*f.s, Hit(55'000), Utc(2026, 3, 9, 14, 30)), SuppressionDecision::SuppressedCooldown) << "前提：5.5 在 e1 冷却中被抑制";
  ASSERT_EQ(D(*f.s, Hit(73'000), Utc(2026, 3, 9, 15, 5)), SuppressionDecision::Emit);       // 7.3 ≥ 5.2 + 2
  ASSERT_TRUE(f.s->OnEventRaised(Key(), 2, RatioRaw(73'000), Utc(2026, 3, 9, 15, 5)).ok());
  ASSERT_TRUE(f.s->OnEventClosed(2, EventOutcome::Approved, Utc(2026, 3, 9, 15, 10)).ok());
  EXPECT_FALSE(f.s->InCooldown(Key(), Utc(2026, 3, 9, 16, 0)));
  EXPECT_EQ(D(*f.s, Hit(55'000), Utc(2026, 3, 9, 16, 0)), SuppressionDecision::Emit) << "5.5 < 5.2 + 2 且 < 7.3 + 2，但已无冷却";
}

TEST(Unit_PF_20, T28_CooldownEndUsesTradingDayKeyAt0400Eastern) {
  // A4-11（M:PF20-14、06 Q-14③、ARC-03）：事件在 2026-03-11 01:00 EDT（05:00 UTC）被否决 → 所属交易日 2026-03-10（04:00 为界）
  // → 冷却在下一交易日 2026-03-11 09:30 EDT（13:30 UTC）开盘解除（按日历日 3/11 算会延到 3/12 开盘）
  Trace({.req = "PF-20,ARC-03", .ac = "PF-20.AC2", .dataset = "TD-CAL-01", .rule = "§4.3#2,§4.5 h", .type = 'U'});
  SuppressorFixture f;
  TS_NEED_CAL(f);
  ASSERT_TRUE(f.s->OnEventRaised(Key(), 1, RatioRaw(52'000), Utc(2026, 3, 10, 19, 0)).ok());
  ASSERT_TRUE(f.s->OnEventClosed(1, EventOutcome::Rejected, Utc(2026, 3, 11, 5, 0)).ok());
  EXPECT_EQ(D(*f.s, Hit(52'000), Utc(2026, 3, 11, 13, 29, 59)), SuppressionDecision::SuppressedCooldown);
  EXPECT_EQ(D(*f.s, Hit(52'000), Utc(2026, 3, 11, 13, 30, 0)), SuppressionDecision::Emit);
}
