#pragma once
/// @file Rounding.h
/// @brief 取整方式（ARC-05）。
///
/// 全工程默认 HalfAwayFromZero（"四舍五入、0.5 远离零"）。
/// 唯一业务例外：PF-10④ 买入股数 Floor（向下取整）、卖出股数 Ceil（向上取整）。
/// 其他取整方式只能在有需求依据时使用，并在调用处注释需求编号。

namespace ts {

enum class RoundingMode {
  HalfAwayFromZero,  ///< 默认：0.00005 → 0.0001；−0.00005 → −0.0001（ARC-05.AC1、EX-NM-02）
  Floor,             ///< 向负无穷（PF-10④ 买入）
  Ceil,              ///< 向正无穷（PF-10④ 卖出）
  TowardZero,        ///< 截断（只用于"取整数股部分"这类明确语义，§4.1 小数股）
};

}  // namespace ts
