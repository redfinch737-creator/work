#pragma once
/// @file EnumNames.h
/// @brief 测试辅助：遍历枚举底层类型的取值，收集 ToString 的结果（用于核对日志 / 账本中的英文名，以及越界值的 "?" 兜底）。

#include <cstdint>
#include <limits>
#include <map>
#include <string>
#include <string_view>
#include <type_traits>

namespace ts::testing {

/// @brief 对 [lo, hi] 内每个底层值调用 toString；返回 非 "?" 的 值 → 名称。
template <class E, class F>
std::map<long long, std::string> EnumNames(F toString, long long lo, long long hi) {
  std::map<long long, std::string> out;
  for (long long v = lo; v <= hi; ++v) {
    const std::string_view name = toString(static_cast<E>(static_cast<std::underlying_type_t<E>>(v)));
    if (name != "?") out.emplace(v, std::string(name));
  }
  return out;
}

/// @brief 底层类型全部取值（只用于 8 位底层类型）。
template <class E, class F>
std::map<long long, std::string> AllEnumNames(F toString) {
  using U = std::underlying_type_t<E>;
  static_assert(sizeof(U) == 1, "AllEnumNames 只用于 8 位底层类型；更宽的类型请用 EnumNames 指定范围");
  return EnumNames<E>(toString, std::numeric_limits<U>::min(), std::numeric_limits<U>::max());
}

}  // namespace ts::testing
