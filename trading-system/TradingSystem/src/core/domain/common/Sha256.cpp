#include "domain/common/Sha256.h"

namespace ts {

// P0 空实现：返回全 0 / 空串。实现阶段替换（NFR-04、TST-07）。
std::array<std::uint8_t, 32> Sha256(std::string_view /*bytes*/) { return {}; }
std::string Sha256Hex(std::string_view /*bytes*/) { return {}; }

}  // namespace ts
