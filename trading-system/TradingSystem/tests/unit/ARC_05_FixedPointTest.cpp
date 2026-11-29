/// @file ARC_05_FixedPointTest.cpp
/// @brief ARC-05 定点数与 128 位运算：ARC-05.AC1（舍入边界预期表，EX-NM-02，Q-33）、ARC-05.AC2 的"抛异常"部分（EX-NM-01）。
///        预期表全部用 raw 常量书写（Money/Price/Quantity raw = 值 × 10⁴，Ratio raw = 值 × 10⁶）。

#include <gtest/gtest.h>

#include <cmath>
#include <functional>
#include <limits>

#include "TestHelpers.h"
#include "Trace.h"
#include "domain/common/NumericError.h"
#include "domain/numeric/FixedPoint.h"
#include "domain/numeric/Int128.h"

using namespace ts;
using namespace ts::testing;

namespace {

constexpr std::int64_t kMax = std::numeric_limits<std::int64_t>::max();
constexpr std::int64_t kMin = std::numeric_limits<std::int64_t>::min();

std::int64_t ParseRaw(std::string_view text, RoundingMode mode = RoundingMode::HalfAwayFromZero) {
  const auto r = Money::Parse(text, mode);
  EXPECT_TRUE(r.ok()) << "Parse(\"" << text << "\"): " << (r.ok() ? "" : r.error().message);
  return r.ok() ? r.value().raw() : 0x7EADBEEF;
}

NumericErrorKind KindOf(const std::function<void()>& f) {
  try {
    f();
  } catch (const NumericError& e) {
    return e.kind();
  }
  ADD_FAILURE() << "expected NumericError";
  return NumericErrorKind::DivisionByZero;
}

}  // namespace

// ---------------------------------------------------------------- ARC-05.AC1：舍入边界预期表
TEST(Unit_ARC_05, T01_ParseRoundsHalfAwayFromZeroAtBoundary) {
  Trace({.req = "ARC-05", .ac = "ARC-05.AC1", .ex = "EX-NM-02", .type = 'U'});
  EXPECT_EQ(ParseRaw("0.00005"), 1);        // EX-NM-02
  EXPECT_EQ(ParseRaw("-0.00005"), -1);      // EX-NM-02
  EXPECT_EQ(ParseRaw("0.00004999"), 0);
  EXPECT_EQ(ParseRaw("-0.00004999"), 0);
  EXPECT_EQ(ParseRaw("0.00015"), 2);
  EXPECT_EQ(ParseRaw("-0.00015"), -2);
  EXPECT_EQ(ParseRaw("233.33335"), 2'333'334);
  EXPECT_EQ(ParseRaw("233.333349"), 2'333'333);
  EXPECT_EQ(ParseRaw("233.3333"), 2'333'333);
  EXPECT_EQ(ParseRaw("0"), 0);
  EXPECT_EQ(ParseRaw("-0"), 0);
  EXPECT_EQ(ParseRaw("200"), 2'000'000);
  EXPECT_EQ(ParseRaw("0.1"), 1'000);
}

TEST(Unit_ARC_05, T02_ParseHonoursExplicitRoundingModes) {
  Trace({.req = "ARC-05", .ac = "ARC-05.AC1", .ex = "EX-NM-02", .type = 'U'});
  EXPECT_EQ(ParseRaw("0.00009", RoundingMode::Floor), 0);
  EXPECT_EQ(ParseRaw("-0.00001", RoundingMode::Floor), -1);
  EXPECT_EQ(ParseRaw("0.00001", RoundingMode::Ceil), 1);
  EXPECT_EQ(ParseRaw("-0.00009", RoundingMode::Ceil), 0);
  EXPECT_EQ(ParseRaw("-0.00009", RoundingMode::TowardZero), 0);
  EXPECT_EQ(ParseRaw("0.00009", RoundingMode::TowardZero), 0);
}

TEST(Unit_ARC_05, T03_PointOnePlusPointTwoIsExactlyPointThree) {
  // ARC-05.AC1 "0.1 + 0.2"：定点加法精确等于 0.3000（Q-33 另：Parse("0.1") + Parse("0.2") = raw 3,000）
  Trace({.req = "ARC-05", .ac = "ARC-05.AC1", .type = 'U'});
  const auto a = Money::Parse("0.1");
  const auto b = Money::Parse("0.2");
  ASSERT_TRUE(a.ok() && b.ok());
  EXPECT_EQ((a.value() + b.value()).raw(), 3'000);
  EXPECT_EQ(a.value() + b.value(), Money::FromRaw(3'000));
}

TEST(Unit_ARC_05, T04_FromDoubleUsesShortestDecimalThenHalfAway) {
  // 06-p0-clarifications Q-33 表
  Trace({.req = "ARC-05", .ac = "ARC-05.AC1", .ex = "EX-NM-02", .type = 'U'});
  const struct { double in; std::int64_t raw; } cases[] = {
      {0.1 + 0.2, 3'000}, {2.00005, 20'001}, {99.99995, 1'000'000}, {0.00005, 1}, {-0.00005, -1}, {233.3333, 2'333'333},
  };
  for (const auto& c : cases) {
    const auto r = Price::FromDouble(c.in);
    ASSERT_TRUE(r.ok()) << c.in << ": " << r.error().message;
    EXPECT_EQ(r.value().raw(), c.raw) << "FromDouble(" << c.in << ")";
  }
}

TEST(Unit_ARC_05, T05_FromDoubleRejectsNanInfinityAndOverflow) {
  Trace({.req = "ARC-05", .ac = "ARC-05.AC1", .type = 'U'});
  const auto nan = Price::FromDouble(std::numeric_limits<double>::quiet_NaN());
  ASSERT_FALSE(nan.ok());
  EXPECT_EQ(nan.error().code, ErrorCode::InvalidArgument);
  const auto inf = Price::FromDouble(std::numeric_limits<double>::infinity());
  ASSERT_FALSE(inf.ok());
  EXPECT_EQ(inf.error().code, ErrorCode::InvalidArgument);
  const auto big = Price::FromDouble(1e300);
  ASSERT_FALSE(big.ok());
  EXPECT_EQ(big.error().code, ErrorCode::Overflow);
}

TEST(Unit_ARC_05, T06_ParseRejectsMalformedAndOverflow) {
  Trace({.req = "ARC-05", .ac = "ARC-05.AC1", .type = 'U'});
  for (const char* bad : {"", "abc", "1.2.3", "--1", "1e5", "1,000", "."}) {
    const auto r = Money::Parse(bad);
    ASSERT_FALSE(r.ok()) << "\"" << bad << "\"";
    EXPECT_EQ(r.error().code, ErrorCode::ParseError) << "\"" << bad << "\"";
  }
  const auto max = Money::Parse("922337203685477.5807");  // = INT64_MAX raw
  ASSERT_TRUE(max.ok());
  EXPECT_EQ(max.value().raw(), kMax);
  const auto over = Money::Parse("922337203685477.5808");
  ASSERT_FALSE(over.ok());
  EXPECT_EQ(over.error().code, ErrorCode::Overflow);
}

TEST(Unit_ARC_05, T07_ToStringIsCanonicalFixedDecimal) {
  // NFR-04 规范化格式：固定小数位，负号在前，无千分位，无 '+'
  Trace({.req = "ARC-05,NFR-04", .ac = "ARC-05.AC1,NFR-04.AC1", .type = 'U'});
  EXPECT_EQ(Money::FromRaw(-1).ToString(), "-0.0001");
  EXPECT_EQ(Money::FromRaw(0).ToString(), "0.0000");
  EXPECT_EQ(Price::FromRaw(2'333'333).ToString(), "233.3333");
  EXPECT_EQ(Money::FromRaw(123'456'789).ToString(), "12345.6789");
  EXPECT_EQ(Money::FromRaw(-123'456'789).ToString(), "-12345.6789");
  EXPECT_EQ(Quantity::FromRaw(105'432).ToString(), "10.5432");
  EXPECT_EQ(Ratio::FromRaw(50'000).ToString(), "0.050000");
  EXPECT_EQ(Ratio::FromRaw(-1).ToString(), "-0.000001");
  EXPECT_EQ(Ratio::FromRaw(1'000'000).ToString(), "1.000000");
  EXPECT_EQ(Money::FromRaw(kMax).ToString(), "922337203685477.5807");
  EXPECT_EQ(Money::FromRaw(kMin).ToString(), "-922337203685477.5808");
}

TEST(Unit_ARC_05, T08_MulDivRoundsOnceWith128BitIntermediate) {
  Trace({.req = "ARC-05", .ac = "ARC-05.AC1", .ex = "EX-NM-02", .type = 'U'});
  using int128::MulDiv;
  EXPECT_EQ(MulDiv(1, 1, 2), 1);
  EXPECT_EQ(MulDiv(-1, 1, 2), -1);
  EXPECT_EQ(MulDiv(1, -1, 2), -1);
  EXPECT_EQ(MulDiv(1, 1, -2), -1);
  EXPECT_EQ(MulDiv(1, 1, 3), 0);
  EXPECT_EQ(MulDiv(2, 1, 3), 1);
  EXPECT_EQ(MulDiv(-2, 1, 3), -1);
  EXPECT_EQ(MulDiv(1, 1, 2, RoundingMode::Floor), 0);
  EXPECT_EQ(MulDiv(-1, 1, 2, RoundingMode::Floor), -1);
  EXPECT_EQ(MulDiv(1, 1, 2, RoundingMode::Ceil), 1);
  EXPECT_EQ(MulDiv(-1, 1, 2, RoundingMode::Ceil), 0);
  EXPECT_EQ(MulDiv(-3, 1, 2, RoundingMode::TowardZero), -1);
  // 中间乘积 1.6e19 超出 int64，最终结果 2e18 放得下（ARC-05 "乘除中间结果用 128 位"）
  EXPECT_EQ(MulDiv(4'000'000'000'000'000'000, 4, 8), 2'000'000'000'000'000'000);
  EXPECT_EQ(MulDiv(kMax, kMax, kMax), kMax);
}

TEST(Unit_ARC_05, T09_DivRoundModesAndErrors) {
  Trace({.req = "ARC-05", .ac = "ARC-05.AC1,ARC-05.AC2", .type = 'U'});
  using int128::DivRound;
  EXPECT_EQ(DivRound(5, 2, RoundingMode::HalfAwayFromZero), 3);
  EXPECT_EQ(DivRound(-5, 2, RoundingMode::HalfAwayFromZero), -3);
  EXPECT_EQ(DivRound(5, 2, RoundingMode::Floor), 2);
  EXPECT_EQ(DivRound(-5, 2, RoundingMode::Floor), -3);
  EXPECT_EQ(DivRound(-5, 2, RoundingMode::Ceil), -2);
  EXPECT_EQ(DivRound(5, 2, RoundingMode::Ceil), 3);
  EXPECT_EQ(DivRound(7, 7, RoundingMode::Floor), 1);
  EXPECT_EQ(KindOf([] { (void)DivRound(1, 0, RoundingMode::Floor); }), NumericErrorKind::DivisionByZero);
  EXPECT_EQ(KindOf([] { (void)DivRound(kMin, -1, RoundingMode::Floor); }), NumericErrorKind::Overflow);
}

TEST(Unit_ARC_05, T10_CrossTypeOperationsRoundOnce) {
  Trace({.req = "ARC-05", .ac = "ARC-05.AC1", .type = 'U'});
  // 233.3333 × 150 股 = 34,999.995 → 34,999.9950（精确，无需取整）
  EXPECT_EQ(MulPriceQty(PxRaw(2'333'333), Shares(150)), UsdRaw(349'999'950));
  // 0.0001 × 0.5 股 = 0.00005 → 0.0001（远离零）；Floor → 0
  EXPECT_EQ(MulPriceQty(PxRaw(1), SharesRaw(5'000)), UsdRaw(1));
  EXPECT_EQ(MulPriceQty(PxRaw(1), SharesRaw(5'000), RoundingMode::Floor), UsdRaw(0));
  EXPECT_EQ(MulMoneyRatio(Usd(100'000), RatioRaw(400'000)), Usd(40'000));
  EXPECT_EQ(MulMoneyRatio(UsdRaw(1), RatioRaw(500'000)), UsdRaw(1));
  EXPECT_EQ(MulMoneyRatio(UsdRaw(-1), RatioRaw(500'000)), UsdRaw(-1));
  EXPECT_EQ(MulPriceRatio(PxRaw(2'333'333), RatioRaw(950'000)), PxRaw(2'216'666));  // 221.666635 → 221.6666
  EXPECT_EQ(MulPriceRatio(PxRaw(2'333'333), RatioRaw(950'000), RoundingMode::Ceil), PxRaw(2'216'667));
}

TEST(Unit_ARC_05, T11_DivisionsReturnDivisionByZeroAsResult) {
  Trace({.req = "ARC-05", .ac = "ARC-05.AC1", .type = 'U'});
  const auto third = RatioOf(UsdRaw(1), UsdRaw(3));
  ASSERT_TRUE(third.ok());
  EXPECT_EQ(third.value(), RatioRaw(333'333));
  const auto twoThirds = RatioOf(UsdRaw(2), UsdRaw(3));
  ASSERT_TRUE(twoThirds.ok());
  EXPECT_EQ(twoThirds.value(), RatioRaw(666'667));
  const auto rz = RatioOf(Usd(1), Usd(0));
  ASSERT_FALSE(rz.ok());
  EXPECT_EQ(rz.error().code, ErrorCode::DivisionByZero);

  const auto q = DivMoneyByPrice(Usd(15'000), Px(150));
  ASSERT_TRUE(q.ok());
  EXPECT_EQ(q.value(), Shares(100));
  const auto q3 = DivMoneyByPrice(Usd(10), Px(3));
  ASSERT_TRUE(q3.ok());
  EXPECT_EQ(q3.value(), SharesRaw(33'333));
  const auto q6 = DivMoneyByPrice(Usd(20), Px(3));
  ASSERT_TRUE(q6.ok());
  EXPECT_EQ(q6.value(), SharesRaw(66'667));
  const auto qz = DivMoneyByPrice(Usd(1), Px(0));
  ASSERT_FALSE(qz.ok());
  EXPECT_EQ(qz.error().code, ErrorCode::DivisionByZero);

  const auto p = DivMoneyByQty(Usd(35'000), Shares(150));  // 233.3333…
  ASSERT_TRUE(p.ok());
  EXPECT_EQ(p.value(), PxRaw(2'333'333));
  const auto pz = DivMoneyByQty(Usd(1), Shares(0));
  ASSERT_FALSE(pz.ok());
  EXPECT_EQ(pz.error().code, ErrorCode::DivisionByZero);
}

TEST(Unit_ARC_05, T12_WholeAndFractionalShares) {
  Trace({.req = "ARC-05", .ac = "ARC-05.AC1", .ex = "EX-PF-15", .rule = "§4.1 小数股", .type = 'U'});
  EXPECT_EQ(WholeShares(SharesRaw(105'432)), 10);
  EXPECT_EQ(FractionalShares(SharesRaw(105'432)), SharesRaw(5'432));
  EXPECT_EQ(WholeShares(SharesRaw(9'999)), 0);
  EXPECT_EQ(WholeShares(SharesRaw(-25'000)), -2);
  EXPECT_EQ(FractionalShares(SharesRaw(-25'000)), SharesRaw(-5'000));
  EXPECT_EQ(SharesToQuantity(10), Shares(10));
  EXPECT_EQ(PercentPoints(5), RatioRaw(50'000));
  EXPECT_EQ(PercentPointsE4(49'900), RatioRaw(49'900));
  EXPECT_EQ(PercentPointsE4(50'100), RatioRaw(50'100));
  EXPECT_EQ(Money::FromUnits(200), Usd(200));
}

// ---------------------------------------------------------------- ARC-05.AC2（抛异常部分）/ EX-NM-01
TEST(Unit_ARC_05, T13_PriceTimesSharesNearInt64LimitThrows) {
  Trace({.req = "ARC-05,RSK-13", .ac = "ARC-05.AC2", .ex = "EX-NM-01", .type = 'U'});
  // 价格 9×10¹³ 美元（raw 9e17）× 100 股（raw 1e6）= 9×10¹⁵ 美元 → raw 9e19 > INT64_MAX → 抛 Overflow，不截断
  EXPECT_EQ(KindOf([] { (void)MulPriceQty(PxRaw(900'000'000'000'000'000), Shares(100)); }), NumericErrorKind::Overflow);
  // 接近上限但放得下：raw 9e14 × 1e6 / 1e4 = 9e16
  EXPECT_EQ(MulPriceQty(PxRaw(900'000'000'000'000), Shares(100)), UsdRaw(90'000'000'000'000'000));
  EXPECT_EQ(KindOf([] { (void)MulMoneyRatio(UsdRaw(kMax), RatioRaw(2'000'000)); }), NumericErrorKind::Overflow);
  EXPECT_EQ(KindOf([] { (void)MulPriceRatio(PxRaw(kMax), RatioRaw(1'500'000)); }), NumericErrorKind::Overflow);
}

TEST(Unit_ARC_05, T14_AdditionNegationAbsAndMulIntOverflowThrow) {
  Trace({.req = "ARC-05", .ac = "ARC-05.AC2", .ex = "EX-NM-01", .type = 'U'});
  EXPECT_EQ(KindOf([] { (void)(UsdRaw(kMax) + UsdRaw(1)); }), NumericErrorKind::Overflow);
  EXPECT_EQ(KindOf([] { (void)(UsdRaw(kMin) - UsdRaw(1)); }), NumericErrorKind::Overflow);
  EXPECT_EQ(KindOf([] { (void)(-UsdRaw(kMin)); }), NumericErrorKind::Overflow);
  EXPECT_EQ(KindOf([] { (void)UsdRaw(kMin).Abs(); }), NumericErrorKind::Overflow);
  EXPECT_EQ(KindOf([] { (void)UsdRaw(kMax / 2 + 1).MulInt(2); }), NumericErrorKind::Overflow);
  EXPECT_EQ(KindOf([] { (void)Money::FromUnits(kMax / 10'000 + 1); }), NumericErrorKind::Overflow);
  Money m = UsdRaw(kMax - 5);
  EXPECT_EQ(KindOf([&m] { m += UsdRaw(6); }), NumericErrorKind::Overflow);
  EXPECT_EQ(m, UsdRaw(kMax - 5)) << "溢出时不得截断或部分修改";
  // 正常情况
  EXPECT_EQ(UsdRaw(kMax - 1) + UsdRaw(1), UsdRaw(kMax));
  EXPECT_EQ(UsdRaw(-5).Abs(), UsdRaw(5));
  EXPECT_EQ(Shares(3).MulInt(2), Shares(6));
}

TEST(Unit_ARC_05, T15_CheckedIntegerOpsThrowOnOverflow) {
  Trace({.req = "ARC-05", .ac = "ARC-05.AC2", .ex = "EX-NM-01", .type = 'U'});
  EXPECT_EQ(int128::CheckedAdd(1, 2), 3);
  EXPECT_EQ(int128::CheckedSub(1, 2), -1);
  EXPECT_EQ(int128::CheckedMul(-3, 4), -12);
  EXPECT_EQ(KindOf([] { (void)int128::CheckedAdd(kMax, 1); }), NumericErrorKind::Overflow);
  EXPECT_EQ(KindOf([] { (void)int128::CheckedSub(kMin, 1); }), NumericErrorKind::Overflow);
  EXPECT_EQ(KindOf([] { (void)int128::CheckedMul(kMax, 2); }), NumericErrorKind::Overflow);
  EXPECT_EQ(KindOf([] { (void)int128::CheckedMul(kMin, -1); }), NumericErrorKind::Overflow);
  EXPECT_EQ(KindOf([] { (void)int128::MulDiv(kMax, 4, 2); }), NumericErrorKind::Overflow);
  EXPECT_EQ(KindOf([] { (void)int128::MulDiv(1, 1, 0); }), NumericErrorKind::DivisionByZero);
}
