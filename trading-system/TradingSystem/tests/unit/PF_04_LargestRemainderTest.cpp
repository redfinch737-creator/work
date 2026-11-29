/// @file PF_04_LargestRemainderTest.cpp
/// @brief PF-04 首次运行 Target 建议值：先算到 10⁻⁶，再最大余数法取整到和为 100，余数相同按 A → B → C（AC1..AC4）。
///        每个验收点同时测两个入口：LargestRemainderPercent（直接喂 Ratio）与 SuggestInitialTarget（喂类别市值）。

#include <gtest/gtest.h>

#include <vector>

#include "TestHelpers.h"
#include "Trace.h"
#include "domain/portfolio/LargestRemainder.h"

using namespace ts;
using namespace ts::testing;

namespace {

std::vector<int> FromRatios(std::int64_t a, std::int64_t b, std::int64_t c) {
  const std::vector<Ratio> v = {RatioRaw(a), RatioRaw(b), RatioRaw(c)};
  const auto r = LargestRemainderPercent(v);
  EXPECT_TRUE(r.ok()) << (r.ok() ? "" : r.error().message);
  return r.ok() ? r.value() : std::vector<int>{};
}

std::vector<int> FromValues(std::int64_t aRaw, std::int64_t bRaw, std::int64_t cRaw) {
  PerClass<Money> v;
  v[AssetClass::A] = UsdRaw(aRaw);
  v[AssetClass::B] = UsdRaw(bRaw);
  v[AssetClass::C] = UsdRaw(cRaw);
  const auto r = SuggestInitialTarget(v);
  EXPECT_TRUE(r.ok()) << (r.ok() ? "" : r.error().message);
  if (!r.ok()) return {};
  return {r.value().percent[AssetClass::A], r.value().percent[AssetClass::B], r.value().percent[AssetClass::C]};
}

const std::vector<int> k343333 = {34, 33, 33};

}  // namespace

TEST(Unit_PF_04, T01_ThirtyThreePointFourCase) {
  Trace({.req = "PF-04", .ac = "PF-04.AC1", .type = 'U'});
  EXPECT_EQ(FromRatios(334'000, 333'000, 333'000), k343333);
  EXPECT_EQ(FromValues(334'000'000, 333'000'000, 333'000'000), k343333);  // 33,400 / 33,300 / 33,300
}

TEST(Unit_PF_04, T02_FiftyPointFiveTieGoesToA) {
  Trace({.req = "PF-04", .ac = "PF-04.AC2", .type = 'U'});
  EXPECT_EQ(FromRatios(505'000, 495'000, 0), (std::vector<int>{51, 49, 0}));
  EXPECT_EQ(FromValues(505'000'000, 495'000'000, 0), (std::vector<int>{51, 49, 0}));
}

TEST(Unit_PF_04, T03_LargestRemainderGoesToC) {
  Trace({.req = "PF-04", .ac = "PF-04.AC3", .type = 'U'});
  EXPECT_EQ(FromRatios(333'333, 333'333, 333'334), (std::vector<int>{33, 33, 34}));
  EXPECT_EQ(FromValues(333'333'000, 333'333'000, 333'334'000), (std::vector<int>{33, 33, 34}));  // 33,333.3 / 33,333.3 / 33,333.4
}

TEST(Unit_PF_04, T04_EqualRemaindersAThenB) {
  Trace({.req = "PF-04", .ac = "PF-04.AC4", .type = 'U'});
  EXPECT_EQ(FromRatios(335'000, 335'000, 330'000), k343333);
  EXPECT_EQ(FromValues(335'000'000, 335'000'000, 330'000'000), k343333);
}

TEST(Unit_PF_04, T05_ValuesAreFirstRoundedTo1e6) {
  // 1/3 : 1/3 : 1/3 → 0.333333 ×3（和 0.999999，允许偏差 ≤ 3 raw）→ 34/33/33
  Trace({.req = "PF-04", .ac = "PF-04.AC1,PF-04.AC4", .type = 'U'});
  EXPECT_EQ(FromValues(1, 1, 1), k343333);
  EXPECT_EQ(FromRatios(333'333, 333'333, 333'333), k343333);
}

TEST(Unit_PF_04, T06_InvalidInputs) {
  Trace({.req = "PF-04", .ac = "PF-04.AC1", .type = 'U'});
  EXPECT_EQ(LargestRemainderPercent(std::vector<Ratio>{}).code(), ErrorCode::InvalidArgument);
  EXPECT_EQ(LargestRemainderPercent(std::vector<Ratio>{RatioRaw(1'100'000), RatioRaw(-100'000)}).code(), ErrorCode::InvalidArgument);
  EXPECT_EQ(LargestRemainderPercent(std::vector<Ratio>{RatioRaw(500'000), RatioRaw(400'000)}).code(), ErrorCode::InvalidArgument);
  PerClass<Money> zero;
  EXPECT_EQ(SuggestInitialTarget(zero).code(), ErrorCode::EmptyPortfolio);
  PerClass<Money> neg;
  neg[AssetClass::A] = Usd(100);
  neg[AssetClass::B] = Usd(-1);
  EXPECT_EQ(SuggestInitialTarget(neg).code(), ErrorCode::InvalidArgument);
}
