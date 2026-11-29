#pragma once
/// @file FakeClock.h
/// @brief Fake 时钟（ARC-02、ARC-03.AC2、NFR-08）：时间只在测试调用 AdvanceTo / AdvanceBy 时前进，**从不真实等待**。
///
/// 行为约定（实现须满足，Agent4 可据此写测试）：
/// - 构造时给定起始 UTC 时间；NowUtc() 返回当前虚拟时间；MonotonicNanos() = 虚拟时间换算的纳秒。
/// - ScheduleAt(due) 中 due ≤ Now 的定时器在下一次 AdvanceTo/AdvanceBy（含 AdvanceBy(0)）时触发。
/// - AdvanceTo(t)：按 (due, 设定顺序) 依次触发 (Now, t] 内的定时器；触发每个定时器前把 Now 设为其 due；
///   回调中新设的、due 仍 ≤ t 的定时器在同一次 AdvanceTo 内触发；结束时 Now = t。
/// - 统计：FiredCount() 累计触发次数；FiredLog() 记录 (TimerId, due) 便于断言"不丢不重"（ARC-03.AC2）。

#include <cstdint>
#include <map>
#include <tuple>
#include <utility>
#include <vector>

#include "domain/ports/IClock.h"

namespace ts::fakes {

class FakeClock final : public ISettableClock {
 public:
  explicit FakeClock(TimestampUtc start);

  [[nodiscard]] TimestampUtc NowUtc() const override;
  [[nodiscard]] std::int64_t MonotonicNanos() const override;
  TimerId ScheduleAt(TimestampUtc due, TimerCallback callback) override;
  bool Cancel(TimerId id) override;
  Status AdvanceTo(TimestampUtc t) override;

  /// @brief AdvanceTo(Now + d)。
  Status AdvanceBy(Duration d);

  [[nodiscard]] std::size_t PendingTimers() const noexcept;
  [[nodiscard]] std::uint64_t FiredCount() const noexcept;
  [[nodiscard]] const std::vector<std::pair<TimerId, TimestampUtc>>& FiredLog() const noexcept;

 private:
  TimestampUtc now_;
  TimerId nextId_{1};
  std::map<std::tuple<TimestampUtc, TimerId>, TimerCallback> timers_;
  std::vector<std::pair<TimerId, TimestampUtc>> firedLog_;
};

}  // namespace ts::fakes
