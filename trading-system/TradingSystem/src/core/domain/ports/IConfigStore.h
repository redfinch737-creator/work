#pragma once
/// @file IConfigStore.h
/// @brief IConfigStore（ARC-02、ARC-07②、ACC-08）。真实实现在 TradingInfra（P1a 起），Fake 在 tests/fakes/（P0）。

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "domain/common/Result.h"

namespace ts {

/// @brief 配置存储（ARC-07②、ACC-08）。只负责读写原始文本与完整性校验；解析与迁移在 ConfigCodec。
struct StoredConfig {
  std::string text;
  bool integrityVerified{false};  ///< ACC-08：DPAPI 密钥计算的校验值是否通过（P1a 真实实现；Fake 可设定）
};

class IConfigStore {
 public:
  virtual ~IConfigStore() = default;
  /// @return 失败：NotFound（无配置文件）、IoError
  virtual Result<StoredConfig> Load() = 0;
  /// @brief 保存并重新签名（ACC-08②）。@return 失败：IoError
  virtual Status Save(std::string_view text) = 0;
};

}  // namespace ts
