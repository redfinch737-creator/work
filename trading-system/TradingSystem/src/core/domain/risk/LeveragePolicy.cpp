#include "domain/risk/LeveragePolicy.h"

namespace ts::risk {

bool IsForbiddenLeverageKey(std::string_view /*key*/) noexcept { return false; }  // P0 空实现

}  // namespace ts::risk
