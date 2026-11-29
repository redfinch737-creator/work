#include "domain/numeric/Int128.h"

#include <limits>

#include "domain/common/NumericError.h"

// ARC-05（v1.2.4）：GCC / Clang 用 __int128；没有 __int128 的编译器（MSVC）用 Int128Portable.h 的纯 C++ 可移植实现（与 __int128 逐值一致）。
// 定义 TS_INT128_FORCE_PORTABLE 可在 GCC / Clang 上强制改用可移植实现（用于在 Linux 上验证 MSVC 分支）。
#if defined(__SIZEOF_INT128__) && !defined(TS_INT128_FORCE_PORTABLE)
#define TS_INT128_NATIVE 1
#else
#define TS_INT128_NATIVE 0
#include "domain/numeric/Int128Portable.h"
#endif

namespace ts::int128 {

namespace {

[[noreturn]] void ThrowOverflow(const char* what) { throw NumericError(NumericErrorKind::Overflow, what); }
[[noreturn]] void ThrowDivZero(const char* what) { throw NumericError(NumericErrorKind::DivisionByZero, what); }

#if TS_INT128_NATIVE
__extension__ typedef __int128 Wide;  // __extension__：-Wpedantic 下不报 ISO C++ 不支持 __int128

Wide WideOf(std::int64_t v) noexcept { return static_cast<Wide>(v); }
Wide WideMul(std::int64_t a, std::int64_t b) noexcept { return static_cast<Wide>(a) * static_cast<Wide>(b); }  // |a·b| ≤ 2^126
Wide WideAdd(Wide a, Wide b) noexcept { return a + b; }
int WideCompare(Wide a, Wide b) noexcept { return a < b ? -1 : (a > b ? 1 : 0); }

bool WideToI64(Wide v, std::int64_t& out) noexcept {
  if (v > static_cast<Wide>(std::numeric_limits<std::int64_t>::max()) || v < static_cast<Wide>(std::numeric_limits<std::int64_t>::min())) {
    return false;
  }
  out = static_cast<std::int64_t>(v);
  return true;
}

/// round(n / d)，d != 0。C++ 的 / 与 % 向零截断：q·d + r = n，|r| < |d|，r 与 n 同号。
Wide WideDivRound(Wide n, std::int64_t divisor, RoundingMode mode) noexcept {
  const Wide d = divisor;
  Wide q = n / d;
  const Wide r = n % d;
  if (r == 0) return q;
  const bool negative = (r < 0) != (d < 0);  // 精确商为负
  switch (mode) {
    case RoundingMode::HalfAwayFromZero:
      if ((r < 0 ? -r : r) * 2 >= (d < 0 ? -d : d)) q += negative ? -1 : 1;  // |r|·2 ≥ |d|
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
#else
using Wide = portable::S128;

Wide WideOf(std::int64_t v) noexcept { return portable::FromI64(v); }
Wide WideMul(std::int64_t a, std::int64_t b) noexcept { return portable::Mul(a, b); }
Wide WideAdd(Wide a, Wide b) noexcept { return portable::Add(a, b); }
int WideCompare(Wide a, Wide b) noexcept { return portable::Compare(a, b); }
bool WideToI64(Wide v, std::int64_t& out) noexcept { return portable::ToI64(v, out); }
Wide WideDivRound(Wide n, std::int64_t d, RoundingMode mode) noexcept { return portable::DivRound(n, d, mode); }
#endif

std::int64_t Narrow(Wide v, const char* what) {
  std::int64_t out = 0;
  if (!WideToI64(v, out)) ThrowOverflow(what);
  return out;
}

}  // namespace

std::int64_t MulDiv(std::int64_t a, std::int64_t b, std::int64_t d, RoundingMode mode) {
  if (d == 0) ThrowDivZero("MulDiv: division by zero");
  return Narrow(WideDivRound(WideMul(a, b), d, mode), "MulDiv: result overflows int64");
}

std::int64_t CheckedMul(std::int64_t a, std::int64_t b) { return Narrow(WideMul(a, b), "CheckedMul: overflow"); }

std::int64_t CheckedAdd(std::int64_t a, std::int64_t b) { return Narrow(WideAdd(WideOf(a), WideOf(b)), "CheckedAdd: overflow"); }

std::int64_t CheckedSub(std::int64_t a, std::int64_t b) {
  // a − b = a + (−b)；−INT64_MIN 在 64 位放不下，所以在 128 位里取负
  return Narrow(WideAdd(WideOf(a), WideMul(b, -1)), "CheckedSub: overflow");
}

std::int64_t MulAddDiv(std::int64_t a, std::int64_t b, std::int64_t c, std::int64_t d, std::int64_t divisor, RoundingMode mode) {
  if (divisor == 0) ThrowDivZero("MulAddDiv: division by zero");
  // 每个乘积 ≤ 2^126，和 ≤ 2^127：可移植实现的绝对值放得下；__int128 只在四个参数都取 INT64_MIN 时溢出（业务输入远小于此）
  return Narrow(WideDivRound(WideAdd(WideMul(a, b), WideMul(c, d)), divisor, mode), "MulAddDiv: result overflows int64");
}

int CompareProducts(std::int64_t a, std::int64_t b, std::int64_t c, std::int64_t d) noexcept {
  return WideCompare(WideMul(a, b), WideMul(c, d));
}

std::int64_t DivRound(std::int64_t n, std::int64_t d, RoundingMode mode) {
  if (d == 0) ThrowDivZero("DivRound: division by zero");
  return Narrow(WideDivRound(WideOf(n), d, mode), "DivRound: overflow");
}

}  // namespace ts::int128
