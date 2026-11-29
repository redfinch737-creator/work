/// @file PF_06_TriggersTest.cpp
/// @brief PF-06 再平衡触发器：AC1 偏离 4.99 / 5.00 / 5.01 → 不触发 / 触发 / 触发；AC2 盈亏 9.99% / 10.00% → 不触发 / 触发；
///        AC3 EX-PF-03（手动买入不算盈亏）不触发、EX-PF-04（成本价起点反例）；AC4 季度首日为节假日时顺延（EX-TM-03、§4.5 i、Q-12）；
///        Q-11（类别市值 ≤ 0 时盈亏触发器不评估）、Q-13（不可评估类别）。

#include <gtest/gtest.h>

#include <memory>

#include "TestHelpers.h"
#include "Trace.h"
#include "domain/rebalance/Baseline.h"
#include "domain/rebalance/Triggers.h"

using namespace ts;
using namespace ts::testing;

namespace {

PerClass<Ratio> R(std::int64_t a, std::int64_t b, std::int64_t c) {
  PerClass<Ratio> r;
  r[AssetClass::A] = RatioRaw(a);
  r[AssetClass::B] = RatioRaw(b);
  r[AssetClass::C] = RatioRaw(c);
  return r;
}

PerClass<Money> M(std::int64_t a, std::int64_t b, std::int64_t c) {
  PerClass<Money> m;
  m[AssetClass::A] = Usd(a);
  m[AssetClass::B] = Usd(b);
  m[AssetClass::C] = Usd(c);
  return m;
}

TriggerContext Ctx(PerClass<Ratio> actual, PerClass<Ratio> target = R(400'000, 300'000, 300'000)) {
  TriggerContext c;
  c.now = Utc(2026, 3, 9, 15, 0);
  c.actual = actual;
  c.effectiveTarget = target;
  c.classValue = M(40'000, 30'000, 30'000);
  c.classEvaluable[AssetClass::A] = c.classEvaluable[AssetClass::B] = c.classEvaluable[AssetClass::C] = true;
  return c;
}

std::vector<TriggerHit> Eval(IRebalanceTrigger& t, const TriggerContext& c) {
  auto r = t.Evaluate(c);
  EXPECT_TRUE(r.ok()) << (r.ok() ? "" : r.error().message);
  return r.ok() ? r.value() : std::vector<TriggerHit>{};
}

}  // namespace

// ---------------------------------------------------------------- AC1
TEST(Unit_PF_06, T01_Deviation4_99ppDoesNotTrigger) {
  Trace({.req = "PF-06", .ac = "PF-06.AC1", .type = 'U'});
  WeightDeviationTrigger t("wd", Pp(5));
  EXPECT_TRUE(Eval(t, Ctx(R(449'900, 300'000, 250'100))).empty());
}

TEST(Unit_PF_06, T02_Deviation5_00ppTriggers) {
  Trace({.req = "PF-06", .ac = "PF-06.AC1", .type = 'U'});
  WeightDeviationTrigger t("wd", Pp(5));
  const auto hits = Eval(t, Ctx(R(450'000, 300'000, 250'000)));
  ASSERT_EQ(hits.size(), 2u);
  EXPECT_EQ(hits[0].triggerId, "wd");
  EXPECT_EQ(hits[0].kind, TriggerKind::WeightDeviation);
  EXPECT_EQ(hits[0].assetClass, std::optional<AssetClass>(AssetClass::A));
  EXPECT_EQ(hits[0].magnitude, RatioRaw(50'000));
  EXPECT_EQ(hits[1].assetClass, std::optional<AssetClass>(AssetClass::C));
  EXPECT_EQ(hits[1].magnitude, RatioRaw(50'000));
  EXPECT_FALSE(hits[0].description.empty());
}

TEST(Unit_PF_06, T03_Deviation5_01ppTriggers) {
  Trace({.req = "PF-06", .ac = "PF-06.AC1", .type = 'U'});
  WeightDeviationTrigger t("wd", PercentPointsE4(50'000));
  const auto hits = Eval(t, Ctx(R(349'900, 300'000, 350'100)));  // A −5.01、C +5.01
  ASSERT_EQ(hits.size(), 2u);
  EXPECT_EQ(hits[0].magnitude, PercentPointsE4(50'100));
  EXPECT_EQ(hits[1].magnitude, PercentPointsE4(50'100));
}

// ---------------------------------------------------------------- AC2
TEST(Unit_PF_06, T04_PnL9_99PercentDoesNotTrigger) {
  Trace({.req = "PF-06", .ac = "PF-06.AC2", .type = 'U'});
  ClassPnLTrigger t("pnl", Pp(10));
  auto c = Ctx(R(400'000, 300'000, 300'000));
  c.classPnL[AssetClass::B] = Usd(2'997);  // 2,997 / 30,000 = 9.99%
  EXPECT_TRUE(Eval(t, c).empty());
}

TEST(Unit_PF_06, T05_PnL10_00PercentTriggersEitherSign) {
  Trace({.req = "PF-06", .ac = "PF-06.AC2", .type = 'U'});
  ClassPnLTrigger t("pnl", Pp(10));
  auto c = Ctx(R(400'000, 300'000, 300'000));
  c.classPnL[AssetClass::B] = Usd(3'000);
  c.classPnL[AssetClass::C] = Usd(-3'000);
  const auto hits = Eval(t, c);
  ASSERT_EQ(hits.size(), 2u);
  EXPECT_EQ(hits[0].kind, TriggerKind::ClassPnL);
  EXPECT_EQ(hits[0].assetClass, std::optional<AssetClass>(AssetClass::B));
  EXPECT_EQ(hits[0].magnitude, Pp(10));
  EXPECT_EQ(hits[0].pnl, Usd(3'000));
  EXPECT_EQ(hits[1].assetClass, std::optional<AssetClass>(AssetClass::C));
  EXPECT_EQ(hits[1].pnl, Usd(-3'000));
}

// ---------------------------------------------------------------- AC3
TEST(Unit_PF_06, T06_ManualBuyIsNotPnL_ExPf03) {
  Trace({.req = "PF-06", .ac = "PF-06.AC3", .ex = "EX-PF-03", .type = 'U'});
  const RebalanceBaseline base = MakeBaselineAtCompletion(Utc(2026, 3, 2, 20, 0), M(40'000, 30'000, 30'000));
  ClassFlowAccumulator flows;
  ASSERT_TRUE(flows.RecordTrade(AssetClass::B, Side::Buy, Usd(10'000), CashLeg::FreeCash).ok());
  EXPECT_EQ(flows.NetInflow()[AssetClass::B], Usd(10'000));
  EXPECT_EQ(flows.NetInflow()[AssetClass::C], Usd(-10'000));
  const auto pnl = ComputeClassPnL(M(40'000, 40'000, 20'000), base, flows);  // B = 40,000 − 30,000 − 10,000 = 0
  EXPECT_EQ(pnl[AssetClass::A], Usd(0));
  EXPECT_EQ(pnl[AssetClass::B], Usd(0));
  EXPECT_EQ(pnl[AssetClass::C], Usd(0));
  ClassPnLTrigger t("pnl", Pp(10));
  auto c = Ctx(R(400'000, 400'000, 200'000));
  c.classValue = M(40'000, 40'000, 20'000);
  c.classPnL = pnl;
  EXPECT_TRUE(Eval(t, c).empty());
}

TEST(Unit_PF_06, T07_CostBasisCounterExample_ExPf04) {
  // 再平衡完成后以"上次再平衡"为起点 → 盈亏 0、不触发；若错误地用成本价 100,000 作起点 → 15,000 ≥ 11,500 → 反复触发
  Trace({.req = "PF-06", .ac = "PF-06.AC3", .ex = "EX-PF-04", .type = 'U'});
  ClassFlowAccumulator none;
  const auto fromRebalance = ComputeClassPnL(M(0, 115'000, 0), MakeBaselineAtCompletion(Utc(2026, 3, 9, 20, 0), M(0, 115'000, 0)), none);
  EXPECT_EQ(fromRebalance[AssetClass::B], Usd(0));
  ClassPnLTrigger t("pnl", Pp(10));
  auto c = Ctx(R(0, 1'000'000, 0), R(0, 1'000'000, 0));
  c.classValue = M(0, 115'000, 0);
  c.classPnL = fromRebalance;
  EXPECT_TRUE(Eval(t, c).empty());
  const auto fromCost = ComputeClassPnL(M(0, 115'000, 0), MakeBaselineAtCompletion(Utc(2026, 1, 1), M(0, 100'000, 0)), none);
  EXPECT_EQ(fromCost[AssetClass::B], Usd(15'000));
  c.classPnL = fromCost;
  EXPECT_EQ(Eval(t, c).size(), 1u) << "反例：成本价起点会触发";
}

TEST(Unit_PF_06, T08_FlowAccumulatorRules) {
  // PF-06② 公式：层现金不算流入流出；C 类内部（CASH ↔ TLT）不算；转入转出与分红计入 C；分红加回股票所在类
  Trace({.req = "PF-06", .ac = "PF-06.AC3", .type = 'U'});
  ClassFlowAccumulator f;
  ASSERT_TRUE(f.RecordTrade(AssetClass::A, Side::Sell, Usd(2'000), CashLeg::FreeCash).ok());
  ASSERT_TRUE(f.RecordTrade(AssetClass::B, Side::Sell, Usd(18'000), CashLeg::LayerCash).ok());
  ASSERT_TRUE(f.RecordTrade(AssetClass::C, Side::Buy, Usd(1'000), CashLeg::FreeCash).ok());
  ASSERT_TRUE(f.RecordTransferIn(Usd(10'000)).ok());
  ASSERT_TRUE(f.RecordTransferOut(Usd(5'000)).ok());
  ASSERT_TRUE(f.RecordCashDividend(AssetClass::A, Usd(100)).ok());
  EXPECT_EQ(f.NetInflow()[AssetClass::A], Usd(-2'000));
  EXPECT_EQ(f.NetInflow()[AssetClass::B], Usd(0));
  EXPECT_EQ(f.NetInflow()[AssetClass::C], Usd(2'000 + 10'000 - 5'000 + 100));
  EXPECT_EQ(f.DividendsAddBack()[AssetClass::A], Usd(100));
  EXPECT_EQ(f.RecordTrade(AssetClass::A, Side::Buy, Usd(-1), CashLeg::FreeCash).code(), ErrorCode::InvalidArgument);
  EXPECT_EQ(f.RecordTransferIn(Usd(-1)).code(), ErrorCode::InvalidArgument);
  // 盈亏 = 当前 − 基准 − 净流入 + 分红
  const auto pnl = ComputeClassPnL(M(38'100, 30'000, 37'100), MakeBaselineAtCompletion(Utc(2026, 3, 1), M(40'000, 30'000, 30'000)), f);
  EXPECT_EQ(pnl[AssetClass::A], Usd(38'100 - 40'000 + 2'000 + 100));
  EXPECT_EQ(pnl[AssetClass::C], Usd(37'100 - 30'000 - 7'100));
  f.Reset();
  EXPECT_EQ(f.NetInflow()[AssetClass::C], Usd(0));
  EXPECT_EQ(f.DividendsAddBack()[AssetClass::A], Usd(0));
}

// ---------------------------------------------------------------- AC4（定期触发顺延，Q-12）
TEST(Unit_PF_06, T09_QuarterFirstDayHolidayPostponed) {
  Trace({.req = "PF-06", .ac = "PF-06.AC4", .ex = "EX-TM-03", .dataset = "TD-CAL-01", .rule = "§4.5 i", .type = 'U'});
  const auto cal = LoadTdCalendar();
  ASSERT_NE(cal, nullptr);
  PeriodicTrigger t("periodic", PeriodicInterval::Quarterly, {10, 0, 0}, true);
  auto when = t.PeriodEvaluationTime(Day(2026, 2, 15), *cal);
  ASSERT_TRUE(when.ok()) << when.error().message;
  EXPECT_EQ(when.value(), Utc(2026, 1, 2, 15, 0)) << "1/1 休市 → 1/2 10:00 EST";
  when = t.PeriodEvaluationTime(Day(2026, 5, 20), *cal);
  ASSERT_TRUE(when.ok());
  EXPECT_EQ(when.value(), Utc(2026, 4, 1, 14, 0)) << "Q2 首日 4/1 10:00 EDT";
  auto c = Ctx(R(400'000, 300'000, 300'000));
  c.calendar = cal.get();
  c.now = Utc(2026, 1, 2, 14, 59);
  EXPECT_TRUE(Eval(t, c).empty());
  c.now = Utc(2026, 1, 2, 15, 0);
  const auto hits = Eval(t, c);
  ASSERT_EQ(hits.size(), 1u);
  EXPECT_EQ(hits[0].kind, TriggerKind::Periodic);
  EXPECT_FALSE(hits[0].assetClass.has_value()) << "Q-12：整体一个命中";
  EXPECT_EQ(hits[0].magnitude, RatioRaw(0));
  c.now = Utc(2026, 1, 2, 15, 1);
  EXPECT_TRUE(Eval(t, c).empty()) << "本期已命中，不再命中";
  EXPECT_EQ(t.FiredPeriods(), std::vector<std::string>{"2026-Q1"});
}

TEST(Unit_PF_06, T10_LateStartWithinPeriodCatchesUpOnce) {
  // Q-12：程序 2026-01-05 09:45 才启动 → 09:46 收盘的 K 线评估时命中
  Trace({.req = "PF-06", .ac = "PF-06.AC4", .dataset = "TD-CAL-01", .type = 'U'});
  const auto cal = LoadTdCalendar();
  ASSERT_NE(cal, nullptr);
  PeriodicTrigger t("periodic", PeriodicInterval::Quarterly, {10, 0, 0}, true);
  auto c = Ctx(R(400'000, 300'000, 300'000));
  c.calendar = cal.get();
  c.now = Utc(2026, 1, 5, 14, 46);
  EXPECT_EQ(Eval(t, c).size(), 1u);
  c.now = Utc(2026, 1, 5, 14, 47);
  EXPECT_TRUE(Eval(t, c).empty());
}

TEST(Unit_PF_06, T11_MissedPeriodIsNotCaughtUpInNextPeriod) {
  // Q-12：整个 Q1 没运行，2026-04-01 启动 → Q1 不补；Q2 评估时刻 = 4/1 10:00 ET
  Trace({.req = "PF-06", .ac = "PF-06.AC4", .dataset = "TD-CAL-01", .type = 'U'});
  const auto cal = LoadTdCalendar();
  ASSERT_NE(cal, nullptr);
  PeriodicTrigger t("periodic", PeriodicInterval::Quarterly, {10, 0, 0}, true);
  auto c = Ctx(R(400'000, 300'000, 300'000));
  c.calendar = cal.get();
  c.now = Utc(2026, 4, 1, 13, 59);
  EXPECT_TRUE(Eval(t, c).empty());
  c.now = Utc(2026, 4, 1, 14, 0);
  EXPECT_EQ(Eval(t, c).size(), 1u);
  EXPECT_EQ(t.FiredPeriods(), std::vector<std::string>{"2026-Q2"});
}

TEST(Unit_PF_06, T12_MonthlyFirstDayOnSundayPostponedAndRestoredPeriodsRespected) {
  Trace({.req = "PF-06", .ac = "PF-06.AC4", .ex = "EX-TM-03", .dataset = "TD-CAL-01", .type = 'U'});
  const auto cal = LoadTdCalendar();
  ASSERT_NE(cal, nullptr);
  PeriodicTrigger m("monthly", PeriodicInterval::Monthly, {10, 0, 0}, true);
  const auto when = m.PeriodEvaluationTime(Day(2026, 11, 20), *cal);
  ASSERT_TRUE(when.ok());
  EXPECT_EQ(when.value(), Utc(2026, 11, 2, 15, 0)) << "11/1 周日 → 11/2 10:00 EST";
  const auto jan25 = m.PeriodEvaluationTime(Day(2025, 1, 20), *cal);
  ASSERT_TRUE(jan25.ok());
  EXPECT_EQ(jan25.value(), Utc(2025, 1, 2, 15, 0));
  m.RestoreFiredPeriods({"2026-11"});
  auto c = Ctx(R(400'000, 300'000, 300'000));
  c.calendar = cal.get();
  c.now = Utc(2026, 11, 2, 15, 0);
  EXPECT_TRUE(Eval(m, c).empty()) << "持久化恢复后本期不再命中";
}

TEST(Unit_PF_06, T13_PeriodicIgnoresClassEvaluableAndNeedsCalendar) {
  Trace({.req = "PF-06", .ac = "PF-06.AC4", .dataset = "TD-CAL-01", .type = 'U'});
  const auto cal = LoadTdCalendar();
  ASSERT_NE(cal, nullptr);
  PeriodicTrigger t("periodic", PeriodicInterval::Quarterly, {10, 0, 0}, true);
  auto c = Ctx(R(400'000, 300'000, 300'000));
  c.now = Utc(2026, 1, 2, 15, 0);
  const auto noCal = t.Evaluate(c);
  ASSERT_FALSE(noCal.ok());
  EXPECT_EQ(noCal.error().code, ErrorCode::InvalidArgument);
  c.calendar = cal.get();
  c.classEvaluable[AssetClass::A] = c.classEvaluable[AssetClass::B] = c.classEvaluable[AssetClass::C] = false;
  EXPECT_EQ(Eval(t, c).size(), 1u);
}

// ---------------------------------------------------------------- Q-11、Q-13、TriggerSet
TEST(Unit_PF_06, T14_PnLTriggerSkipsClassWithNonPositiveValue) {
  Trace({.req = "PF-06", .ac = "PF-06.AC2", .type = 'U'});
  ClassPnLTrigger t("pnl", Pp(10));
  auto c = Ctx(R(1'000'000, 0, 0), R(1'000'000, 0, 0));
  c.classValue = M(100'000, 0, -100);
  c.classPnL[AssetClass::B] = Usd(-5);
  c.classPnL[AssetClass::C] = Usd(50);
  EXPECT_TRUE(Eval(t, c).empty());
}

TEST(Unit_PF_06, T15_NonEvaluableClassIsSkippedOthersStillEvaluated) {
  // Q-13：C 类含过期标的 → C 不评估；A 照常评估
  Trace({.req = "PF-06,PF-08", .ac = "PF-06.AC1,PF-08.AC3", .type = 'U'});
  WeightDeviationTrigger t("wd", Pp(5));
  auto c = Ctx(R(453'000, 300'000, 247'000));
  c.classEvaluable[AssetClass::C] = false;
  const auto hits = Eval(t, c);
  ASSERT_EQ(hits.size(), 1u);
  EXPECT_EQ(hits[0].assetClass, std::optional<AssetClass>(AssetClass::A));
}

TEST(Unit_PF_06, T16_TriggerSetOrderingDisabledAndDuplicates) {
  Trace({.req = "PF-06", .ac = "PF-06.AC1,PF-06.AC2", .type = 'U'});
  TriggerSet set;
  ASSERT_TRUE(set.Add(std::make_unique<WeightDeviationTrigger>("wd", Pp(5))).ok());
  ASSERT_TRUE(set.Add(std::make_unique<ClassPnLTrigger>("pnl", Pp(10))).ok());
  ASSERT_TRUE(set.Add(std::make_unique<ClassPnLTrigger>("pnl-off", Pp(1), false)).ok());
  EXPECT_EQ(set.Add(std::make_unique<WeightDeviationTrigger>("wd", Pp(3))).code(), ErrorCode::AlreadyExists);
  EXPECT_EQ(set.Add(nullptr).code(), ErrorCode::InvalidArgument);
  EXPECT_EQ(set.Size(), 3u);
  ASSERT_NE(set.Find("pnl"), nullptr);
  EXPECT_EQ(set.Find("pnl")->Kind(), TriggerKind::ClassPnL);
  EXPECT_FALSE(set.Find("pnl-off")->Enabled());
  EXPECT_EQ(set.Find("nope"), nullptr);
  auto c = Ctx(R(460'000, 300'000, 240'000));
  c.classPnL[AssetClass::A] = Usd(4'000);
  const auto hits = set.EvaluateAll(c);
  ASSERT_TRUE(hits.ok()) << hits.error().message;
  ASSERT_EQ(hits.value().size(), 3u);
  EXPECT_EQ(hits.value()[0].triggerId, "wd");
  EXPECT_EQ(hits.value()[0].assetClass, std::optional<AssetClass>(AssetClass::A));
  EXPECT_EQ(hits.value()[1].triggerId, "wd");
  EXPECT_EQ(hits.value()[1].assetClass, std::optional<AssetClass>(AssetClass::C));
  EXPECT_EQ(hits.value()[2].triggerId, "pnl");
}
