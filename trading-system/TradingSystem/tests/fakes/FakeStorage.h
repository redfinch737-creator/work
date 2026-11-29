#pragma once
/// @file FakeStorage.h
/// @brief Fake 存储（ARC-02、TST-09）：内存实现 IStorage；支持故障注入 fault::kStorageWriteFail / kStorageLocked / kStorageIntegrityFail。
///
/// 写失败时返回 IoError 且不改变内存内容；PutMeta / SaveTargetVersion / SaveLedger 都计入 WriteCount()。

#include <map>
#include <string>
#include <vector>

#include "FaultRegistry.h"
#include "domain/ports/IStorage.h"

namespace ts::fakes {

class FakeStorage final : public IStorage {
 public:
  explicit FakeStorage(FaultRegistry* faults = nullptr);

  Status PutMeta(std::string_view key, std::string_view value) override;
  Result<std::optional<std::string>> GetMeta(std::string_view key) override;
  Status SaveTargetVersion(const TargetVersion& version) override;
  Result<std::vector<TargetVersion>> LoadTargetVersions() override;
  Status SaveLedger(const Ledger& ledger) override;
  Result<Ledger> LoadLedger() override;
  Status CheckIntegrity() override;

  /// @brief 预置元数据（模拟上次运行留下的状态，如 ARC-08.AC3 的 "running" 标记）。
  void SeedMeta(std::string key, std::string value);
  [[nodiscard]] std::size_t WriteCount() const noexcept;

 private:
  FaultRegistry* faults_;
  std::map<std::string, std::string, std::less<>> meta_;
  std::vector<TargetVersion> targets_;
  Ledger ledger_;
  std::size_t writes_{0};
};

}  // namespace ts::fakes
