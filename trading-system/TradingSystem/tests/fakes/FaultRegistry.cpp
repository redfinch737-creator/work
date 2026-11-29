#include "FaultRegistry.h"

namespace ts::fakes {

// P0 空实现
void FaultRegistry::Enable(std::string_view /*name*/, FaultSpec /*spec*/) {}
void FaultRegistry::Disable(std::string_view /*name*/) {}
void FaultRegistry::Clear() {}
bool FaultRegistry::IsEnabled(std::string_view /*name*/) const { return false; }
std::optional<FaultSpec> FaultRegistry::Spec(std::string_view /*name*/) const { return std::nullopt; }
bool FaultRegistry::Hit(std::string_view /*name*/) { return false; }
int FaultRegistry::HitCount(std::string_view /*name*/) const { return 0; }

}  // namespace ts::fakes
