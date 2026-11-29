#pragma once
/// @file Result.h
/// @brief 全工程统一的错误返回方式：Result<T>（类似 C++23 std::expected，自带实现以兼容 MSVC /std:c++20）。
///
/// 统一约定（Agent4 写测试时据此断言）：
/// 1. 可预期的失败一律返回 Result（失败时带 ErrorCode + 说明文字），**不抛异常**。
/// 2. 唯一例外：ARC-05 规定定点数溢出 / 除零"抛出领域异常"，见 NumericError.h；
///    异常在应用层边界由 app::CalculationGuard 捕获并转换为 ErrorCode::CalculationAborted、
///    "计算错误"事件与自动交易暂停。
/// 3. 明确推迟到后续阶段的接口返回 ErrorCode::NotImplemented（注释写明阶段；P0 中只有 DAT-12 的 ReduceBudget，P1b）。
/// 4. Result 标注 [[nodiscard]]，忽略返回值会产生编译警告（工程默认警告即错误）。
///
/// 用法：
/// @code
///   ts::Result<int> r = Parse(...);
///   if (!r) { LOG(r.error().message); return r.error(); }
///   int v = r.value();
/// @endcode

#include <string>
#include <type_traits>
#include <utility>
#include <variant>

#include "domain/common/ErrorCode.h"

namespace ts {

/// @brief 一次失败的描述。
struct Error {
  ErrorCode code{ErrorCode::NotImplemented};
  std::string message;  ///< 给人看的说明（中文或英文均可）；测试只应断言 code，不应断言 message 全文

  friend bool operator==(const Error& a, const Error& b) noexcept { return a.code == b.code; }
};

/// @brief 构造 Error 的便捷函数。
inline Error MakeError(ErrorCode code, std::string message = {}) { return Error{code, std::move(message)}; }

/// @brief 推迟到后续阶段的接口统一返回的错误。@param where 函数名与阶段，便于定位。
inline Error NotImplementedError(std::string_view where) {
  return Error{ErrorCode::NotImplemented, std::string("not implemented: ") + std::string(where)};
}

/// @brief 成功时持有 T，失败时持有 Error。
template <class T>
class [[nodiscard]] Result {
  static_assert(!std::is_same_v<T, Error>, "Result<Error> is not allowed");
  static_assert(!std::is_reference_v<T>, "Result<T&> is not allowed");

 public:
  using value_type = T;

  Result(T value) : storage_(std::in_place_index<0>, std::move(value)) {}          // NOLINT(google-explicit-constructor)
  Result(Error error) : storage_(std::in_place_index<1>, std::move(error)) {}      // NOLINT(google-explicit-constructor)

  [[nodiscard]] bool ok() const noexcept { return storage_.index() == 0; }
  explicit operator bool() const noexcept { return ok(); }

  /// @pre ok()
  [[nodiscard]] const T& value() const& { return std::get<0>(storage_); }
  [[nodiscard]] T& value() & { return std::get<0>(storage_); }
  [[nodiscard]] T&& value() && { return std::get<0>(std::move(storage_)); }

  /// @pre !ok()
  [[nodiscard]] const Error& error() const& { return std::get<1>(storage_); }

  /// @brief 失败时的错误码；成功时返回 ErrorCode{0}（不对应任何有效错误码）。
  [[nodiscard]] ErrorCode code() const noexcept {
    return ok() ? ErrorCode{0} : std::get<1>(storage_).code;
  }

  [[nodiscard]] T value_or(T fallback) const& { return ok() ? value() : std::move(fallback); }

 private:
  std::variant<T, Error> storage_;
};

/// @brief 无返回值的 Result。用 Status 作为别名。
template <>
class [[nodiscard]] Result<void> {
 public:
  Result() = default;
  Result(Error error) : error_(std::move(error)), ok_(false) {}  // NOLINT(google-explicit-constructor)

  [[nodiscard]] bool ok() const noexcept { return ok_; }
  explicit operator bool() const noexcept { return ok_; }
  /// @pre !ok()
  [[nodiscard]] const Error& error() const& { return error_; }
  [[nodiscard]] ErrorCode code() const noexcept { return ok_ ? ErrorCode{0} : error_.code; }

 private:
  Error error_{};
  bool ok_{true};
};

using Status = Result<void>;

/// @brief 成功的 Status。
inline Status OkStatus() { return Status{}; }

}  // namespace ts
