#pragma once
/// @file Int128.h
/// @brief 128 位中间结果的乘除运算（ARC-05）。
///
/// GCC / Clang 用 __int128；MSVC 没有 __int128，实现时用 `_mul128` / `_umul128` / `_div128` 内建函数封装
/// （规格书 ARC-05 原文）。本头文件只声明可移植接口，不暴露编译器专有类型。
///
/// 所有函数在最终结果超出 int64 或除数为 0 时抛出 ts::NumericError（见 NumericError.h），**不截断**。

#include <cstdint>

#include "domain/numeric/Rounding.h"

namespace ts::int128 {

/// @brief 计算 round(a × b ÷ d)，中间乘积用 128 位，最终按 mode 取整。
/// @param a,b 乘数（可为负）
/// @param d 除数（可为负，不得为 0）
/// @param mode 取整方式（默认 ARC-05 的"四舍五入、0.5 远离零"）
/// @return int64 结果
/// @throws NumericError(Overflow) 结果超出 int64；NumericError(DivisionByZero) d == 0
/// @req ARC-05, ARC-05.AC1, ARC-05.AC2 @ex EX-NM-01, EX-NM-02
std::int64_t MulDiv(std::int64_t a, std::int64_t b, std::int64_t d, RoundingMode mode = RoundingMode::HalfAwayFromZero);

/// @brief 计算 a × b，结果超出 int64 时抛异常。@throws NumericError(Overflow) @req ARC-05.AC2
std::int64_t CheckedMul(std::int64_t a, std::int64_t b);

/// @brief 计算 a + b，结果超出 int64 时抛异常。@throws NumericError(Overflow) @req ARC-05.AC2
std::int64_t CheckedAdd(std::int64_t a, std::int64_t b);

/// @brief 计算 a − b，结果超出 int64 时抛异常。@throws NumericError(Overflow) @req ARC-05.AC2
std::int64_t CheckedSub(std::int64_t a, std::int64_t b);

/// @brief 计算 round(n ÷ d)（64 位），按 mode 取整。@throws NumericError(DivisionByZero) d == 0；
///        NumericError(Overflow) INT64_MIN ÷ −1
std::int64_t DivRound(std::int64_t n, std::int64_t d, RoundingMode mode);

}  // namespace ts::int128
