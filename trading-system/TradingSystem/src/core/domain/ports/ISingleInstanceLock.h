#pragma once
/// @file ISingleInstanceLock.h
/// @brief ISingleInstanceLock（ARC-08①（ARC-02 列表外新增：系统级互斥锁是 Windows API，须经接口隔离才能单测））。真实实现在 TradingInfra（P1a 起），Fake 在 tests/fakes/（P0）。

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "domain/common/Result.h"

namespace ts {

/// @brief 单实例锁（ARC-08①：系统级互斥锁）。
class ISingleInstanceLock {
 public:
  virtual ~ISingleInstanceLock() = default;
  /// @brief 尝试获取。@return true = 本进程是唯一实例；false = 已有实例运行
  virtual bool TryAcquire() = 0;
  virtual void Release() = 0;
};

}  // namespace ts
