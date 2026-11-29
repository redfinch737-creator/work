/// @file ARC_05_SupplementTest.cpp
/// @brief P0 实现阶段补充（TST-01① 行覆盖 100%）：错误模型（Result / Error / ErrorCode 名称）与应用层事件、暂停原因的英文名。
///        这些名称进入日志与告警（ARC-05 计算错误告警、LOG-01），越界值统一输出 "?"。

#include <gtest/gtest.h>

#include <set>

#include "EnumNames.h"
#include "TestHelpers.h"
#include "Trace.h"
#include "app/AppEvents.h"
#include "app/AutoTradingController.h"
#include "domain/common/ErrorCode.h"
#include "domain/common/Result.h"
#include "domain/numeric/FixedPoint.h"

using namespace ts;
using namespace ts::testing;

TEST(Unit_ARC_05, T90_ErrorCodeNamesUniqueUpperSnakeAndUnknownFallback) {
  Trace({.req = "ARC-05", .type = 'U'});
  // ErrorCode 的越界兜底名为 "UNKNOWN_ERROR_CODE"（ErrorCode.cpp）：这里把它映射成 "?" 以复用 EnumNames
  const auto names = EnumNames<ErrorCode>(
      [](ErrorCode c) { return ToString(c) == "UNKNOWN_ERROR_CODE" ? std::string_view("?") : ToString(c); }, -1, 1000);
  EXPECT_EQ(names.size(), 45u);  // ErrorCode.h 中的全部枚举值
  std::set<std::string> unique;
  for (const auto& [v, n] : names) {
    unique.insert(n);
    for (const char ch : n) EXPECT_TRUE((ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '_') << n;
  }
  EXPECT_EQ(unique.size(), names.size());
  EXPECT_EQ(ToString(ErrorCode::NotImplemented), "NOT_IMPLEMENTED");
  EXPECT_EQ(ToString(ErrorCode::CalculationAborted), "CALCULATION_ABORTED");
  EXPECT_EQ(ToString(static_cast<ErrorCode>(0)), "UNKNOWN_ERROR_CODE");
}

TEST(Unit_ARC_05, T91_ErrorEqualityComparesCodeOnlyAndNotImplementedHelper) {
  Trace({.req = "ARC-05", .type = 'U'});
  EXPECT_TRUE(MakeError(ErrorCode::ParseError, "a") == MakeError(ErrorCode::ParseError, "b"));
  EXPECT_FALSE(MakeError(ErrorCode::ParseError) == MakeError(ErrorCode::IoError));
  const Error e = NotImplementedError("X::Y (P9)");
  EXPECT_EQ(e.code, ErrorCode::NotImplemented);
  EXPECT_EQ(e.message, "not implemented: X::Y (P9)");
}

TEST(Unit_ARC_05, T92_ToDoubleForDisplayIsDisplayOnly) {
  Trace({.req = "ARC-05", .type = 'U'});
  EXPECT_DOUBLE_EQ(Usd(12).ToDoubleForDisplay(), 12.0);
  EXPECT_DOUBLE_EQ(RatioRaw(250'000).ToDoubleForDisplay(), 0.25);
}

TEST(Unit_ARC_05, T93_AppEventKindAndPauseReasonNames) {
  Trace({.req = "ARC-05", .ac = "ARC-05.AC2", .type = 'U'});
  using K = app::AppEventKind;
  const auto events = AllEnumNames<K>([](K k) { return app::ToString(k); });
  const std::map<long long, std::string> expectedEvents = {
      {0, "CalculationError"},     {1, "RebalanceProposal"},   {2, "TriggerSuppressedLog"}, {3, "EmptyPlanBaselineReset"},
      {4, "NetLiqDeviationAlert"}, {5, "ClassUnreachable"},    {6, "CalendarMismatch"},     {7, "AccountModeMismatch"},
      {8, "InstanceAlreadyRunning"}, {9, "AbnormalExitDetected"}};
  EXPECT_EQ(events, expectedEvents);
  using R = app::PauseReason;
  const auto reasons = AllEnumNames<R>([](R r) { return app::ToString(r); });
  const std::map<long long, std::string> expectedReasons = {{0, "CalculationError"},      {1, "AbnormalExitRestart"},
                                                            {2, "ReconciliationPending"}, {3, "Disconnected"},
                                                            {4, "KillSwitchReadOnly"},    {5, "ClockDrift"},
                                                            {6, "IntegrityCheckFailed"}};
  EXPECT_EQ(reasons, expectedReasons);
}

// ---------------------------------------------------------------- 可移植 128 位实现（MSVC 分支）与 __int128 逐值比对
#if defined(__SIZEOF_INT128__)
#include <vector>

#include "domain/numeric/Int128Portable.h"

namespace {

__extension__ typedef __int128 Native;

Native ToNative(const ts::int128::portable::S128& v) {
  const Native mag = (static_cast<Native>(v.mag.hi) << 64) | static_cast<Native>(v.mag.lo);
  return v.negative ? -mag : mag;
}

Native NativeDivRound(Native n, Native d, RoundingMode mode) {
  Native q = n / d;
  const Native r = n % d;
  if (r == 0) return q;
  const bool negative = (r < 0) != (d < 0);
  switch (mode) {
    case RoundingMode::HalfAwayFromZero:
      if ((r < 0 ? -r : r) * 2 >= (d < 0 ? -d : d)) q += negative ? -1 : 1;
      break;
    case RoundingMode::Floor:
      if (negative) q -= 1;
      break;
    case RoundingMode::Ceil:
      if (!negative) q += 1;
      break;
    case RoundingMode::TowardZero:
      break;
  }
  return q;
}

std::vector<std::int64_t> Samples() {
  constexpr std::int64_t kMax = std::numeric_limits<std::int64_t>::max();
  constexpr std::int64_t kMin = std::numeric_limits<std::int64_t>::min();
  std::vector<std::int64_t> v = {0, 1, -1, 2, -2, 3, -3, 7, -7, 10'000, -10'000, 1'000'000, 4'294'967'295, 4'294'967'296,
                                 -4'294'967'296, kMax, kMin, kMax - 1, kMin + 1, kMax / 2, kMin / 2};
  std::uint64_t x = 0x9E37'79B9'7F4A'7C15ull;  // 固定种子的线性同余序列：结果确定
  for (int i = 0; i < 40; ++i) {
    x = x * 6364136223846793005ull + 1442695040888963407ull;
    v.push_back(static_cast<std::int64_t>(x >> (i % 40)));
    v.push_back(-static_cast<std::int64_t>(x >> (i % 40 + 1)));
  }
  return v;
}

}  // namespace

TEST(Unit_ARC_05, T95_PortableInt128MatchesNativeMulAddCompareNarrow) {
  Trace({.req = "ARC-05", .ac = "ARC-05.AC1", .type = 'U'});
  namespace p = ts::int128::portable;
  const auto s = Samples();
  for (const auto a : s) {
    for (const auto b : s) {
      const auto prod = p::Mul(a, b);
      const Native nprod = static_cast<Native>(a) * static_cast<Native>(b);
      ASSERT_EQ(ToNative(prod), nprod) << a << " * " << b;
      ASSERT_EQ(p::Compare(prod, p::Mul(b, a)), 0);
      const auto sum = p::Add(prod, p::FromI64(b));
      ASSERT_EQ(ToNative(sum), nprod + b) << a << " * " << b << " + " << b;
      ASSERT_EQ(p::Compare(prod, p::FromI64(a)), nprod < a ? -1 : (nprod > a ? 1 : 0));
      std::int64_t out = 0;
      const bool fits = nprod >= std::numeric_limits<std::int64_t>::min() && nprod <= std::numeric_limits<std::int64_t>::max();
      ASSERT_EQ(p::ToI64(prod, out), fits) << a << " * " << b;
      if (fits) {
        ASSERT_EQ(out, static_cast<std::int64_t>(nprod));
      }
    }
  }
  EXPECT_EQ(p::Negate(p::FromI64(5)), p::FromI64(-5));
  EXPECT_EQ(p::Add(p::FromI64(5), p::FromI64(-5)), p::S128{});
}

TEST(Unit_ARC_05, T96_PortableInt128DivRoundMatchesNativeAllModes) {
  Trace({.req = "ARC-05", .ac = "ARC-05.AC1", .type = 'U'});
  namespace p = ts::int128::portable;
  const auto s = Samples();
  std::vector<std::int64_t> divisors(s.begin(), s.begin() + 21);  // 全部边界值
  divisors.insert(divisors.end(), {s[30], s[41], s[52], s[63], 9'999, -10'001});
  for (std::size_t i = 0; i < s.size(); ++i) {
    for (std::size_t j = i % 3; j < s.size(); j += 3) {  // 约 1/3 的 (a, b) 组合，控制运行时间
      const std::int64_t a = s[i], b = s[j];
      const Native n = static_cast<Native>(a) * static_cast<Native>(b);
      for (const auto d : divisors) {
        if (d == 0) continue;
        for (const auto mode : {RoundingMode::HalfAwayFromZero, RoundingMode::Floor, RoundingMode::Ceil, RoundingMode::TowardZero}) {
          ASSERT_EQ(ToNative(p::DivRound(p::Mul(a, b), d, mode)), NativeDivRound(n, d, mode))
              << a << " * " << b << " / " << d << " mode " << static_cast<int>(mode);
        }
      }
    }
  }
}
#endif
