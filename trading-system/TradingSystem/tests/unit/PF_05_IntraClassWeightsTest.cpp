/// @file PF_05_IntraClassWeightsTest.cpp
/// @brief PF-05 类内权重：AC1 三只等权 → 34/33/33；AC2 C 类 TLT 50 / CASH 50、目标 30,000 → 15,000 / 15,000；
///        AC3 CASH 目标低于缓冲时被提升到缓冲值并说明（06-p0-clarifications Q-04 三个算例）；Q-05 残差不分配；Q-06 首次运行按市值建议。

#include <gtest/gtest.h>

#include <vector>

#include "TestHelpers.h"
#include "Trace.h"
#include "domain/portfolio/IntraClassAllocation.h"
#include "domain/portfolio/LargestRemainder.h"

using namespace ts;
using namespace ts::testing;

namespace {

MemberWeight Mw(std::int64_t con, std::int64_t raw) { return MemberWeight{ClassMember::Of(Con(con)), RatioRaw(raw)}; }
MemberWeight MwCash(std::int64_t raw) { return MemberWeight{ClassMember::Cash(), RatioRaw(raw)}; }

std::vector<int> Eq(std::size_t n) {
  const auto r = EqualWeightPercents(n);
  EXPECT_TRUE(r.ok()) << n;
  return r.ok() ? r.value() : std::vector<int>{};
}

}  // namespace

TEST(Unit_PF_05, T01_ThreeEqualWeightsAre34_33_33) {
  Trace({.req = "PF-05", .ac = "PF-05.AC1", .type = 'U'});
  EXPECT_EQ(Eq(3), (std::vector<int>{34, 33, 33}));
  EXPECT_EQ(Eq(1), (std::vector<int>{100}));
  EXPECT_EQ(Eq(2), (std::vector<int>{50, 50}));
  EXPECT_EQ(Eq(6), (std::vector<int>{17, 17, 17, 17, 16, 16}));
  EXPECT_EQ(Eq(7), (std::vector<int>{15, 15, 14, 14, 14, 14, 14}));
  EXPECT_EQ(EqualWeightPercents(0).code(), ErrorCode::InvalidArgument);
}

TEST(Unit_PF_05, T02_ClassTargetSplitByWeights) {
  Trace({.req = "PF-05,PF-10", .ac = "PF-05.AC2", .type = 'U'});
  const auto r = AllocateClassTarget(AssetClass::C, Usd(30'000), {Mw(4, 500'000), MwCash(500'000)}, Usd(500));
  ASSERT_TRUE(r.ok()) << r.error().message;
  ASSERT_EQ(r.value().size(), 2u);
  EXPECT_EQ(r.value()[0].member, ClassMember::Of(Con(4)));
  EXPECT_EQ(r.value()[0].target, Usd(15'000));
  EXPECT_TRUE(r.value()[1].member.IsCash());
  EXPECT_EQ(r.value()[1].target, Usd(15'000));
  EXPECT_FALSE(r.value()[1].raisedToCashBuffer);
}

TEST(Unit_PF_05, T03_CashBelowBufferRaisedAndDeductedFromSingleMember) {
  // Q-04 算例 1：C 目标 30,000，TLT 99 / CASH 1 → TLT 29,700、CASH 300 → R = 200 → TLT 29,500、CASH 500
  Trace({.req = "PF-05", .ac = "PF-05.AC3", .type = 'U'});
  const auto r = AllocateClassTarget(AssetClass::C, Usd(30'000), {Mw(4, 990'000), MwCash(10'000)}, Usd(500));
  ASSERT_TRUE(r.ok()) << r.error().message;
  ASSERT_EQ(r.value().size(), 2u);
  EXPECT_EQ(r.value()[0].target, Usd(29'500));
  EXPECT_FALSE(r.value()[0].raisedToCashBuffer);
  EXPECT_EQ(r.value()[1].target, Usd(500));
  EXPECT_TRUE(r.value()[1].raisedToCashBuffer);
  EXPECT_FALSE(r.value()[1].note.empty()) << "提升须写说明";
}

TEST(Unit_PF_05, T04_CashRaiseDeductedProRataAndRoundedOnce) {
  // Q-04 算例 2：TLT 60 / GOVT 39 / CASH 1 → TLT 17,878.7879、GOVT 11,621.2121、CASH 500
  Trace({.req = "PF-05", .ac = "PF-05.AC3", .type = 'U'});
  const auto r = AllocateClassTarget(AssetClass::C, Usd(30'000), {Mw(4, 600'000), Mw(5, 390'000), MwCash(10'000)}, Usd(500));
  ASSERT_TRUE(r.ok()) << r.error().message;
  ASSERT_EQ(r.value().size(), 3u);
  EXPECT_EQ(r.value()[0].target, UsdRaw(178'787'879));
  EXPECT_EQ(r.value()[1].target, UsdRaw(116'212'121));
  EXPECT_EQ(r.value()[2].target, Usd(500));
  EXPECT_TRUE(r.value()[2].raisedToCashBuffer);
}

TEST(Unit_PF_05, T05_CashOnlyClassExceedsTargetWhenNothingToDeduct) {
  // Q-04 算例 3：C 只有 CASH、目标 0 → 提升到 500，无可扣成员
  Trace({.req = "PF-05", .ac = "PF-05.AC3", .type = 'U'});
  const auto r = AllocateClassTarget(AssetClass::C, Usd(0), {MwCash(1'000'000)}, Usd(500));
  ASSERT_TRUE(r.ok()) << r.error().message;
  ASSERT_EQ(r.value().size(), 1u);
  EXPECT_EQ(r.value()[0].target, Usd(500));
  EXPECT_TRUE(r.value()[0].raisedToCashBuffer);
  EXPECT_FALSE(r.value()[0].note.empty());
}

TEST(Unit_PF_05, T06_ResidualIsNotRedistributed) {
  // Q-05：C 目标 10,000.0005、TLT 50 / CASH 50 → 每个 5,000.00025 → 5,000.0003（合计多 0.0001，不处理）
  Trace({.req = "PF-05,PF-10", .ac = "PF-05.AC2", .type = 'U'});
  const auto r = AllocateClassTarget(AssetClass::C, UsdRaw(100'000'005), {Mw(4, 500'000), MwCash(500'000)}, Usd(500));
  ASSERT_TRUE(r.ok()) << r.error().message;
  ASSERT_EQ(r.value().size(), 2u);
  EXPECT_EQ(r.value()[0].target, UsdRaw(50'000'003));
  EXPECT_EQ(r.value()[1].target, UsdRaw(50'000'003));
}

TEST(Unit_PF_05, T07_InvalidWeightsRejected) {
  Trace({.req = "PF-05", .ac = "PF-05.AC2", .type = 'U'});
  EXPECT_EQ(AllocateClassTarget(AssetClass::C, Usd(100), {Mw(4, 500'000), MwCash(400'000)}, Usd(500)).code(), ErrorCode::WeightsSumNot100);
  EXPECT_EQ(AllocateClassTarget(AssetClass::A, Usd(100), {Mw(1, 500'000), MwCash(500'000)}, Usd(500)).code(), ErrorCode::CashMemberMisplaced);
}

TEST(Unit_PF_05, T08_ToMemberWeightsConvertsPercentToRatio) {
  Trace({.req = "PF-05", .ac = "PF-05.AC2", .type = 'U'});
  const auto w = ToMemberWeights({IntraClassWeight{ClassMember::Of(Con(4)), 40}, IntraClassWeight{ClassMember::Cash(), 60}});
  ASSERT_EQ(w.size(), 2u);
  EXPECT_EQ(w[0].weight, RatioRaw(400'000));
  EXPECT_TRUE(w[1].member.IsCash());
  EXPECT_EQ(w[1].weight, RatioRaw(600'000));
}

TEST(Unit_PF_05, T09_MaxOfFloorAndNavPct) {
  Trace({.req = "PF-05,PF-10", .ac = "PF-05.AC3", .rule = "§4.6", .type = 'U'});
  EXPECT_EQ(MaxOfFloorAndNavPct(Usd(200), RatioRaw(2'000), Usd(100'000)), Usd(200));
  EXPECT_EQ(MaxOfFloorAndNavPct(Usd(200), RatioRaw(2'000), Usd(2'000'000)), Usd(4'000));
  EXPECT_EQ(MaxOfFloorAndNavPct(Usd(500), RatioRaw(5'000), Usd(110'000)), Usd(550));
  EXPECT_EQ(MaxOfFloorAndNavPct(Usd(200), RatioRaw(2'000), UsdRaw(499'999'600)), Usd(200));  // 49,999.96 × 0.2% = 99.99992
}

TEST(Unit_PF_05, T10_FirstRunSuggestionFromMarketValues) {
  // Q-06：B 类 TSLA 15,000、NVDA 15,000、QCOM 10,000 → 38 / 37 / 25；C 类 TLT 20,000、CASH 5,000 → 80 / 20
  Trace({.req = "PF-05,PF-04", .ac = "PF-05.AC1", .type = 'U'});
  const std::vector<Money> b = {Usd(15'000), Usd(15'000), Usd(10'000)};
  const auto rb = SuggestWeightsFromValues(b);
  ASSERT_TRUE(rb.ok()) << rb.error().message;
  EXPECT_EQ(rb.value(), (std::vector<int>{38, 37, 25}));
  const std::vector<Money> c = {Usd(20'000), Usd(5'000)};
  const auto rc = SuggestWeightsFromValues(c);
  ASSERT_TRUE(rc.ok());
  EXPECT_EQ(rc.value(), (std::vector<int>{80, 20}));
  const std::vector<Money> zero = {Usd(0), Usd(0)};
  EXPECT_EQ(SuggestWeightsFromValues(zero).code(), ErrorCode::EmptyPortfolio);
}

TEST(Unit_PF_05, T11_CashRaiseLargerThanOtherMemberTargetDeductsToZeroOnly) {
  // 修复轮 A4-07（07 §2.3 M:PF10-19、06 Q-04③"扣到 0 为止，扣不完则 C 类超出目标"）：
  // C 目标 400，TLT 50 / CASH 50 → 各 200；CASH 200 < 缓冲 500 → 提升 300；TLT 应扣 300 × 0.5 ÷ 0.5 = 300 > 200
  // → TLT 扣到 0.0000（不得为负），扣不完的 100.0000 写入说明，CASH 500.0000（C 类合计 500 > 目标 400）。
  Trace({.req = "PF-05,PF-10", .ac = "PF-05.AC3", .type = 'U'});
  const auto r = AllocateClassTarget(AssetClass::C, Usd(400), {Mw(4, 500'000), MwCash(500'000)}, Usd(500));
  ASSERT_TRUE(r.ok()) << r.error().message;
  ASSERT_EQ(r.value().size(), 2u);
  EXPECT_EQ(r.value()[0].member, ClassMember::Of(Con(4)));
  EXPECT_EQ(r.value()[0].target, Usd(0)) << "Q-04：扣到 0 为止，成员目标不为负";
  EXPECT_FALSE(r.value()[0].raisedToCashBuffer);
  EXPECT_TRUE(r.value()[1].member.IsCash());
  EXPECT_EQ(r.value()[1].target, Usd(500));
  EXPECT_TRUE(r.value()[1].raisedToCashBuffer);
  // 07 A4-07 明确要求：说明中写出扣不完的金额（金额按 ARC-05 规范化格式 4 位小数）
  EXPECT_NE(r.value()[1].note.find(Usd(100).ToString()), std::string::npos) << r.value()[1].note;
}
