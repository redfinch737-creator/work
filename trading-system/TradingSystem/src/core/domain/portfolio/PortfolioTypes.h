#pragma once
/// @file PortfolioTypes.h
/// @brief 组合的基础类型：类别 A/B/C、层 Core/Swing/Intraday、类内成员（含显式 CASH）、按类别的三元组。
///
/// 术语见规格书 §1：A = ETF；B = 弹性个股；C = 固定收益 + 现金。每只持仓必须且只能属于一个类别。
/// CASH 是 C 类的一个显式成员，代表"自由现金"。

#include <array>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "domain/instrument/Instrument.h"

namespace ts {

/// @brief 资产类别。数值即数组下标，也是 PF-04 最大余数法同余数时的优先顺序（A → B → C）。
enum class AssetClass : std::uint8_t { A = 0, B = 1, C = 2 };

inline constexpr std::array<AssetClass, 3> kAllClasses{AssetClass::A, AssetClass::B, AssetClass::C};

/// @brief "A" / "B" / "C"
std::string_view ToString(AssetClass c) noexcept;

/// @brief 持股的三层（§1、§4.1）。
enum class Layer : std::uint8_t {
  Core = 0,      ///< 底仓：只由再平衡、清仓、止损、手动归层、PF-02 授权策略改变
  Swing = 1,     ///< 波段仓：短/中/长线策略；有 Swing 层现金
  Intraday = 2,  ///< 日内仓：AS-01 未确认前锁定为 0；有 Intraday 层现金
};

std::string_view ToString(Layer l) noexcept;

/// @brief 按类别存放的三元组（A、B、C）。
template <class T>
struct PerClass {
  std::array<T, 3> values{};

  constexpr T& operator[](AssetClass c) noexcept { return values[static_cast<std::size_t>(c)]; }
  constexpr const T& operator[](AssetClass c) const noexcept { return values[static_cast<std::size_t>(c)]; }
  friend constexpr bool operator==(const PerClass&, const PerClass&) = default;
};

/// @brief 类内成员：一个标的，或 C 类的 CASH。
struct ClassMember {
  enum class Kind : std::uint8_t { Instrument = 0, Cash = 1 };
  Kind kind{Kind::Instrument};
  InstrumentId instrument{};  ///< kind == Cash 时为 {0}

  static constexpr ClassMember Of(InstrumentId id) noexcept { return ClassMember{Kind::Instrument, id}; }
  static constexpr ClassMember Cash() noexcept { return ClassMember{Kind::Cash, InstrumentId{0}}; }
  [[nodiscard]] constexpr bool IsCash() const noexcept { return kind == Kind::Cash; }

  friend constexpr auto operator<=>(const ClassMember&, const ClassMember&) noexcept = default;
  friend constexpr bool operator==(const ClassMember&, const ClassMember&) noexcept = default;
};

/// @brief 买卖方向。
enum class Side : std::uint8_t { Buy = 0, Sell = 1 };

std::string_view ToString(Side s) noexcept;

}  // namespace ts
