#pragma once
/// @file BuildInfo.h
/// @brief 构建信息：规格书版本、编译开关。供冒烟测试、日志与追溯报告（§9 第 4 条"构建号"）使用。
///
/// 本文件中的函数是工具函数（非业务逻辑），P0 已实现。

#include <string_view>

namespace ts {

/// @brief 本代码对应的需求规格书版本。@return "1.2.4"（v1.2.4，07 §5；06 C-07：规格书每升一次版本号，同步本函数、本注释与 Unit_TST_02.T01）
std::string_view SpecVersion() noexcept;

/// @brief 工程版本号（CMake project VERSION）。
std::string_view ProjectVersion() noexcept;

/// @brief CON-08 编译开关：是否编译进下单 / 改单 / 撤单能力。
/// @return P0–P2 构建必须为 false（CMake 选项 TS_ORDER_ENTRY_ENABLED=OFF）。
/// @req CON-08, CON-08.AC1
bool OrderEntryCompiledIn() noexcept;

}  // namespace ts
