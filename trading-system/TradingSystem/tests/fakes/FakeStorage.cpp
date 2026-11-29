#include "FakeStorage.h"

#include <algorithm>
#include <utility>

namespace ts::fakes {

FakeStorage::FakeStorage(FaultRegistry* faults) : faults_(faults) {}

namespace {
// 写入故障：kStorageWriteFail（RSK-13②）或 kStorageLocked（EX-ST-02，P0 无专用错误码 → IoError，06 Fake 约定 #8）
bool WriteFault(FaultRegistry* faults) {
  return faults != nullptr && (faults->Hit(fault::kStorageWriteFail) || faults->Hit(fault::kStorageLocked));
}
Error WriteError() { return MakeError(ErrorCode::IoError, "FakeStorage: injected write failure"); }
}  // namespace

Status FakeStorage::PutMeta(std::string_view key, std::string_view value) {
  if (WriteFault(faults_)) return WriteError();
  meta_[std::string(key)] = std::string(value);
  ++writes_;
  return OkStatus();
}

Result<std::optional<std::string>> FakeStorage::GetMeta(std::string_view key) {
  const auto it = meta_.find(key);
  if (it == meta_.end()) return std::optional<std::string>{};
  return std::optional<std::string>{it->second};
}

Status FakeStorage::SaveTargetVersion(const TargetVersion& version) {
  if (WriteFault(faults_)) return WriteError();
  for (const auto& v : targets_) {
    if (v.version == version.version) return MakeError(ErrorCode::AlreadyExists, "FakeStorage: target version exists");
  }
  targets_.push_back(version);
  std::sort(targets_.begin(), targets_.end(), [](const TargetVersion& a, const TargetVersion& b) { return a.version < b.version; });
  ++writes_;
  return OkStatus();
}

Result<std::vector<TargetVersion>> FakeStorage::LoadTargetVersions() { return targets_; }

Status FakeStorage::SaveLedger(const Ledger& ledger) {
  if (WriteFault(faults_)) return WriteError();
  ledger_ = ledger;
  ++writes_;
  return OkStatus();
}

Result<Ledger> FakeStorage::LoadLedger() { return ledger_; }

Status FakeStorage::CheckIntegrity() {
  if (faults_ != nullptr && faults_->Hit(fault::kStorageIntegrityFail)) {
    return MakeError(ErrorCode::IoError, "FakeStorage: injected integrity failure");
  }
  return OkStatus();
}

void FakeStorage::SeedMeta(std::string key, std::string value) { meta_[std::move(key)] = std::move(value); }
std::size_t FakeStorage::WriteCount() const noexcept { return writes_; }

}  // namespace ts::fakes
