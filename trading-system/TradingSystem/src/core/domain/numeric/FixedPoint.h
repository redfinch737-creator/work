#pragma once
/// @file FixedPoint.h
/// @brief 定点数类型（ARC-05）：Money、Price、Quantity（× 10⁴）与 Ratio（× 10⁶）。
///
/// 规则（ARC-05）：
/// - 金额、价格：int64 定点 × 10⁴（1 美元 = 10000 raw）。
/// - 股数：int64 定点 × 10⁴（支持小数股；1 股 = 10000 raw）。系统只下整数股订单（§4.1 小数股）。
/// - 比例与百分比：int64 定点 × 10⁶（100% = 1.0 = 1'000'000 raw；1 个百分点 = 10'000 raw）。
/// - 乘除中间结果用 128 位（见 Int128.h）；取整默认"四舍五入、0.5 远离零"，例外只有 PF-10 买 floor / 卖 ceil。
/// - 溢出或除零抛 ts::NumericError（唯一的异常，见 NumericError.h），**不截断**。
/// - IBKR 传来的 double 只在适配层边界用 FromDouble 一次性转换，并保留原值（适配层职责）。
/// - 指标计算用 double，不用这些类型。
/// - 十进制文本（ToString / Parse）是 NFR-04 规范化账本导出的格式：固定小数位（× 10⁴ 类型 4 位，Ratio 6 位），
///   负号在前，无千分位，无前导 '+'，例如 "-0.0001"、"233.3333"、"0.050000"。
///
/// 不同类型之间不能隐式混算（例如 Money + Price 编译失败），跨类型运算只能用本文件下方的具名函数。

#include <compare>
#include <cstdint>
#include <string>
#include <string_view>

#include "domain/common/Result.h"
#include "domain/numeric/Rounding.h"

namespace ts {

struct MoneyTag {};
struct PriceTag {};
struct QuantityTag {};
struct RatioTag {};

/// @brief 强类型定点数。Tag 区分语义，Scale 为每 1 个单位对应的 raw 值。
template <class Tag, std::int64_t Scale>
class Fixed {
 public:
  static constexpr std::int64_t kScale = Scale;

  constexpr Fixed() noexcept = default;

  /// @brief 用 raw 值构造（raw = 实际值 × Scale）。不做任何检查。
  static constexpr Fixed FromRaw(std::int64_t raw) noexcept { Fixed f; f.raw_ = raw; return f; }

  /// @brief 用整数单位构造，如 Money::FromUnits(200) = 200 美元。@throws NumericError(Overflow)
  static Fixed FromUnits(std::int64_t units);

  /// @brief 解析十进制文本（如 "233.3333"、"-0.00005"）。
  /// @param text 可带负号；小数位多于本类型精度时按 mode 取整（ARC-05.AC1 舍入边界）。
  /// @return 失败：ParseError（格式错误）、Overflow（超出 int64）。
  /// @req ARC-05.AC1 @ex EX-NM-02
  static Result<Fixed> Parse(std::string_view text, RoundingMode mode = RoundingMode::HalfAwayFromZero);

  /// @brief 适配层边界：IBKR double → 定点（ARC-05 "一次性转换"）。
  /// @details 转换按 double 的**最短十进制表示**（std::to_chars 默认格式）取整，因此 0.1 + 0.2 → "0.30000000000000004" → 0.3000
  ///          （此转换口径为 Agent3 提议，见待澄清 Q-33）。
  /// @return 失败：InvalidArgument（NaN / 无穷大）、Overflow。
  /// @req ARC-05, ARC-05.AC1（0.1 + 0.2 样本）
  static Result<Fixed> FromDouble(double value, RoundingMode mode = RoundingMode::HalfAwayFromZero);

  [[nodiscard]] constexpr std::int64_t raw() const noexcept { return raw_; }

  /// @brief 十进制文本（NFR-04 规范化格式，见文件头）。
  [[nodiscard]] std::string ToString() const;

  /// @brief 只用于显示与日志，**不得**参与任何账本计算。
  [[nodiscard]] double ToDoubleForDisplay() const noexcept;

  [[nodiscard]] constexpr bool IsZero() const noexcept { return raw_ == 0; }
  [[nodiscard]] constexpr bool IsNegative() const noexcept { return raw_ < 0; }

  friend constexpr auto operator<=>(const Fixed&, const Fixed&) noexcept = default;
  friend constexpr bool operator==(const Fixed&, const Fixed&) noexcept = default;

  // 同类型加减与取负：溢出时抛 NumericError(Overflow)（ARC-05.AC2）。
  friend Fixed operator+(Fixed a, Fixed b) { return Add(a, b); }
  friend Fixed operator-(Fixed a, Fixed b) { return Sub(a, b); }
  Fixed operator-() const { return Neg(*this); }
  Fixed& operator+=(Fixed o) { *this = Add(*this, o); return *this; }
  Fixed& operator-=(Fixed o) { *this = Sub(*this, o); return *this; }

  /// @brief 乘以整数（如股数 × 2）。@throws NumericError(Overflow)
  [[nodiscard]] Fixed MulInt(std::int64_t k) const;

  /// @brief 取绝对值。@throws NumericError(Overflow)（INT64_MIN）
  [[nodiscard]] Fixed Abs() const;

 private:
  static Fixed Add(Fixed a, Fixed b);
  static Fixed Sub(Fixed a, Fixed b);
  static Fixed Neg(Fixed a);

  std::int64_t raw_{0};
};

using Money = Fixed<MoneyTag, 10'000>;        ///< 美元 × 10⁴
using Price = Fixed<PriceTag, 10'000>;        ///< 美元 / 股 × 10⁴
using Quantity = Fixed<QuantityTag, 10'000>;  ///< 股 × 10⁴（支持小数股）
using Ratio = Fixed<RatioTag, 1'000'000>;     ///< 比例 × 10⁶（1.0 = 100%）

/// @brief 百分点构造便捷函数：PercentPoints(5) = 0.05 = Ratio raw 50'000。@throws NumericError(Overflow)
Ratio PercentPoints(std::int64_t pp);

/// @brief 用"万分之一个百分点"精度构造：PercentPointsE4(49900) = 4.99 个百分点（PF-06.AC1 边界样本用）。
Ratio PercentPointsE4(std::int64_t ppTimes1e4);

// ====================== 跨类型运算（ARC-05：128 位中间结果） ======================

/// @brief 市值 = 价格 × 股数。@throws NumericError(Overflow) @req ARC-05.AC2, PF-07 @ex EX-NM-01
Money MulPriceQty(Price price, Quantity qty, RoundingMode mode = RoundingMode::HalfAwayFromZero);

/// @brief 金额 × 比例（如 类别目标市值 = 净值 × 有效目标，PF-10①）。@throws NumericError(Overflow)
Money MulMoneyRatio(Money amount, Ratio ratio, RoundingMode mode = RoundingMode::HalfAwayFromZero);

/// @brief 比例 = part ÷ whole（如 Actual 比例，PF-07；PF-04 先算到 10⁻⁶）。
/// @return whole == 0 时返回 DivisionByZero（不抛异常，便于"空组合"等业务判断）。
/// @throws NumericError(Overflow) 结果超出 int64
Result<Ratio> RatioOf(Money part, Money whole, RoundingMode mode = RoundingMode::HalfAwayFromZero);

/// @brief 股数 = 金额 ÷ 价格（实数股数，精度 10⁻⁴）。
/// @return price == 0 时返回 DivisionByZero。@throws NumericError(Overflow)
Result<Quantity> DivMoneyByPrice(Money amount, Price price, RoundingMode mode = RoundingMode::HalfAwayFromZero);

/// @brief 价格 = 金额 ÷ 股数（如加权平均锚点，PF-08②）。
/// @return qty == 0 时返回 DivisionByZero。@throws NumericError(Overflow)
Result<Price> DivMoneyByQty(Money amount, Quantity qty, RoundingMode mode = RoundingMode::HalfAwayFromZero);

/// @brief 价格 × 比例（如止损价 = 锚点 × (1 − Z)，§4.2 第 2 行）。@throws NumericError(Overflow)
Price MulPriceRatio(Price price, Ratio ratio, RoundingMode mode = RoundingMode::HalfAwayFromZero);

/// @brief 整数股数部分（向零截断）。§4.1 小数股：保护单数量、可卖股数只用整数部分。
/// @return 例如 10.5432 股 → 10（EX-PF-15）
std::int64_t WholeShares(Quantity qty) noexcept;

/// @brief 小数股部分（qty − 整数部分）。@return 例如 10.5432 → 0.5432
Quantity FractionalShares(Quantity qty) noexcept;

/// @brief 整数股 → Quantity。@throws NumericError(Overflow)
Quantity SharesToQuantity(std::int64_t shares);

}  // namespace ts
