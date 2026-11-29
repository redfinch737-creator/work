#pragma once
/// @file Int128Portable.h
/// @brief 不依赖 __int128 的 128 位有符号运算（符号 + 128 位无符号绝对值），供没有 __int128 的编译器（MSVC）使用。
///
/// 依据规格书 ARC-05（v1.2.4，07 §1.10）："GCC / Clang 用 `__int128`；MSVC 用纯 C++ 可移植 128 位实现，结果须与 `__int128`
/// 逐值一致并有比对测试；以后可在同一接口下换成编译器内建函数，语义不变"。
///
/// 只实现 Int128.cpp 需要的运算：64 × 64 → 128 乘法、128 位加法、比较、128 ÷ 64 带取整的除法、收窄回 int64。
/// GCC / Clang 构建仍用 __int128；单元测试 Unit_ARC_05.T95/T96 在 GCC / Clang 上把本实现与 __int128 逐值比对，
/// 并可用 -DTS_INT128_FORCE_PORTABLE 让 Int128.cpp 整体改用本实现跑全部测试（见 docs/p0-implementation-notes.md）。
/// 内部头文件：业务代码请用 Int128.h。

#include <cstdint>
#include <limits>

#include "domain/numeric/Rounding.h"

namespace ts::int128::portable {

/// @brief 128 位无符号数。
struct U128 {
  std::uint64_t hi{0};
  std::uint64_t lo{0};
  friend constexpr bool operator==(const U128&, const U128&) noexcept = default;
};

/// @brief 128 位有符号数（符号 + 绝对值；0 的符号恒为正）。
struct S128 {
  bool negative{false};
  U128 mag{};
  friend constexpr bool operator==(const S128&, const S128&) noexcept = default;
};

constexpr int Compare(U128 a, U128 b) noexcept {
  if (a.hi != b.hi) return a.hi < b.hi ? -1 : 1;
  if (a.lo != b.lo) return a.lo < b.lo ? -1 : 1;
  return 0;
}

constexpr bool IsZero(U128 a) noexcept { return a.hi == 0 && a.lo == 0; }

/// a + b（调用方保证不超过 2^128 − 1）。
constexpr U128 Add(U128 a, U128 b) noexcept {
  U128 r{a.hi + b.hi, a.lo + b.lo};
  if (r.lo < a.lo) ++r.hi;  // 低位进位
  return r;
}

/// a − b，要求 a ≥ b。
constexpr U128 Sub(U128 a, U128 b) noexcept {
  U128 r{a.hi - b.hi, a.lo - b.lo};
  if (a.lo < b.lo) --r.hi;  // 低位借位
  return r;
}

/// 64 × 64 → 128（32 位分段乘法）。
constexpr U128 MulU64(std::uint64_t a, std::uint64_t b) noexcept {
  constexpr std::uint64_t kMask = 0xFFFF'FFFFull;
  const std::uint64_t a0 = a & kMask, a1 = a >> 32, b0 = b & kMask, b1 = b >> 32;
  const std::uint64_t p00 = a0 * b0, p01 = a0 * b1, p10 = a1 * b0, p11 = a1 * b1;
  const std::uint64_t mid = (p00 >> 32) + (p01 & kMask) + (p10 & kMask);  // ≤ 3 × (2^32 − 1)，不溢出
  return U128{p11 + (p01 >> 32) + (p10 >> 32) + (mid >> 32), (mid << 32) | (p00 & kMask)};
}

/// n ÷ d（d ≠ 0，d ≤ 2^63）：逐位长除法，返回商并写出余数。
constexpr U128 DivModU64(U128 n, std::uint64_t d, std::uint64_t& remainder) noexcept {
  U128 q{};
  std::uint64_t r = 0;
  for (int i = 127; i >= 0; --i) {
    const std::uint64_t bit = i >= 64 ? (n.hi >> (i - 64)) & 1u : (n.lo >> i) & 1u;
    r = (r << 1) | bit;  // r < d ≤ 2^63，左移不溢出
    if (r >= d) {
      r -= d;
      if (i >= 64) {
        q.hi |= std::uint64_t{1} << (i - 64);
      } else {
        q.lo |= std::uint64_t{1} << i;
      }
    }
  }
  remainder = r;
  return q;
}

constexpr std::uint64_t AbsU64(std::int64_t v) noexcept {
  return v < 0 ? std::uint64_t{0} - static_cast<std::uint64_t>(v) : static_cast<std::uint64_t>(v);
}

constexpr S128 Make(bool negative, U128 mag) noexcept { return S128{negative && !IsZero(mag), mag}; }

constexpr S128 FromI64(std::int64_t v) noexcept { return Make(v < 0, U128{0, AbsU64(v)}); }

constexpr S128 Mul(std::int64_t a, std::int64_t b) noexcept { return Make((a < 0) != (b < 0), MulU64(AbsU64(a), AbsU64(b))); }

/// x + y（调用方保证 |x| + |y| < 2^128）。
constexpr S128 Add(S128 x, S128 y) noexcept {
  if (x.negative == y.negative) return Make(x.negative, Add(x.mag, y.mag));
  const int c = Compare(x.mag, y.mag);
  if (c == 0) return S128{};
  return c > 0 ? Make(x.negative, Sub(x.mag, y.mag)) : Make(y.negative, Sub(y.mag, x.mag));
}

constexpr S128 Negate(S128 x) noexcept { return Make(!x.negative, x.mag); }

constexpr int Compare(S128 x, S128 y) noexcept {
  if (x.negative != y.negative) return x.negative ? -1 : 1;
  const int c = Compare(x.mag, y.mag);
  return x.negative ? -c : c;
}

/// 收窄到 int64；超出范围返回 false。
constexpr bool ToI64(S128 v, std::int64_t& out) noexcept {
  constexpr std::uint64_t kMinMag = std::uint64_t{1} << 63;  // |INT64_MIN|
  if (v.mag.hi != 0) return false;
  if (!v.negative) {
    if (v.mag.lo > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max())) return false;
    out = static_cast<std::int64_t>(v.mag.lo);
    return true;
  }
  if (v.mag.lo > kMinMag) return false;
  out = v.mag.lo == kMinMag ? std::numeric_limits<std::int64_t>::min() : -static_cast<std::int64_t>(v.mag.lo);
  return true;
}

/// round(n ÷ d)，d ≠ 0，按 mode 取整（与 Int128.cpp 中 __int128 版本的语义相同）。
constexpr S128 DivRound(S128 n, std::int64_t d, RoundingMode mode) noexcept {
  const std::uint64_t absD = AbsU64(d);
  std::uint64_t r = 0;
  U128 q = DivModU64(n.mag, absD, r);
  const bool negative = n.negative != (d < 0);  // 精确商的符号（n = 0 时 r = 0，不进入取整）
  if (r != 0) {
    bool up = false;  // 绝对值是否 +1
    switch (mode) {
      case RoundingMode::HalfAwayFromZero: up = r >= absD - r; break;  // 2r ≥ |d|，写成减法避免溢出
      case RoundingMode::Floor: up = negative; break;
      case RoundingMode::Ceil: up = !negative; break;
      case RoundingMode::TowardZero: break;
    }
    if (up) q = Add(q, U128{0, 1});
  }
  return Make(negative, q);
}

}  // namespace ts::int128::portable
