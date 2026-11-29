#include "domain/portfolio/PortfolioTypes.h"

namespace ts {

std::string_view ToString(AssetClass c) noexcept {
  switch (c) {
    case AssetClass::A: return "A";
    case AssetClass::B: return "B";
    case AssetClass::C: return "C";
  }
  return "?";
}

std::string_view ToString(Layer l) noexcept {
  switch (l) {
    case Layer::Core: return "Core";
    case Layer::Swing: return "Swing";
    case Layer::Intraday: return "Intraday";
  }
  return "?";
}

std::string_view ToString(Side s) noexcept { return s == Side::Buy ? "BUY" : "SELL"; }

}  // namespace ts
