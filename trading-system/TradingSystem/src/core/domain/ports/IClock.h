#pragma once
/// @file IClock.h
/// @brief 时钟接口（ARC-02、ARC-03、NFR-08）。
///
/// 规则：
/// - 业务代码**只能**通过 IClock 取时间、设定时器（ARC-03）；禁止直接调用 std::chrono::system_clock::now、
///   sleep_for 等（NFR-08.AC1 由 scripts/static_checks.py no-sleep 检查）。
/// - 定时器回调在业务线程执行（ARC-04②）：真实实现把到期事件以 EventCategory::Timer 投递到业务队列；
///   Fake 实现在 AdvanceTo 中按到期时间顺序同步调用。
/// - 同一到期时刻的多个定时器按 ScheduleAt 调用顺序触发。
///
/// 实现：真实 = TradingInfra（P1a）；Fake = tests/fakes/FakeClock.h；回放 = ISettableClock 实现。

#include <cstdint>
#include <functional>

#include "domain/time/Time.h"

namespace ts {

using TimerId = std::uint64_t;
using TimerCallback = std::function<void(TimerId id, TimestampUtc due)>;

class IClock {
 public:
  virtual ~IClock() = default;

  /// @brief 当前 UTC 时间。@req ARC-03
  [[nodiscard]] virtual TimestampUtc NowUtc() const = 0;

  /// @brief 单调时钟（只用于性能计时，NFR-08；不得用于业务规则）。单位纳秒，起点任意。
  [[nodiscard]] virtual std::int64_t MonotonicNanos() const = 0;

  /// @brief 在 UTC 时刻 due 触发一次回调。due 不晚于当前时间时，在下一次调度机会立即触发（不同步调用）。
  /// @return 定时器编号（> 0，单调递增）
  /// @req ARC-03.AC2, NFR-08
  virtual TimerId ScheduleAt(TimestampUtc due, TimerCallback callback) = 0;

  /// @brief 取消尚未触发的定时器。@return true = 已取消；false = 不存在或已触发
  virtual bool Cancel(TimerId id) = 0;
};

/// @brief 可被推进的时钟：回放引擎（ARC-04、NFR-04）与 Fake 时钟使用。
class ISettableClock : public IClock {
 public:
  /// @brief 把时间推进到 t（t 必须不早于当前时间），依次触发 (当前, t] 内到期的定时器（含回调中新设、且仍在区间内的定时器）。
  /// @return 失败：InvalidArgument（t 早于当前时间）
  virtual Status AdvanceTo(TimestampUtc t) = 0;
};

}  // namespace ts
