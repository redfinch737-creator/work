#include "FakeClock.h"

#include "domain/common/Stub.h"

namespace ts::fakes {

// P0 空实现：时间不前进、定时器不触发。
FakeClock::FakeClock(TimestampUtc start) : now_(start) {}
TimestampUtc FakeClock::NowUtc() const { return now_; }
std::int64_t FakeClock::MonotonicNanos() const { return 0; }
TimerId FakeClock::ScheduleAt(TimestampUtc /*due*/, TimerCallback /*callback*/) { return 0; }
bool FakeClock::Cancel(TimerId /*id*/) { return false; }
Status FakeClock::AdvanceTo(TimestampUtc /*t*/) { TS_NOT_IMPLEMENTED(); }
Status FakeClock::AdvanceBy(Duration /*d*/) { TS_NOT_IMPLEMENTED(); }
std::size_t FakeClock::PendingTimers() const noexcept { return timers_.size(); }
std::uint64_t FakeClock::FiredCount() const noexcept { return firedLog_.size(); }
const std::vector<std::pair<TimerId, TimestampUtc>>& FakeClock::FiredLog() const noexcept { return firedLog_; }

}  // namespace ts::fakes
