#include "FaultRegistry.h"

namespace ts::fakes {

void FaultRegistry::Enable(std::string_view name, FaultSpec spec) { enabled_[std::string(name)] = spec; }

void FaultRegistry::Disable(std::string_view name) {
  const auto it = enabled_.find(name);
  if (it != enabled_.end()) enabled_.erase(it);
}

void FaultRegistry::Clear() {
  enabled_.clear();
  hits_.clear();
}

bool FaultRegistry::IsEnabled(std::string_view name) const { return enabled_.find(name) != enabled_.end(); }

std::optional<FaultSpec> FaultRegistry::Spec(std::string_view name) const {
  const auto it = enabled_.find(name);
  if (it == enabled_.end()) return std::nullopt;
  return it->second;
}

bool FaultRegistry::Hit(std::string_view name) {
  const auto it = enabled_.find(name);
  if (it == enabled_.end() || it->second.remainingHits == 0) return false;
  if (it->second.remainingHits > 0) --it->second.remainingHits;  // < 0：一直注入（06 第二轮 Fake 约定补充）
  ++hits_[std::string(name)];
  return true;
}

int FaultRegistry::HitCount(std::string_view name) const {
  const auto it = hits_.find(name);
  return it == hits_.end() ? 0 : it->second;
}

}  // namespace ts::fakes
