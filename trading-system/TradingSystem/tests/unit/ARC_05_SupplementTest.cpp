/// @file ARC_05_SupplementTest.cpp
/// @brief P0 实现阶段补充（TST-01① 行覆盖 100%）：错误模型（Result / Error / ErrorCode 名称）与应用层事件、暂停原因的英文名。
///        这些名称进入日志与告警（ARC-05 计算错误告警、LOG-01），越界值统一输出 "?"。

#include <gtest/gtest.h>

#include <cstdint>
#include <limits>
#include <set>
#include <string>

#include "EnumNames.h"
#include "TestHelpers.h"
#include "Trace.h"
#include "app/AppEvents.h"
#include "app/AutoTradingController.h"
#include "domain/common/ErrorCode.h"
#include "domain/common/NumericError.h"
#include "domain/common/Result.h"
#include "domain/numeric/FixedPoint.h"
#include "domain/numeric/Int128.h"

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

// ================================================================ ARC-05 复核（07 §1.10 / A4-21，Agent4，2026-11-29）
// 复核结论（ARC-05 v1.2.4："MSVC 用纯 C++ 可移植 128 位实现，结果须与 __int128 逐值一致并有比对测试"）：
//   1. T95 / T96 比对的是可移植实现的**原语**（Mul、Add(积, int64)、Compare、ToI64、DivRound(Mul(a,b), d)）与 __int128，
//      取值含 int64 最大 / 最小值及其邻值、负除数、4 种取整模式；ToI64 覆盖了"收窄是否放得下"的判定。
//   2. 缺口（本次补上）：
//      a. 两个大乘积**相加**后再除（MulAddDiv 的路径：Add(S128, S128)，两积异号 / 同号、和接近 2^127）没有比对 → T97；
//      b. 没有经**公共接口** int128::MulDiv / MulAddDiv / CompareProducts / DivRound 的逐值比对，"商溢出 int64 必须抛异常、
//         恰好放得下（含 INT64_MIN）不得抛"与"除数为 0"没有系统覆盖 → T98（参考值由测试自带的 __int128 模型独立计算；
//         用 -DTS_INT128_FORCE_PORTABLE 构建时，它比对的就是可移植实现经公共接口的结果）；
//      c. T95–T98 依赖 __int128，在 MSVC 上**不编译**；而 W1 要在 Windows 上验证的恰恰是可移植分支 → T99：不依赖 __int128 的
//         预期表（由 Agent4 用 Python 任意精度整数独立算出），覆盖上述全部边界（int64 最大 / 最小值附近、负除数、
//         商溢出、取整后才溢出、0.5 边界、除数 0），在所有编译器上运行。
//   3. 结论：补齐 T97–T99 后，ARC-05 的比对测试覆盖 07 A4-21 列出的全部取值类别；MSVC 上的正确性以 W1（Windows 跑全部测试）为准。
#if defined(__SIZEOF_INT128__)
namespace {

bool NativeFits(Native v) {
  return v >= static_cast<Native>(std::numeric_limits<std::int64_t>::min()) && v <= static_cast<Native>(std::numeric_limits<std::int64_t>::max());
}

std::vector<std::int64_t> Boundary() {
  constexpr std::int64_t kMax = std::numeric_limits<std::int64_t>::max();
  constexpr std::int64_t kMin = std::numeric_limits<std::int64_t>::min();
  return {0,       1,           -1,          2,           -2,          3,          -3,          5,      -5,     7,
          10'000,  -10'000,     1'000'000,   4'294'967'295, 4'294'967'296, 4'294'967'297, -4'294'967'297, 3'037'000'499,
          3'037'000'500, kMax,   kMin,        kMax - 1,    kMin + 1,    kMax / 2,   kMin / 2,    kMax / 2 + 1, kMin / 2 - 1};
}

}  // namespace

TEST(Unit_ARC_05, T97_PortableInt128SumOfTwoProductsDivRoundMatchesNative) {
  // A4-21 缺口 a：MulAddDiv 的可移植路径 DivRound(Add(Mul(a,b), Mul(c,d)), divisor, mode) 与 __int128 逐值比对
  Trace({.req = "ARC-05", .ac = "ARC-05.AC1", .type = 'U'});
  namespace p = ts::int128::portable;
  const auto s = Boundary();
  const std::int64_t divisors[] = {1, -1, 2, -2, 3, -3, 7, 10'000, -10'000, 4'294'967'296, std::numeric_limits<std::int64_t>::max(),
                                   std::numeric_limits<std::int64_t>::min(), std::numeric_limits<std::int64_t>::min() + 1};
  const Native kTwo126 = static_cast<Native>(1) << 126;
  for (const auto a : s) {
    for (const auto b : s) {
      for (const auto c : {s[19], s[20], s[21], s[22], s[3], s[4], s[13], s[16]}) {  // kMax、kMin 及邻值、±2、2^32 附近
        for (const auto d : {s[19], s[20], s[1], s[2], s[17]}) {
          const Native n1 = static_cast<Native>(a) * static_cast<Native>(b);
          const Native n2 = static_cast<Native>(c) * static_cast<Native>(d);
          if (n1 == kTwo126 && n2 == kTwo126) continue;  // 四个 INT64_MIN：和 = 2^127，__int128 放不下（可移植实现放得下），不比
          const Native sum = n1 + n2;
          const auto psum = p::Add(p::Mul(a, b), p::Mul(c, d));
          ASSERT_EQ(ToNative(psum), sum) << a << "*" << b << " + " << c << "*" << d;
          for (const auto dv : divisors) {
            for (const auto mode : {RoundingMode::HalfAwayFromZero, RoundingMode::Floor, RoundingMode::Ceil, RoundingMode::TowardZero}) {
              const Native q = NativeDivRound(sum, dv, mode);
              const auto pq = p::DivRound(psum, dv, mode);
              ASSERT_EQ(ToNative(pq), q) << "(" << a << "*" << b << " + " << c << "*" << d << ") / " << dv << " mode " << static_cast<int>(mode);
              std::int64_t out = 0;
              ASSERT_EQ(p::ToI64(pq, out), NativeFits(q));
            }
          }
        }
      }
    }
  }
}

TEST(Unit_ARC_05, T98_PublicInt128ApiMatchesIndependentNativeModelIncludingOverflow) {
  // A4-21 缺口 b：经公共接口比对；结果放不下 int64 → 必须抛 NumericError(Overflow)；除数 0 → DivisionByZero
  Trace({.req = "ARC-05", .ac = "ARC-05.AC1,ARC-05.AC2", .type = 'U'});
  const auto s = Boundary();
  const auto kind = [](const auto& f) -> int {  // 0 = 未抛；1 = Overflow；2 = DivisionByZero
    try {
      f();
    } catch (const NumericError& e) {
      return e.kind() == NumericErrorKind::Overflow ? 1 : 2;
    }
    return 0;
  };
  const RoundingMode modes[] = {RoundingMode::HalfAwayFromZero, RoundingMode::Floor, RoundingMode::Ceil, RoundingMode::TowardZero};
  for (const auto a : s) {
    for (const auto b : s) {
      const Native prod = static_cast<Native>(a) * static_cast<Native>(b);
      for (const auto d : s) {
        // CompareProducts：与 __int128 逐值一致
        const Native other = static_cast<Native>(b) * static_cast<Native>(d);
        ASSERT_EQ(int128::CompareProducts(a, b, b, d), prod < other ? -1 : (prod > other ? 1 : 0)) << a << " " << b << " " << d;
        for (const auto mode : modes) {
          if (d == 0) {
            ASSERT_EQ(kind([&] { (void)int128::MulDiv(a, b, d, mode); }), 2);
            ASSERT_EQ(kind([&] { (void)int128::DivRound(a, d, mode); }), 2);
            ASSERT_EQ(kind([&] { (void)int128::MulAddDiv(a, b, d, a, d, mode); }), 2);
            continue;
          }
          const Native q = NativeDivRound(prod, d, mode);
          if (NativeFits(q)) {
            ASSERT_EQ(int128::MulDiv(a, b, d, mode), static_cast<std::int64_t>(q)) << a << "*" << b << "/" << d << " mode " << static_cast<int>(mode);
          } else {
            ASSERT_EQ(kind([&] { (void)int128::MulDiv(a, b, d, mode); }), 1) << a << "*" << b << "/" << d << " 商溢出须抛异常";
          }
          const Native qd = NativeDivRound(static_cast<Native>(a), d, mode);
          if (NativeFits(qd)) {
            ASSERT_EQ(int128::DivRound(a, d, mode), static_cast<std::int64_t>(qd)) << a << "/" << d;
          } else {
            ASSERT_EQ(kind([&] { (void)int128::DivRound(a, d, mode); }), 1) << a << "/" << d;
          }
          // MulAddDiv(a, b, d, a, d)：a·b + d·a，两积异号 / 同号都有
          const Native sum = prod + static_cast<Native>(d) * static_cast<Native>(a);
          const Native qs = NativeDivRound(sum, d, mode);
          if (NativeFits(qs)) {
            ASSERT_EQ(int128::MulAddDiv(a, b, d, a, d, mode), static_cast<std::int64_t>(qs)) << a << " " << b << " " << d;
          } else {
            ASSERT_EQ(kind([&] { (void)int128::MulAddDiv(a, b, d, a, d, mode); }), 1) << a << " " << b << " " << d;
          }
        }
      }
    }
  }
}
#endif  // __SIZEOF_INT128__

// A4-21 缺口 c：不依赖 __int128 的预期表（在 MSVC 上也运行）。预期值由 Agent4 用 Python 任意精度整数独立计算
// （四舍五入 = 0.5 远离零；Floor / Ceil / TowardZero 按精确有理数），未取自被测代码。

namespace {

enum class Fn { MulDiv, MulAddDiv, CompareProducts, DivRound };
enum class Expect { Value, Overflow, DivByZero };
struct Int128Case {
  Fn fn;
  std::int64_t args[5];  // MulDiv: a, b, -, -, d；MulAddDiv: a, b, c, d, divisor；CompareProducts: a, b, c, d；DivRound: n, d
  RoundingMode mode;
  Expect expect;
  std::int64_t value;
};

constexpr std::int64_t kMax = std::numeric_limits<std::int64_t>::max();
constexpr std::int64_t kMin = std::numeric_limits<std::int64_t>::min();

const Int128Case kInt128Cases[] = {
// clang-format off
    {Fn::MulDiv, {kMax, kMax, 0, 0, kMax}, RoundingMode::HalfAwayFromZero, Expect::Value, kMax},
    {Fn::MulDiv, {kMax, kMax, 0, 0, kMax}, RoundingMode::Floor, Expect::Value, kMax},
    {Fn::MulDiv, {kMax, kMax, 0, 0, kMax}, RoundingMode::Ceil, Expect::Value, kMax},
    {Fn::MulDiv, {kMax, kMax, 0, 0, kMax}, RoundingMode::TowardZero, Expect::Value, kMax},
    {Fn::MulDiv, {kMin, kMin, 0, 0, kMin}, RoundingMode::HalfAwayFromZero, Expect::Value, kMin},
    {Fn::MulDiv, {kMin, kMin, 0, 0, kMin}, RoundingMode::Floor, Expect::Value, kMin},
    {Fn::MulDiv, {kMin, kMin, 0, 0, kMin}, RoundingMode::Ceil, Expect::Value, kMin},
    {Fn::MulDiv, {kMin, kMin, 0, 0, kMin}, RoundingMode::TowardZero, Expect::Value, kMin},
    {Fn::MulDiv, {kMax, kMax, 0, 0, kMin + 1}, RoundingMode::HalfAwayFromZero, Expect::Value, kMin + 1},
    {Fn::MulDiv, {kMax, kMax, 0, 0, kMin + 1}, RoundingMode::Floor, Expect::Value, kMin + 1},
    {Fn::MulDiv, {kMax, kMax, 0, 0, kMin + 1}, RoundingMode::Ceil, Expect::Value, kMin + 1},
    {Fn::MulDiv, {kMax, kMax, 0, 0, kMin + 1}, RoundingMode::TowardZero, Expect::Value, kMin + 1},
    {Fn::MulDiv, {kMax, 2, 0, 0, 2}, RoundingMode::HalfAwayFromZero, Expect::Value, kMax},
    {Fn::MulDiv, {kMax, 2, 0, 0, 2}, RoundingMode::Floor, Expect::Value, kMax},
    {Fn::MulDiv, {kMax, 2, 0, 0, 2}, RoundingMode::Ceil, Expect::Value, kMax},
    {Fn::MulDiv, {kMax, 2, 0, 0, 2}, RoundingMode::TowardZero, Expect::Value, kMax},
    {Fn::MulDiv, {kMin, 2, 0, 0, 2}, RoundingMode::HalfAwayFromZero, Expect::Value, kMin},
    {Fn::MulDiv, {kMin, 2, 0, 0, 2}, RoundingMode::Floor, Expect::Value, kMin},
    {Fn::MulDiv, {kMin, 2, 0, 0, 2}, RoundingMode::Ceil, Expect::Value, kMin},
    {Fn::MulDiv, {kMin, 2, 0, 0, 2}, RoundingMode::TowardZero, Expect::Value, kMin},
    {Fn::MulDiv, {kMin, 2, 0, 0, -2}, RoundingMode::HalfAwayFromZero, Expect::Overflow, 0},
    {Fn::MulDiv, {kMin, 2, 0, 0, -2}, RoundingMode::Floor, Expect::Overflow, 0},
    {Fn::MulDiv, {kMin, 2, 0, 0, -2}, RoundingMode::Ceil, Expect::Overflow, 0},
    {Fn::MulDiv, {kMin, 2, 0, 0, -2}, RoundingMode::TowardZero, Expect::Overflow, 0},
    {Fn::MulDiv, {kMax, 2, 0, 0, 1}, RoundingMode::HalfAwayFromZero, Expect::Overflow, 0},
    {Fn::MulDiv, {kMax, 2, 0, 0, 1}, RoundingMode::Floor, Expect::Overflow, 0},
    {Fn::MulDiv, {kMax, 2, 0, 0, 1}, RoundingMode::Ceil, Expect::Overflow, 0},
    {Fn::MulDiv, {kMax, 2, 0, 0, 1}, RoundingMode::TowardZero, Expect::Overflow, 0},
    {Fn::MulDiv, {kMin, 1, 0, 0, -1}, RoundingMode::HalfAwayFromZero, Expect::Overflow, 0},
    {Fn::MulDiv, {kMin, 1, 0, 0, -1}, RoundingMode::Floor, Expect::Overflow, 0},
    {Fn::MulDiv, {kMin, 1, 0, 0, -1}, RoundingMode::Ceil, Expect::Overflow, 0},
    {Fn::MulDiv, {kMin, 1, 0, 0, -1}, RoundingMode::TowardZero, Expect::Overflow, 0},
    {Fn::MulDiv, {kMin, -1, 0, 0, 1}, RoundingMode::HalfAwayFromZero, Expect::Overflow, 0},
    {Fn::MulDiv, {kMin, -1, 0, 0, 1}, RoundingMode::Floor, Expect::Overflow, 0},
    {Fn::MulDiv, {kMin, -1, 0, 0, 1}, RoundingMode::Ceil, Expect::Overflow, 0},
    {Fn::MulDiv, {kMin, -1, 0, 0, 1}, RoundingMode::TowardZero, Expect::Overflow, 0},
    {Fn::MulDiv, {kMax, 3, 0, 0, 2}, RoundingMode::HalfAwayFromZero, Expect::Overflow, 0},
    {Fn::MulDiv, {kMax, 3, 0, 0, 2}, RoundingMode::Floor, Expect::Overflow, 0},
    {Fn::MulDiv, {kMax, 3, 0, 0, 2}, RoundingMode::Ceil, Expect::Overflow, 0},
    {Fn::MulDiv, {kMax, 3, 0, 0, 2}, RoundingMode::TowardZero, Expect::Overflow, 0},
    {Fn::MulDiv, {kMax, 1, 0, 0, 2}, RoundingMode::HalfAwayFromZero, Expect::Value, 4611686018427387904LL},
    {Fn::MulDiv, {kMax, 1, 0, 0, 2}, RoundingMode::Floor, Expect::Value, 4611686018427387903LL},
    {Fn::MulDiv, {kMax, 1, 0, 0, 2}, RoundingMode::Ceil, Expect::Value, 4611686018427387904LL},
    {Fn::MulDiv, {kMax, 1, 0, 0, 2}, RoundingMode::TowardZero, Expect::Value, 4611686018427387903LL},
    {Fn::MulDiv, {kMax, -1, 0, 0, 2}, RoundingMode::HalfAwayFromZero, Expect::Value, -4611686018427387904LL},
    {Fn::MulDiv, {kMax, -1, 0, 0, 2}, RoundingMode::Floor, Expect::Value, -4611686018427387904LL},
    {Fn::MulDiv, {kMax, -1, 0, 0, 2}, RoundingMode::Ceil, Expect::Value, -4611686018427387903LL},
    {Fn::MulDiv, {kMax, -1, 0, 0, 2}, RoundingMode::TowardZero, Expect::Value, -4611686018427387903LL},
    {Fn::MulDiv, {kMin + 1, 1, 0, 0, 2}, RoundingMode::HalfAwayFromZero, Expect::Value, -4611686018427387904LL},
    {Fn::MulDiv, {kMin + 1, 1, 0, 0, 2}, RoundingMode::Floor, Expect::Value, -4611686018427387904LL},
    {Fn::MulDiv, {kMin + 1, 1, 0, 0, 2}, RoundingMode::Ceil, Expect::Value, -4611686018427387903LL},
    {Fn::MulDiv, {kMin + 1, 1, 0, 0, 2}, RoundingMode::TowardZero, Expect::Value, -4611686018427387903LL},
    {Fn::MulDiv, {5, 1, 0, 0, -2}, RoundingMode::HalfAwayFromZero, Expect::Value, -3},
    {Fn::MulDiv, {5, 1, 0, 0, -2}, RoundingMode::Floor, Expect::Value, -3},
    {Fn::MulDiv, {5, 1, 0, 0, -2}, RoundingMode::Ceil, Expect::Value, -2},
    {Fn::MulDiv, {5, 1, 0, 0, -2}, RoundingMode::TowardZero, Expect::Value, -2},
    {Fn::MulDiv, {-5, 1, 0, 0, -2}, RoundingMode::HalfAwayFromZero, Expect::Value, 3},
    {Fn::MulDiv, {-5, 1, 0, 0, -2}, RoundingMode::Floor, Expect::Value, 2},
    {Fn::MulDiv, {-5, 1, 0, 0, -2}, RoundingMode::Ceil, Expect::Value, 3},
    {Fn::MulDiv, {-5, 1, 0, 0, -2}, RoundingMode::TowardZero, Expect::Value, 2},
    {Fn::MulDiv, {4294967295LL, 4294967297LL, 0, 0, 2}, RoundingMode::HalfAwayFromZero, Expect::Overflow, 0},
    {Fn::MulDiv, {4294967295LL, 4294967297LL, 0, 0, 2}, RoundingMode::Floor, Expect::Value, kMax},
    {Fn::MulDiv, {4294967295LL, 4294967297LL, 0, 0, 2}, RoundingMode::Ceil, Expect::Overflow, 0},
    {Fn::MulDiv, {4294967295LL, 4294967297LL, 0, 0, 2}, RoundingMode::TowardZero, Expect::Value, kMax},
    {Fn::MulDiv, {-4294967295LL, 4294967297LL, 0, 0, 2}, RoundingMode::HalfAwayFromZero, Expect::Value, kMin},
    {Fn::MulDiv, {-4294967295LL, 4294967297LL, 0, 0, 2}, RoundingMode::Floor, Expect::Value, kMin},
    {Fn::MulDiv, {-4294967295LL, 4294967297LL, 0, 0, 2}, RoundingMode::Ceil, Expect::Value, kMin + 1},
    {Fn::MulDiv, {-4294967295LL, 4294967297LL, 0, 0, 2}, RoundingMode::TowardZero, Expect::Value, kMin + 1},
    {Fn::MulDiv, {4294967295LL, 4294967297LL, 0, 0, -2}, RoundingMode::HalfAwayFromZero, Expect::Value, kMin},
    {Fn::MulDiv, {4294967295LL, 4294967297LL, 0, 0, -2}, RoundingMode::Floor, Expect::Value, kMin},
    {Fn::MulDiv, {4294967295LL, 4294967297LL, 0, 0, -2}, RoundingMode::Ceil, Expect::Value, kMin + 1},
    {Fn::MulDiv, {4294967295LL, 4294967297LL, 0, 0, -2}, RoundingMode::TowardZero, Expect::Value, kMin + 1},
    {Fn::MulDiv, {kMax, kMax, 0, 0, kMin}, RoundingMode::HalfAwayFromZero, Expect::Value, -9223372036854775806LL},
    {Fn::MulDiv, {kMax, kMax, 0, 0, kMin}, RoundingMode::Floor, Expect::Value, kMin + 1},
    {Fn::MulDiv, {kMax, kMax, 0, 0, kMin}, RoundingMode::Ceil, Expect::Value, -9223372036854775806LL},
    {Fn::MulDiv, {kMax, kMax, 0, 0, kMin}, RoundingMode::TowardZero, Expect::Value, -9223372036854775806LL},
    {Fn::MulDiv, {kMin, kMin, 0, 0, kMax}, RoundingMode::HalfAwayFromZero, Expect::Overflow, 0},
    {Fn::MulDiv, {kMin, kMin, 0, 0, kMax}, RoundingMode::Floor, Expect::Overflow, 0},
    {Fn::MulDiv, {kMin, kMin, 0, 0, kMax}, RoundingMode::Ceil, Expect::Overflow, 0},
    {Fn::MulDiv, {kMin, kMin, 0, 0, kMax}, RoundingMode::TowardZero, Expect::Overflow, 0},
    {Fn::MulDiv, {7, 3, 0, 0, 0}, RoundingMode::HalfAwayFromZero, Expect::DivByZero, 0},
    {Fn::MulDiv, {7, 3, 0, 0, 0}, RoundingMode::Floor, Expect::DivByZero, 0},
    {Fn::MulDiv, {7, 3, 0, 0, 0}, RoundingMode::Ceil, Expect::DivByZero, 0},
    {Fn::MulDiv, {7, 3, 0, 0, 0}, RoundingMode::TowardZero, Expect::DivByZero, 0},
    {Fn::MulAddDiv, {kMax, 2, 1, 1, 2}, RoundingMode::HalfAwayFromZero, Expect::Overflow, 0},
    {Fn::MulAddDiv, {kMax, 2, 1, 1, 2}, RoundingMode::Floor, Expect::Value, kMax},
    {Fn::MulAddDiv, {kMax, 2, 1, 1, 2}, RoundingMode::Ceil, Expect::Overflow, 0},
    {Fn::MulAddDiv, {kMax, 2, 1, 1, 2}, RoundingMode::TowardZero, Expect::Value, kMax},
    {Fn::MulAddDiv, {kMin + 1, 2, -1, 1, 2}, RoundingMode::HalfAwayFromZero, Expect::Value, kMin},
    {Fn::MulAddDiv, {kMin + 1, 2, -1, 1, 2}, RoundingMode::Floor, Expect::Value, kMin},
    {Fn::MulAddDiv, {kMin + 1, 2, -1, 1, 2}, RoundingMode::Ceil, Expect::Value, kMin + 1},
    {Fn::MulAddDiv, {kMin + 1, 2, -1, 1, 2}, RoundingMode::TowardZero, Expect::Value, kMin + 1},
    {Fn::MulAddDiv, {kMax, kMax, kMin, kMin, kMax}, RoundingMode::HalfAwayFromZero, Expect::Overflow, 0},
    {Fn::MulAddDiv, {kMax, kMax, kMin, kMin, kMax}, RoundingMode::Floor, Expect::Overflow, 0},
    {Fn::MulAddDiv, {kMax, kMax, kMin, kMin, kMax}, RoundingMode::Ceil, Expect::Overflow, 0},
    {Fn::MulAddDiv, {kMax, kMax, kMin, kMin, kMax}, RoundingMode::TowardZero, Expect::Overflow, 0},
    {Fn::MulAddDiv, {kMax, kMax, kMin, kMin, kMin}, RoundingMode::HalfAwayFromZero, Expect::Overflow, 0},
    {Fn::MulAddDiv, {kMax, kMax, kMin, kMin, kMin}, RoundingMode::Floor, Expect::Overflow, 0},
    {Fn::MulAddDiv, {kMax, kMax, kMin, kMin, kMin}, RoundingMode::Ceil, Expect::Overflow, 0},
    {Fn::MulAddDiv, {kMax, kMax, kMin, kMin, kMin}, RoundingMode::TowardZero, Expect::Overflow, 0},
    {Fn::MulAddDiv, {kMax, kMax, kMin + 1, kMax, 7}, RoundingMode::HalfAwayFromZero, Expect::Value, 0},
    {Fn::MulAddDiv, {kMax, kMax, kMin + 1, kMax, 7}, RoundingMode::Floor, Expect::Value, 0},
    {Fn::MulAddDiv, {kMax, kMax, kMin + 1, kMax, 7}, RoundingMode::Ceil, Expect::Value, 0},
    {Fn::MulAddDiv, {kMax, kMax, kMin + 1, kMax, 7}, RoundingMode::TowardZero, Expect::Value, 0},
    {Fn::MulAddDiv, {1, 1, 1, 1, 4}, RoundingMode::HalfAwayFromZero, Expect::Value, 1},
    {Fn::MulAddDiv, {1, 1, 1, 1, 4}, RoundingMode::Floor, Expect::Value, 0},
    {Fn::MulAddDiv, {1, 1, 1, 1, 4}, RoundingMode::Ceil, Expect::Value, 1},
    {Fn::MulAddDiv, {1, 1, 1, 1, 4}, RoundingMode::TowardZero, Expect::Value, 0},
    {Fn::MulAddDiv, {-1, 1, -1, 1, 4}, RoundingMode::HalfAwayFromZero, Expect::Value, -1},
    {Fn::MulAddDiv, {-1, 1, -1, 1, 4}, RoundingMode::Floor, Expect::Value, -1},
    {Fn::MulAddDiv, {-1, 1, -1, 1, 4}, RoundingMode::Ceil, Expect::Value, 0},
    {Fn::MulAddDiv, {-1, 1, -1, 1, 4}, RoundingMode::TowardZero, Expect::Value, 0},
    {Fn::MulAddDiv, {2, 1, 3, 1, -2}, RoundingMode::HalfAwayFromZero, Expect::Value, -3},
    {Fn::MulAddDiv, {2, 1, 3, 1, -2}, RoundingMode::Floor, Expect::Value, -3},
    {Fn::MulAddDiv, {2, 1, 3, 1, -2}, RoundingMode::Ceil, Expect::Value, -2},
    {Fn::MulAddDiv, {2, 1, 3, 1, -2}, RoundingMode::TowardZero, Expect::Value, -2},
    {Fn::MulAddDiv, {kMin, kMin, kMax, kMax, kMin + 1}, RoundingMode::HalfAwayFromZero, Expect::Overflow, 0},
    {Fn::MulAddDiv, {kMin, kMin, kMax, kMax, kMin + 1}, RoundingMode::Floor, Expect::Overflow, 0},
    {Fn::MulAddDiv, {kMin, kMin, kMax, kMax, kMin + 1}, RoundingMode::Ceil, Expect::Overflow, 0},
    {Fn::MulAddDiv, {kMin, kMin, kMax, kMax, kMin + 1}, RoundingMode::TowardZero, Expect::Overflow, 0},
    {Fn::MulAddDiv, {kMax, kMax, kMax, kMax, kMax}, RoundingMode::HalfAwayFromZero, Expect::Overflow, 0},
    {Fn::MulAddDiv, {kMax, kMax, kMax, kMax, kMax}, RoundingMode::Floor, Expect::Overflow, 0},
    {Fn::MulAddDiv, {kMax, kMax, kMax, kMax, kMax}, RoundingMode::Ceil, Expect::Overflow, 0},
    {Fn::MulAddDiv, {kMax, kMax, kMax, kMax, kMax}, RoundingMode::TowardZero, Expect::Overflow, 0},
    {Fn::MulAddDiv, {kMin, 1, kMin, 1, 2}, RoundingMode::HalfAwayFromZero, Expect::Value, kMin},
    {Fn::MulAddDiv, {kMin, 1, kMin, 1, 2}, RoundingMode::Floor, Expect::Value, kMin},
    {Fn::MulAddDiv, {kMin, 1, kMin, 1, 2}, RoundingMode::Ceil, Expect::Value, kMin},
    {Fn::MulAddDiv, {kMin, 1, kMin, 1, 2}, RoundingMode::TowardZero, Expect::Value, kMin},
    {Fn::MulAddDiv, {kMin, 1, kMin, 1, -2}, RoundingMode::HalfAwayFromZero, Expect::Overflow, 0},
    {Fn::MulAddDiv, {kMin, 1, kMin, 1, -2}, RoundingMode::Floor, Expect::Overflow, 0},
    {Fn::MulAddDiv, {kMin, 1, kMin, 1, -2}, RoundingMode::Ceil, Expect::Overflow, 0},
    {Fn::MulAddDiv, {kMin, 1, kMin, 1, -2}, RoundingMode::TowardZero, Expect::Overflow, 0},
    {Fn::MulAddDiv, {1, 2, 3, 4, 0}, RoundingMode::HalfAwayFromZero, Expect::DivByZero, 0},
    {Fn::MulAddDiv, {1, 2, 3, 4, 0}, RoundingMode::Floor, Expect::DivByZero, 0},
    {Fn::MulAddDiv, {1, 2, 3, 4, 0}, RoundingMode::Ceil, Expect::DivByZero, 0},
    {Fn::MulAddDiv, {1, 2, 3, 4, 0}, RoundingMode::TowardZero, Expect::DivByZero, 0},
    {Fn::CompareProducts, {kMax, kMax, kMin, kMin, 0}, RoundingMode::HalfAwayFromZero, Expect::Value, -1},
    {Fn::CompareProducts, {kMin, kMin, kMin, kMin, 0}, RoundingMode::HalfAwayFromZero, Expect::Value, 0},
    {Fn::CompareProducts, {kMin, 1, 1, kMin, 0}, RoundingMode::HalfAwayFromZero, Expect::Value, 0},
    {Fn::CompareProducts, {kMin, -1, kMax, 1, 0}, RoundingMode::HalfAwayFromZero, Expect::Value, 1},
    {Fn::CompareProducts, {kMax, -1, kMin, 1, 0}, RoundingMode::HalfAwayFromZero, Expect::Value, 1},
    {Fn::CompareProducts, {4294967296LL, 4294967296LL, kMax, 2, 0}, RoundingMode::HalfAwayFromZero, Expect::Value, 1},
    {Fn::CompareProducts, {-1, kMin, kMax, 1, 0}, RoundingMode::HalfAwayFromZero, Expect::Value, 1},
    {Fn::CompareProducts, {3037000499LL, 3037000499LL, kMax, 1, 0}, RoundingMode::HalfAwayFromZero, Expect::Value, -1},
    {Fn::CompareProducts, {3037000500LL, 3037000500LL, kMax, 1, 0}, RoundingMode::HalfAwayFromZero, Expect::Value, 1},
    {Fn::CompareProducts, {kMin, kMax, kMax, kMin, 0}, RoundingMode::HalfAwayFromZero, Expect::Value, 0},
    {Fn::CompareProducts, {0, kMin, 0, kMax, 0}, RoundingMode::HalfAwayFromZero, Expect::Value, 0},
    {Fn::DivRound, {kMin, -1, 0, 0, 0}, RoundingMode::HalfAwayFromZero, Expect::Overflow, 0},
    {Fn::DivRound, {kMin, -1, 0, 0, 0}, RoundingMode::Floor, Expect::Overflow, 0},
    {Fn::DivRound, {kMin, -1, 0, 0, 0}, RoundingMode::Ceil, Expect::Overflow, 0},
    {Fn::DivRound, {kMin, -1, 0, 0, 0}, RoundingMode::TowardZero, Expect::Overflow, 0},
    {Fn::DivRound, {kMin, 1, 0, 0, 0}, RoundingMode::HalfAwayFromZero, Expect::Value, kMin},
    {Fn::DivRound, {kMin, 1, 0, 0, 0}, RoundingMode::Floor, Expect::Value, kMin},
    {Fn::DivRound, {kMin, 1, 0, 0, 0}, RoundingMode::Ceil, Expect::Value, kMin},
    {Fn::DivRound, {kMin, 1, 0, 0, 0}, RoundingMode::TowardZero, Expect::Value, kMin},
    {Fn::DivRound, {kMax, -1, 0, 0, 0}, RoundingMode::HalfAwayFromZero, Expect::Value, kMin + 1},
    {Fn::DivRound, {kMax, -1, 0, 0, 0}, RoundingMode::Floor, Expect::Value, kMin + 1},
    {Fn::DivRound, {kMax, -1, 0, 0, 0}, RoundingMode::Ceil, Expect::Value, kMin + 1},
    {Fn::DivRound, {kMax, -1, 0, 0, 0}, RoundingMode::TowardZero, Expect::Value, kMin + 1},
    {Fn::DivRound, {kMax, 2, 0, 0, 0}, RoundingMode::HalfAwayFromZero, Expect::Value, 4611686018427387904LL},
    {Fn::DivRound, {kMax, 2, 0, 0, 0}, RoundingMode::Floor, Expect::Value, 4611686018427387903LL},
    {Fn::DivRound, {kMax, 2, 0, 0, 0}, RoundingMode::Ceil, Expect::Value, 4611686018427387904LL},
    {Fn::DivRound, {kMax, 2, 0, 0, 0}, RoundingMode::TowardZero, Expect::Value, 4611686018427387903LL},
    {Fn::DivRound, {kMin, 2, 0, 0, 0}, RoundingMode::HalfAwayFromZero, Expect::Value, -4611686018427387904LL},
    {Fn::DivRound, {kMin, 2, 0, 0, 0}, RoundingMode::Floor, Expect::Value, -4611686018427387904LL},
    {Fn::DivRound, {kMin, 2, 0, 0, 0}, RoundingMode::Ceil, Expect::Value, -4611686018427387904LL},
    {Fn::DivRound, {kMin, 2, 0, 0, 0}, RoundingMode::TowardZero, Expect::Value, -4611686018427387904LL},
    {Fn::DivRound, {kMin, -2, 0, 0, 0}, RoundingMode::HalfAwayFromZero, Expect::Value, 4611686018427387904LL},
    {Fn::DivRound, {kMin, -2, 0, 0, 0}, RoundingMode::Floor, Expect::Value, 4611686018427387904LL},
    {Fn::DivRound, {kMin, -2, 0, 0, 0}, RoundingMode::Ceil, Expect::Value, 4611686018427387904LL},
    {Fn::DivRound, {kMin, -2, 0, 0, 0}, RoundingMode::TowardZero, Expect::Value, 4611686018427387904LL},
    {Fn::DivRound, {kMin + 1, -2, 0, 0, 0}, RoundingMode::HalfAwayFromZero, Expect::Value, 4611686018427387904LL},
    {Fn::DivRound, {kMin + 1, -2, 0, 0, 0}, RoundingMode::Floor, Expect::Value, 4611686018427387903LL},
    {Fn::DivRound, {kMin + 1, -2, 0, 0, 0}, RoundingMode::Ceil, Expect::Value, 4611686018427387904LL},
    {Fn::DivRound, {kMin + 1, -2, 0, 0, 0}, RoundingMode::TowardZero, Expect::Value, 4611686018427387903LL},
    {Fn::DivRound, {7, -2, 0, 0, 0}, RoundingMode::HalfAwayFromZero, Expect::Value, -4},
    {Fn::DivRound, {7, -2, 0, 0, 0}, RoundingMode::Floor, Expect::Value, -4},
    {Fn::DivRound, {7, -2, 0, 0, 0}, RoundingMode::Ceil, Expect::Value, -3},
    {Fn::DivRound, {7, -2, 0, 0, 0}, RoundingMode::TowardZero, Expect::Value, -3},
    {Fn::DivRound, {-7, -2, 0, 0, 0}, RoundingMode::HalfAwayFromZero, Expect::Value, 4},
    {Fn::DivRound, {-7, -2, 0, 0, 0}, RoundingMode::Floor, Expect::Value, 3},
    {Fn::DivRound, {-7, -2, 0, 0, 0}, RoundingMode::Ceil, Expect::Value, 4},
    {Fn::DivRound, {-7, -2, 0, 0, 0}, RoundingMode::TowardZero, Expect::Value, 3},
    {Fn::DivRound, {kMax, kMin, 0, 0, 0}, RoundingMode::HalfAwayFromZero, Expect::Value, -1},
    {Fn::DivRound, {kMax, kMin, 0, 0, 0}, RoundingMode::Floor, Expect::Value, -1},
    {Fn::DivRound, {kMax, kMin, 0, 0, 0}, RoundingMode::Ceil, Expect::Value, 0},
    {Fn::DivRound, {kMax, kMin, 0, 0, 0}, RoundingMode::TowardZero, Expect::Value, 0},
    {Fn::DivRound, {kMin, kMax, 0, 0, 0}, RoundingMode::HalfAwayFromZero, Expect::Value, -1},
    {Fn::DivRound, {kMin, kMax, 0, 0, 0}, RoundingMode::Floor, Expect::Value, -2},
    {Fn::DivRound, {kMin, kMax, 0, 0, 0}, RoundingMode::Ceil, Expect::Value, -1},
    {Fn::DivRound, {kMin, kMax, 0, 0, 0}, RoundingMode::TowardZero, Expect::Value, -1},
    {Fn::DivRound, {kMin, kMin, 0, 0, 0}, RoundingMode::HalfAwayFromZero, Expect::Value, 1},
    {Fn::DivRound, {kMin, kMin, 0, 0, 0}, RoundingMode::Floor, Expect::Value, 1},
    {Fn::DivRound, {kMin, kMin, 0, 0, 0}, RoundingMode::Ceil, Expect::Value, 1},
    {Fn::DivRound, {kMin, kMin, 0, 0, 0}, RoundingMode::TowardZero, Expect::Value, 1},
    {Fn::DivRound, {kMax, kMax, 0, 0, 0}, RoundingMode::HalfAwayFromZero, Expect::Value, 1},
    {Fn::DivRound, {kMax, kMax, 0, 0, 0}, RoundingMode::Floor, Expect::Value, 1},
    {Fn::DivRound, {kMax, kMax, 0, 0, 0}, RoundingMode::Ceil, Expect::Value, 1},
    {Fn::DivRound, {kMax, kMax, 0, 0, 0}, RoundingMode::TowardZero, Expect::Value, 1},
    {Fn::DivRound, {1, kMin, 0, 0, 0}, RoundingMode::HalfAwayFromZero, Expect::Value, 0},
    {Fn::DivRound, {1, kMin, 0, 0, 0}, RoundingMode::Floor, Expect::Value, -1},
    {Fn::DivRound, {1, kMin, 0, 0, 0}, RoundingMode::Ceil, Expect::Value, 0},
    {Fn::DivRound, {1, kMin, 0, 0, 0}, RoundingMode::TowardZero, Expect::Value, 0},
    {Fn::DivRound, {4611686018427387904LL, kMax, 0, 0, 0}, RoundingMode::HalfAwayFromZero, Expect::Value, 1},
    {Fn::DivRound, {4611686018427387904LL, kMax, 0, 0, 0}, RoundingMode::Floor, Expect::Value, 0},
    {Fn::DivRound, {4611686018427387904LL, kMax, 0, 0, 0}, RoundingMode::Ceil, Expect::Value, 1},
    {Fn::DivRound, {4611686018427387904LL, kMax, 0, 0, 0}, RoundingMode::TowardZero, Expect::Value, 0},
    {Fn::DivRound, {4611686018427387903LL, kMax, 0, 0, 0}, RoundingMode::HalfAwayFromZero, Expect::Value, 0},
    {Fn::DivRound, {4611686018427387903LL, kMax, 0, 0, 0}, RoundingMode::Floor, Expect::Value, 0},
    {Fn::DivRound, {4611686018427387903LL, kMax, 0, 0, 0}, RoundingMode::Ceil, Expect::Value, 1},
    {Fn::DivRound, {4611686018427387903LL, kMax, 0, 0, 0}, RoundingMode::TowardZero, Expect::Value, 0},
    {Fn::DivRound, {-4611686018427387904LL, kMax, 0, 0, 0}, RoundingMode::HalfAwayFromZero, Expect::Value, -1},
    {Fn::DivRound, {-4611686018427387904LL, kMax, 0, 0, 0}, RoundingMode::Floor, Expect::Value, -1},
    {Fn::DivRound, {-4611686018427387904LL, kMax, 0, 0, 0}, RoundingMode::Ceil, Expect::Value, 0},
    {Fn::DivRound, {-4611686018427387904LL, kMax, 0, 0, 0}, RoundingMode::TowardZero, Expect::Value, 0},
    {Fn::DivRound, {5, 0, 0, 0, 0}, RoundingMode::HalfAwayFromZero, Expect::DivByZero, 0},
    {Fn::DivRound, {5, 0, 0, 0, 0}, RoundingMode::Floor, Expect::DivByZero, 0},
    {Fn::DivRound, {5, 0, 0, 0, 0}, RoundingMode::Ceil, Expect::DivByZero, 0},
    {Fn::DivRound, {5, 0, 0, 0, 0}, RoundingMode::TowardZero, Expect::DivByZero, 0},
// clang-format on
};

}  // namespace

TEST(Unit_ARC_05, T99_Int128BoundaryTableRunsOnEveryCompiler) {
  Trace({.req = "ARC-05", .ac = "ARC-05.AC1,ARC-05.AC2", .type = 'U'});
  int checked = 0;
  for (const auto& c : kInt128Cases) {
    const auto* x = c.args;
    std::int64_t got = 0;
    Expect what = Expect::Value;
    try {
      switch (c.fn) {
        case Fn::MulDiv: got = int128::MulDiv(x[0], x[1], x[4], c.mode); break;
        case Fn::MulAddDiv: got = int128::MulAddDiv(x[0], x[1], x[2], x[3], x[4], c.mode); break;
        case Fn::CompareProducts: got = int128::CompareProducts(x[0], x[1], x[2], x[3]); break;
        case Fn::DivRound: got = int128::DivRound(x[0], x[1], c.mode); break;
      }
    } catch (const NumericError& e) {
      what = e.kind() == NumericErrorKind::Overflow ? Expect::Overflow : Expect::DivByZero;
    }
    const std::string where = "case " + std::to_string(checked) + " fn " + std::to_string(static_cast<int>(c.fn)) + " args " +
                              std::to_string(x[0]) + "," + std::to_string(x[1]) + "," + std::to_string(x[2]) + "," + std::to_string(x[3]) +
                              "," + std::to_string(x[4]) + " mode " + std::to_string(static_cast<int>(c.mode));
    EXPECT_EQ(static_cast<int>(what), static_cast<int>(c.expect)) << where;
    if (what == Expect::Value && c.expect == Expect::Value) {
      if (c.fn == Fn::CompareProducts) {
        EXPECT_EQ((got > 0) - (got < 0), c.value) << where;
      } else {
        EXPECT_EQ(got, c.value) << where;
      }
    }
    ++checked;
  }
  EXPECT_EQ(checked, 219);
}
