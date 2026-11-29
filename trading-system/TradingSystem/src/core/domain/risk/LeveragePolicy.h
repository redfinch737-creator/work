#pragma once
/// @file LeveragePolicy.h
/// @brief RSK-06：杠杆加仓首版不做，配置中无法开启（DV-07）。
///
/// 实现方式（三层保证）：
/// 1. TradingConfig 中**没有**任何杠杆相关字段（ConfigFields() 中不出现 "leverage"）；
/// 2. 配置解析遇到以 "leverage" 开头的键一律返回 ConfigForbiddenKey（整份配置加载失败，不是静默忽略，不论值是什么——06 Q-23）；
/// 3. 本头文件的编译期常量 kLeverageAvailable = false，供 P5+ 评审前的任何代码路径断言。
/// P5+ 评审时须定义：①"市场深度恐慌"的判定；②"优秀标的"的筛选规则；③ 杠杆上限与保证金安全垫；④ 杠杆仓位在 ABC 比例中的计法与还款规则。

#include <cstdint>
#include <string_view>

namespace ts::risk {

/// @brief 首版不提供杠杆功能。@req RSK-06, RSK-06.AC1
inline constexpr bool kLeverageAvailable = false;

/// @brief 判断配置键是否属于被禁止的杠杆配置（前缀 "leverage"，不区分大小写）。@req RSK-06.AC1
bool IsForbiddenLeverageKey(std::string_view key) noexcept;

}  // namespace ts::risk
