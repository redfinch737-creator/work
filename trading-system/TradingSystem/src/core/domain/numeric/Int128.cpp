#include "domain/numeric/Int128.h"

namespace ts::int128 {

// P0 空实现：返回 0。实现阶段：GCC/Clang 用 __int128，MSVC 用 _mul128/_div128（ARC-05）。
std::int64_t MulDiv(std::int64_t /*a*/, std::int64_t /*b*/, std::int64_t /*d*/, RoundingMode /*mode*/) { return 0; }
std::int64_t CheckedMul(std::int64_t /*a*/, std::int64_t /*b*/) { return 0; }
std::int64_t CheckedAdd(std::int64_t /*a*/, std::int64_t /*b*/) { return 0; }
std::int64_t CheckedSub(std::int64_t /*a*/, std::int64_t /*b*/) { return 0; }
std::int64_t DivRound(std::int64_t /*n*/, std::int64_t /*d*/, RoundingMode /*mode*/) { return 0; }

}  // namespace ts::int128
