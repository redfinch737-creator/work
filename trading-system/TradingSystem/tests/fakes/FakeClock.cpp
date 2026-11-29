#include "FakeClock.h"

#include <utility>

namespace ts::fakes {

FakeClock::FakeClock(TimestampUtc start) : now_(start) {}

TimestampUtc FakeClock::NowUtc() const { return now_; }

// 06 第二轮 Fake 约定 #9：= NowUtc() 的 epoch 毫秒数 × 10⁶（确定性）
std::int64_t FakeClock::MonotonicNanos() const { return now_.msSinceEpoch * 1'000'000; }

TimerId FakeClock::ScheduleAt(TimestampUtc due, TimerCallback callback) {
  const TimerId id = nextId_++;
  timers_.emplace(std::make_tuple(due, id), std::move(callback));
  return id;
}

bool FakeClock::Cancel(TimerId id) {
  for (auto it = timers_.begin(); it != timers_.end(); ++it) {
    if (std::get<1>(it->first) == id) {
      timers_.erase(it);
      return true;
    }
  }
  return false;
}

Status FakeClock::AdvanceTo(TimestampUtc t) {
  if (t < now_) return MakeError(ErrorCode::InvalidArgument, "FakeClock::AdvanceTo: time cannot go backwards");
  // 按 (due, 设定顺序) 触发 (Now, t] 内的定时器（以及早已到期的）；回调中新设、due ≤ t 的同次触发（约定：同时刻按登记顺序）
  while (!timers_.empty()) {
    auto it = timers_.begin();
    const TimestampUtc due = std::get<0>(it->first);
    if (due > t) break;
    const TimerId id = std::get<1>(it->first);
    TimerCallback cb = std::move(it->second);
    timers_.erase(it);
    if (due > now_) now_ = due;
    firedLog_.emplace_back(id, due);
    cb(id, due);
  }
  now_ = t;
  return OkStatus();
}

Status FakeClock::AdvanceBy(Duration d) { return AdvanceTo(now_ + d); }

std::size_t FakeClock::PendingTimers() const noexcept { return timers_.size(); }
std::uint64_t FakeClock::FiredCount() const noexcept { return firedLog_.size(); }
const std::vector<std::pair<TimerId, TimestampUtc>>& FakeClock::FiredLog() const noexcept { return firedLog_; }

}  // namespace ts::fakes
