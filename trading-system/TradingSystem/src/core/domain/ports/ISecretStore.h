#pragma once
/// @file ISecretStore.h
/// @brief ISecretStore（ARC-02、ACC-04）。真实实现在 TradingInfra（P1a 起），Fake 在 tests/fakes/（P0）。

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "domain/common/Result.h"

namespace ts {

/// @brief 敏感配置存储（ACC-04：账户号、NAS 凭据、Flex 令牌；Windows DPAPI 当前用户范围）。
class ISecretStore {
 public:
  virtual ~ISecretStore() = default;
  virtual Status Put(std::string_view name, std::string_view secret) = 0;
  /// @return 失败：NotFound；PreconditionFailed（别的电脑 / 别的 Windows 用户下无法解密 → 提示重新输入，ACC-04.AC2）
  virtual Result<std::string> Get(std::string_view name) = 0;
};

}  // namespace ts
