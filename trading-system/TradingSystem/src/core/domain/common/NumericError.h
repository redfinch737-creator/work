#pragma once
/// @file NumericError.h
/// @brief ARC-05 规定的"领域异常"：定点运算溢出或除零时抛出。
///
/// 这是全工程**唯一**会被业务代码抛出的异常类型（其余失败一律用 Result，见 Result.h）。
/// 规则（ARC-05、RSK-13⑥）：
/// - 溢出时本次计算整体作废，**不得截断后继续**；
/// - 由 app::CalculationGuard 在计算入口捕获，产生"计算错误"事件，自动交易进入暂停（ARC-05.AC2、EX-NM-01）。
/// - 领域函数不得自行 catch 后吞掉此异常。

#include <stdexcept>
#include <string>

namespace ts {

/// @brief 定点运算失败的类别。
enum class NumericErrorKind {
  Overflow,        ///< 结果或中间结果超出 int64（128 位中间结果仍放不下最终值）
  DivisionByZero,  ///< 除数为 0
};

/// @brief 定点运算异常。@req ARC-05, ARC-05.AC2, RSK-13⑥ @ex EX-NM-01
class NumericError : public std::runtime_error {
 public:
  NumericError(NumericErrorKind kind, const std::string& what) : std::runtime_error(what), kind_(kind) {}
  [[nodiscard]] NumericErrorKind kind() const noexcept { return kind_; }

 private:
  NumericErrorKind kind_;
};

}  // namespace ts
