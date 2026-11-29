#include "domain/risk/LeveragePolicy.h"

#include <cctype>

namespace ts::risk {

bool IsForbiddenLeverageKey(std::string_view key) noexcept {
  constexpr std::string_view kPrefix = "leverage";
  if (key.size() < kPrefix.size()) return false;
  for (std::size_t i = 0; i < kPrefix.size(); ++i) {
    if (std::tolower(static_cast<unsigned char>(key[i])) != kPrefix[i]) return false;
  }
  return true;  // 06 Q-23：任何以 leverage 开头的键（不区分大小写，不论值）一律禁止
}

}  // namespace ts::risk
