/// @file PF_03_TargetTest.cpp
/// @brief PF-03 Target：AC1 40/30/31 被拒绝（EX-NM-03：和为 99 / 101 拒绝保存）；AC2 0/0/100 被接受（EX-NM-04）；AC3 修改后版本号 +1、旧版本可查。
///        需复核：PF-03 因 06-p0-clarifications Q-03 需求变更（目标为 0 的类只卖 Core；计划部分见 PF_10 T09 / TD-PF-09）。

#include <gtest/gtest.h>

#include "TestHelpers.h"
#include "Trace.h"
#include "domain/portfolio/Target.h"

using namespace ts;
using namespace ts::testing;

namespace {

TargetPercent Abc(int a, int b, int c) {
  TargetPercent t;
  t.percent[AssetClass::A] = a;
  t.percent[AssetClass::B] = b;
  t.percent[AssetClass::C] = c;
  return t;
}

IntraClassWeight W(std::int64_t con, int pct) { return IntraClassWeight{ClassMember::Of(Con(con)), pct}; }
IntraClassWeight WCash(int pct) { return IntraClassWeight{ClassMember::Cash(), pct}; }

PerClass<std::vector<IntraClassWeight>> Weights403030() {
  PerClass<std::vector<IntraClassWeight>> w;
  w[AssetClass::A] = {W(1, 100)};
  w[AssetClass::B] = {W(2, 40), W(3, 60)};
  w[AssetClass::C] = {W(4, 50), WCash(50)};
  return w;
}

}  // namespace

TEST(Unit_PF_03, T01_TargetNotSummingTo100IsRejected) {
  Trace({.req = "PF-03", .ac = "PF-03.AC1", .ex = "EX-NM-03", .type = 'U'});
  EXPECT_EQ(ValidateTargetPercent(Abc(40, 30, 31)).code(), ErrorCode::TargetSumNot100);  // 101
  EXPECT_EQ(ValidateTargetPercent(Abc(40, 30, 29)).code(), ErrorCode::TargetSumNot100);  // 99
  EXPECT_TRUE(ValidateTargetPercent(Abc(40, 30, 30)).ok());
  TargetHistory h;
  const auto r = h.AddVersion(Abc(40, 30, 31), Weights403030(), Utc(2026, 3, 9, 15, 0), "手动修改");
  ASSERT_FALSE(r.ok());
  EXPECT_EQ(r.error().code, ErrorCode::TargetSumNot100);
  EXPECT_TRUE(h.All().empty()) << "拒绝保存：历史不变";
}

TEST(Unit_PF_03, T02_ZeroZeroHundredIsAccepted) {
  Trace({.req = "PF-03", .ac = "PF-03.AC2", .ex = "EX-NM-04", .type = 'U'});
  EXPECT_TRUE(ValidateTargetPercent(Abc(0, 0, 100)).ok());
  EXPECT_TRUE(ValidateTargetPercent(Abc(100, 0, 0)).ok());
  PerClass<std::vector<IntraClassWeight>> w;
  w[AssetClass::C] = {W(4, 50), WCash(50)};  // A、B 目标为 0，类内权重允许为空
  TargetHistory h;
  const auto r = h.AddVersion(Abc(0, 0, 100), w, Utc(2026, 3, 9, 15, 0), "全部转为 C");
  ASSERT_TRUE(r.ok()) << r.error().message;
  EXPECT_EQ(r.value(), 1);
}

TEST(Unit_PF_03, T03_ModificationCreatesNextVersionAndOldOneStaysQueryable) {
  Trace({.req = "PF-03", .ac = "PF-03.AC3", .type = 'U'});
  TargetHistory h;
  const auto t1 = Utc(2026, 3, 1, 15, 0);
  const auto t2 = Utc(2026, 3, 9, 15, 0);
  auto v1 = h.AddVersion(Abc(40, 30, 30), Weights403030(), t1, "初始建议确认");
  ASSERT_TRUE(v1.ok()) << v1.error().message;
  EXPECT_EQ(v1.value(), 1);
  auto v2 = h.AddVersion(Abc(50, 20, 30), Weights403030(), t2, "手动修改");
  ASSERT_TRUE(v2.ok()) << v2.error().message;
  EXPECT_EQ(v2.value(), 2);
  const auto cur = h.Current();
  ASSERT_TRUE(cur.ok());
  EXPECT_EQ(cur.value().version, 2);
  EXPECT_EQ(cur.value().abc, Abc(50, 20, 30));
  const auto old = h.Get(1);
  ASSERT_TRUE(old.ok());
  EXPECT_EQ(old.value().abc, Abc(40, 30, 30));
  EXPECT_EQ(old.value().effectiveAt, t1);
  EXPECT_EQ(old.value().reason, "初始建议确认");
  EXPECT_EQ(h.Get(3).code(), ErrorCode::NotFound);
  const auto at = h.EffectiveAt(Utc(2026, 3, 5, 0, 0));
  ASSERT_TRUE(at.ok());
  EXPECT_EQ(at.value().version, 1);
  const auto atT2 = h.EffectiveAt(t2);
  ASSERT_TRUE(atT2.ok());
  EXPECT_EQ(atT2.value().version, 2);
  EXPECT_EQ(h.EffectiveAt(Utc(2026, 2, 1, 0, 0)).code(), ErrorCode::NotFound);
  EXPECT_EQ(h.All().size(), 2u);
}

TEST(Unit_PF_03, T04_ComponentOutOfRangeIsRejected) {
  Trace({.req = "PF-03", .ac = "PF-03.AC1", .type = 'U'});
  EXPECT_EQ(ValidateTargetPercent(Abc(-1, 50, 51)).code(), ErrorCode::TargetComponentOutOfRange);
  EXPECT_EQ(ValidateTargetPercent(Abc(101, 0, -1)).code(), ErrorCode::TargetComponentOutOfRange);
}

TEST(Unit_PF_03, T05_IntraClassWeightValidation) {
  Trace({.req = "PF-03,PF-05", .ac = "PF-03.AC2", .type = 'U'});
  EXPECT_TRUE(ValidateIntraClassWeights(AssetClass::A, {W(1, 50), W(2, 50)}, 40).ok());
  EXPECT_TRUE(ValidateIntraClassWeights(AssetClass::C, {W(4, 50), WCash(50)}, 30).ok());
  EXPECT_EQ(ValidateIntraClassWeights(AssetClass::A, {W(1, 50), W(2, 49)}, 40).code(), ErrorCode::WeightsSumNot100);
  EXPECT_EQ(ValidateIntraClassWeights(AssetClass::A, {W(1, 101), W(2, -1)}, 40).code(), ErrorCode::WeightComponentOutOfRange);
  EXPECT_EQ(ValidateIntraClassWeights(AssetClass::A, {W(1, 50), W(1, 50)}, 40).code(), ErrorCode::AlreadyExists);
  EXPECT_EQ(ValidateIntraClassWeights(AssetClass::B, {W(2, 50), WCash(50)}, 30).code(), ErrorCode::CashMemberMisplaced);
  EXPECT_TRUE(ValidateIntraClassWeights(AssetClass::B, {}, 0).ok());
  EXPECT_EQ(ValidateIntraClassWeights(AssetClass::B, {}, 30).code(), ErrorCode::WeightsSumNot100);
}

TEST(Unit_PF_03, T06_EarlierEffectiveTimeOrBadWeightsLeaveHistoryUnchanged) {
  Trace({.req = "PF-03", .ac = "PF-03.AC3", .type = 'U'});
  TargetHistory h;
  ASSERT_TRUE(h.AddVersion(Abc(40, 30, 30), Weights403030(), Utc(2026, 3, 9, 15, 0), "v1").ok());
  auto r = h.AddVersion(Abc(50, 20, 30), Weights403030(), Utc(2026, 3, 8, 15, 0), "earlier");
  ASSERT_FALSE(r.ok());
  EXPECT_EQ(r.error().code, ErrorCode::InvalidArgument);
  auto bad = Weights403030();
  bad[AssetClass::B] = {W(2, 40), W(3, 50)};
  r = h.AddVersion(Abc(50, 20, 30), bad, Utc(2026, 3, 10, 15, 0), "bad weights");
  ASSERT_FALSE(r.ok());
  EXPECT_EQ(r.error().code, ErrorCode::WeightsSumNot100);
  EXPECT_EQ(h.All().size(), 1u);
  EXPECT_EQ(h.Current().value().version, 1);
}

TEST(Unit_PF_03, T07_RestoreRequiresConsecutiveVersions) {
  Trace({.req = "PF-03", .ac = "PF-03.AC3", .type = 'U'});
  TargetHistory empty;
  EXPECT_EQ(empty.Current().code(), ErrorCode::NotFound);
  std::vector<TargetVersion> vs(2);
  vs[0].version = 1;
  vs[0].abc = Abc(40, 30, 30);
  vs[0].weights = Weights403030();
  vs[0].effectiveAt = Utc(2026, 3, 1);
  vs[1] = vs[0];
  vs[1].version = 2;
  vs[1].effectiveAt = Utc(2026, 3, 2);
  TargetHistory h;
  ASSERT_TRUE(h.Restore(vs).ok());
  EXPECT_EQ(h.Current().value().version, 2);
  const auto next = h.AddVersion(Abc(30, 30, 40), Weights403030(), Utc(2026, 3, 3), "after restore");
  ASSERT_TRUE(next.ok());
  EXPECT_EQ(next.value(), 3);
  vs[1].version = 3;  // 跳号
  TargetHistory h2;
  EXPECT_EQ(h2.Restore(vs).code(), ErrorCode::InvalidArgument);
}
