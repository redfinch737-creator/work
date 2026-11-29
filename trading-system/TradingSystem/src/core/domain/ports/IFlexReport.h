#pragma once
/// @file IFlexReport.h
/// @brief IFlexReport（ARC-02、DAT-14）。真实实现在 TradingInfra（P1a 起），Fake 在 tests/fakes/（P0）。

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "domain/common/Result.h"

namespace ts {

/// @brief Flex 报表下载（DAT-14，AS-15）。
class IFlexReport {
 public:
  virtual ~IFlexReport() = default;
  /// @param queryId Flex 查询编号；令牌由实现从 ISecretStore 读取
  /// @return 报表原文（XML/CSV，RT-05 实测后定解析）；失败：IoError、NotFound、PreconditionFailed（令牌无效）
  virtual Result<std::string> Download(std::string_view queryId) = 0;
};

}  // namespace ts
