#pragma once
/// @file IJournal.h
/// @brief IJournal（ARC-02、LOG-03、RSK-13①）。真实实现在 TradingInfra（P1a 起），Fake 在 tests/fakes/（P0）。

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "domain/common/Result.h"

namespace ts {

/// @brief 日志文件（LOG-03）：顺序追加、每条带序号与 CRC32；订单类同步刷盘。
enum class JournalFlush : std::uint8_t {
  Sync,       ///< 订单类事件：发给券商前同步刷盘（FlushFileBuffers）
  Immediate,  ///< 成交与订单状态变化：收到后立即刷盘
  Batched,    ///< 行情与界面类：每 200 毫秒或每 100 条（§4.6）
};

class IJournal {
 public:
  virtual ~IJournal() = default;
  /// @return 分配的序号；失败：IoError（RSK-13①：写失败 → 立即进入 Kill Switch 只读，P3a）
  virtual Result<std::uint64_t> Append(std::string_view recordType, std::string_view payload, JournalFlush flush) = 0;
  virtual Status Flush() = 0;
};

}  // namespace ts
