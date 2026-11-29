#include "domain/numeric/FixedPoint.h"

#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <limits>
#include <string>
#include <system_error>

#include "domain/common/NumericError.h"
#include "domain/numeric/Int128.h"

namespace ts {

namespace {

constexpr int ScaleDigits(std::int64_t scale) {
  int n = 0;
  while (scale > 1) {
    scale /= 10;
    ++n;
  }
  return n;
}

constexpr std::uint64_t kNegLimit = std::uint64_t{1} << 63U;  // |INT64_MIN|
constexpr std::uint64_t kPosLimit = kNegLimit - 1;            // INT64_MAX

bool IsDigit(char c) noexcept { return c >= '0' && c <= '9'; }

/// 十进制文本 → raw（= 值 × 10^scaleDigits），按 mode 一次取整（ARC-05）。
/// allowExponent 只在 FromDouble 内部使用（std::to_chars 最短表示可能带 e±NN，06 Q-33）；Parse 不接受指数。
Result<std::int64_t> ParseDecimal(std::string_view text, int scaleDigits, RoundingMode mode, bool allowExponent) {
  const std::string_view original = text;
  bool negative = false;
  if (!text.empty() && text.front() == '-') {
    negative = true;
    text.remove_prefix(1);
  }
  std::string digits;
  std::size_t intDigits = 0;
  std::size_t fracDigits = 0;
  std::size_t i = 0;
  while (i < text.size() && IsDigit(text[i])) {
    digits.push_back(text[i++]);
    ++intDigits;
  }
  if (i < text.size() && text[i] == '.') {
    ++i;
    while (i < text.size() && IsDigit(text[i])) {
      digits.push_back(text[i++]);
      ++fracDigits;
    }
    if (fracDigits == 0) return MakeError(ErrorCode::ParseError, "decimal: no digits after '.': " + std::string(original));
  }
  if (intDigits == 0) return MakeError(ErrorCode::ParseError, "decimal: no integer digits: " + std::string(original));
  long long exponent = 0;
  if (allowExponent && i < text.size() && (text[i] == 'e' || text[i] == 'E')) {
    ++i;
    // std::to_chars 的科学计数法总是 e+NN / e-NN，至少两位指数（double 指数 ≤ 3 位）
    const bool expNegative = text[i] == '-';
    ++i;
    while (i < text.size()) exponent = exponent * 10 + (text[i++] - '0');
    if (expNegative) exponent = -exponent;
  }
  if (i != text.size()) return MakeError(ErrorCode::ParseError, "decimal: unexpected character: " + std::string(original));

  // 值 = digits × 10^(exponent − fracDigits)；raw = digits × 10^shift
  const long long shift = exponent - static_cast<long long>(fracDigits) + scaleDigits;
  std::size_t keep = digits.size();
  std::size_t firstDropped = 0;  // 被舍去的最高位数字
  bool anyDropped = false;       // 被舍去的部分是否非 0
  if (shift < 0) {
    const auto drop = static_cast<std::size_t>(-shift);
    if (drop >= digits.size()) {
      firstDropped = drop == digits.size() ? static_cast<std::size_t>(digits[0] - '0') : 0;
      for (const char c : digits) anyDropped = anyDropped || c != '0';
      keep = 0;
    } else {
      keep = digits.size() - drop;
      firstDropped = static_cast<std::size_t>(digits[keep] - '0');
      for (std::size_t k = keep; k < digits.size(); ++k) anyDropped = anyDropped || digits[k] != '0';
    }
  }
  const std::uint64_t limit = negative ? kNegLimit : kPosLimit;
  const auto overflow = [&] { return MakeError(ErrorCode::Overflow, "decimal: out of int64 range: " + std::string(original)); };
  std::uint64_t mag = 0;
  const auto push = [&](std::uint64_t d) {
    if (mag > (limit - d) / 10) return false;
    mag = mag * 10 + d;
    return true;
  };
  for (std::size_t k = 0; k < keep; ++k) {
    if (!push(static_cast<std::uint64_t>(digits[k] - '0'))) return overflow();
  }
  for (long long k = 0; k < shift; ++k) {
    if (!push(0)) return overflow();
  }
  bool roundUp = false;
  switch (mode) {
    case RoundingMode::HalfAwayFromZero: roundUp = firstDropped >= 5; break;
    case RoundingMode::Floor: roundUp = negative && anyDropped; break;
    case RoundingMode::Ceil: roundUp = !negative && anyDropped; break;
    case RoundingMode::TowardZero: break;
  }
  if (roundUp) {
    if (mag == limit) return overflow();
    ++mag;
  }
  if (negative) return mag == kNegLimit ? std::numeric_limits<std::int64_t>::min() : -static_cast<std::int64_t>(mag);
  return static_cast<std::int64_t>(mag);
}

}  // namespace

// ---- Fixed<Tag, Scale> 成员 ----
template <class Tag, std::int64_t Scale>
Fixed<Tag, Scale> Fixed<Tag, Scale>::FromUnits(std::int64_t units) {
  return FromRaw(int128::CheckedMul(units, Scale));
}

template <class Tag, std::int64_t Scale>
Result<Fixed<Tag, Scale>> Fixed<Tag, Scale>::Parse(std::string_view text, RoundingMode mode) {
  const auto raw = ParseDecimal(text, ScaleDigits(Scale), mode, /*allowExponent=*/false);
  if (!raw) return raw.error();
  return FromRaw(raw.value());
}

template <class Tag, std::int64_t Scale>
Result<Fixed<Tag, Scale>> Fixed<Tag, Scale>::FromDouble(double value, RoundingMode mode) {
  if (!std::isfinite(value)) return MakeError(ErrorCode::InvalidArgument, "FromDouble: NaN or infinity");
  std::array<char, 64> buf{};
  // 最短往返十进制表示（06 Q-33）；有限 double 的最短表示不超过 24 个字符，64 字节必然够用
  const auto res = std::to_chars(buf.data(), buf.data() + buf.size(), value);
  const auto raw = ParseDecimal(std::string_view(buf.data(), static_cast<std::size_t>(res.ptr - buf.data())),
                                ScaleDigits(Scale), mode, /*allowExponent=*/true);
  if (!raw) return raw.error();
  return FromRaw(raw.value());
}

template <class Tag, std::int64_t Scale>
std::string Fixed<Tag, Scale>::ToString() const {
  constexpr int kDigits = ScaleDigits(Scale);
  const bool negative = raw_ < 0;
  const std::uint64_t mag = negative ? (~static_cast<std::uint64_t>(raw_) + 1U) : static_cast<std::uint64_t>(raw_);
  const auto scale = static_cast<std::uint64_t>(Scale);
  std::string frac = std::to_string(mag % scale);
  frac.insert(0, static_cast<std::size_t>(kDigits) - frac.size(), '0');
  return (negative ? "-" : "") + std::to_string(mag / scale) + "." + frac;
}

template <class Tag, std::int64_t Scale>
double Fixed<Tag, Scale>::ToDoubleForDisplay() const noexcept {
  return static_cast<double>(raw_) / static_cast<double>(Scale);
}

template <class Tag, std::int64_t Scale>
Fixed<Tag, Scale> Fixed<Tag, Scale>::MulInt(std::int64_t k) const {
  return FromRaw(int128::CheckedMul(raw_, k));
}

template <class Tag, std::int64_t Scale>
Fixed<Tag, Scale> Fixed<Tag, Scale>::Abs() const {
  return raw_ < 0 ? Neg(*this) : *this;
}

template <class Tag, std::int64_t Scale>
Fixed<Tag, Scale> Fixed<Tag, Scale>::Add(Fixed a, Fixed b) {
  return FromRaw(int128::CheckedAdd(a.raw_, b.raw_));
}

template <class Tag, std::int64_t Scale>
Fixed<Tag, Scale> Fixed<Tag, Scale>::Sub(Fixed a, Fixed b) {
  return FromRaw(int128::CheckedSub(a.raw_, b.raw_));
}

template <class Tag, std::int64_t Scale>
Fixed<Tag, Scale> Fixed<Tag, Scale>::Neg(Fixed a) {
  return FromRaw(int128::CheckedSub(0, a.raw_));
}

// 显式实例化（ARC-05 的四种定点类型）
template class Fixed<MoneyTag, 10'000>;
template class Fixed<PriceTag, 10'000>;
template class Fixed<QuantityTag, 10'000>;
template class Fixed<RatioTag, 1'000'000>;

// ---- 跨类型运算（128 位中间结果，一次取整）----
Ratio PercentPoints(std::int64_t pp) { return Ratio::FromRaw(int128::CheckedMul(pp, 10'000)); }
Ratio PercentPointsE4(std::int64_t ppTimes1e4) { return Ratio::FromRaw(ppTimes1e4); }

Money MulPriceQty(Price price, Quantity qty, RoundingMode mode) {
  return Money::FromRaw(int128::MulDiv(price.raw(), qty.raw(), Quantity::kScale, mode));
}

Money MulMoneyRatio(Money amount, Ratio ratio, RoundingMode mode) {
  return Money::FromRaw(int128::MulDiv(amount.raw(), ratio.raw(), Ratio::kScale, mode));
}

Result<Ratio> RatioOf(Money part, Money whole, RoundingMode mode) {
  if (whole.IsZero()) return MakeError(ErrorCode::DivisionByZero, "RatioOf: whole == 0");
  return Ratio::FromRaw(int128::MulDiv(part.raw(), Ratio::kScale, whole.raw(), mode));
}

Result<Quantity> DivMoneyByPrice(Money amount, Price price, RoundingMode mode) {
  if (price.IsZero()) return MakeError(ErrorCode::DivisionByZero, "DivMoneyByPrice: price == 0");
  return Quantity::FromRaw(int128::MulDiv(amount.raw(), Price::kScale, price.raw(), mode));
}

Result<Price> DivMoneyByQty(Money amount, Quantity qty, RoundingMode mode) {
  if (qty.IsZero()) return MakeError(ErrorCode::DivisionByZero, "DivMoneyByQty: qty == 0");
  return Price::FromRaw(int128::MulDiv(amount.raw(), Quantity::kScale, qty.raw(), mode));
}

Price MulPriceRatio(Price price, Ratio ratio, RoundingMode mode) {
  return Price::FromRaw(int128::MulDiv(price.raw(), ratio.raw(), Ratio::kScale, mode));
}

std::int64_t WholeShares(Quantity qty) noexcept { return qty.raw() / Quantity::kScale; }
Quantity FractionalShares(Quantity qty) noexcept { return Quantity::FromRaw(qty.raw() % Quantity::kScale); }
Quantity SharesToQuantity(std::int64_t shares) { return Quantity::FromRaw(int128::CheckedMul(shares, Quantity::kScale)); }

}  // namespace ts
