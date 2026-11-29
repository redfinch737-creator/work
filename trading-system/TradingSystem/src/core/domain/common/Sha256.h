#pragma once
/// @file Sha256.h
/// @brief 标准库实现的 SHA-256。用于 NFR-04（规范化账本导出的摘要）、ARC-04.AC1、TST-07（数据集校验）。
///
/// TradingCore 只用标准库（ARC-01），因此自带实现。

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

namespace ts {

/// @brief 计算字节串的 SHA-256。
/// @param bytes 任意字节（按原样，不做换行转换）
/// @return 32 字节摘要。P0 空实现返回全 0。
/// @req NFR-04.AC1, ARC-04.AC1, TST-07
std::array<std::uint8_t, 32> Sha256(std::string_view bytes);

/// @brief 计算 SHA-256 并输出 64 个小写十六进制字符。
/// @return 例如 Sha256Hex("abc") = "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"。
///         P0 空实现返回空字符串。
std::string Sha256Hex(std::string_view bytes);

}  // namespace ts
