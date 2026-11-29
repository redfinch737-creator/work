#pragma once
/// @file Int128.h
/// @brief 128 位中间结果的乘除运算（ARC-05）。
///
/// 规格书 ARC-05（v1.2.4，07 §1.10）：乘除的中间结果用 128 位运算——GCC / Clang 用 `__int128`；MSVC 用纯 C++ 可移植 128 位实现
/// （Int128Portable.h，符号 + 128 位绝对值），结果须与 `__int128` 逐值一致并有比对测试（Unit_ARC_05.T95/T96）；
/// 以后可在同一接口下换成编译器内建函数，语义不变。MSVC 上的正确性以 Windows 跑全部测试为准（07 §4.2 W1）。
/// 本头文件只声明可移植接口，不暴露编译器专有类型。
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

/// @brief 计算 round((a × b + c × d) ÷ divisor)：两个乘积与和都用 128 位精确计算，只在最后取整一次
///        （加权平均锚点 / 入场价，06 Q-08、Q-09 "一次计算"）。
/// @throws NumericError(Overflow) 结果超出 int64；NumericError(DivisionByZero) divisor == 0
std::int64_t MulAddDiv(std::int64_t a, std::int64_t b, std::int64_t c, std::int64_t d, std::int64_t divisor,
                       RoundingMode mode = RoundingMode::HalfAwayFromZero);

/// @brief 精确比较 a × b 与 c × d（128 位，不溢出）。@return 负数 / 0 / 正数 分别表示 < / = / >
///        用于"不先算比值再比较"的阈值判定（06 Q-10、C-01）。
int CompareProducts(std::int64_t a, std::int64_t b, std::int64_t c, std::int64_t d) noexcept;

/// @brief 计算 round(n ÷ d)（64 位），按 mode 取整。@throws NumericError(DivisionByZero) d == 0；
///        NumericError(Overflow) INT64_MIN ÷ −1
std::int64_t DivRound(std::int64_t n, std::int64_t d, RoundingMode mode);

}  // namespace ts::int128
