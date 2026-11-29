#include "FakeStorage.h"

#include "domain/common/Stub.h"

namespace ts::fakes {

// P0 空实现
FakeStorage::FakeStorage(FaultRegistry* faults) : faults_(faults) {}
Status FakeStorage::PutMeta(std::string_view /*key*/, std::string_view /*value*/) { TS_NOT_IMPLEMENTED(); }
Result<std::optional<std::string>> FakeStorage::GetMeta(std::string_view /*key*/) { TS_NOT_IMPLEMENTED(); }
Status FakeStorage::SaveTargetVersion(const TargetVersion& /*version*/) { TS_NOT_IMPLEMENTED(); }
Result<std::vector<TargetVersion>> FakeStorage::LoadTargetVersions() { TS_NOT_IMPLEMENTED(); }
Status FakeStorage::SaveLedger(const Ledger& /*ledger*/) { TS_NOT_IMPLEMENTED(); }
Result<Ledger> FakeStorage::LoadLedger() { TS_NOT_IMPLEMENTED(); }
Status FakeStorage::CheckIntegrity() { TS_NOT_IMPLEMENTED(); }
void FakeStorage::SeedMeta(std::string /*key*/, std::string /*value*/) {}
std::size_t FakeStorage::WriteCount() const noexcept { return writes_; }

}  // namespace ts::fakes
