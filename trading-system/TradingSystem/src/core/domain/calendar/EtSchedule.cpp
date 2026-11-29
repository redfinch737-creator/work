#include "domain/calendar/EtSchedule.h"

#include <utility>

namespace ts {

Result<TimestampUtc> NextEtOccurrence(EtTimeOfDay tod, TimestampUtc after, bool tradingDaysOnly, const ITradingCalendar* calendar) {
  if (tradingDaysOnly && calendar == nullptr) {
    return MakeError(ErrorCode::InvalidArgument, "NextEtOccurrence: tradingDaysOnly requires a calendar");
  }
  // 从 after 所在的美东日期起逐日找第一个"严格晚于 after"的时刻（§4.5 j：按美东本地时间计算后转 UTC）。
  // 候选时刻最多比 after 晚 1 天 + 若干休市日，因此循环有界（日历覆盖范围外由 CalendarOutOfRange 结束）。
  for (CivilDate d = eastern::FromUtc(after).date;; d = CivilDate{std::chrono::sys_days(d) + std::chrono::days{1}}) {
    if (tradingDaysOnly) {
      const auto open = calendar->IsTradingDay(d);
      if (!open) return open.error();
      if (!open.value()) continue;
    }
    const auto t = eastern::ToUtc(d, tod);
    if (!t || t.value() > after) return t;
  }
}

EtDailyTimer::EtDailyTimer(IClock& clock, const ITradingCalendar* calendar, EtTimeOfDay tod, bool tradingDaysOnly, Callback cb)
    : clock_(clock), calendar_(calendar), tod_(tod), tradingDaysOnly_(tradingDaysOnly), cb_(std::move(cb)) {}

EtDailyTimer::~EtDailyTimer() { Stop(); }

Status EtDailyTimer::Start() {
  Stop();
  const auto next = NextEtOccurrence(tod_, clock_.NowUtc(), tradingDaysOnly_, calendar_);
  if (!next) return next.error();
  next_ = next.value();
  timer_ = clock_.ScheduleAt(next.value(), [this](TimerId /*id*/, TimestampUtc due) {
    timer_.reset();
    next_.reset();
    // 每次触发后重新按"下一个美东日期 + 时刻"换算 UTC（ARC-03.AC2：跨夏令时不丢不重）。
    // 先设好下一次，再回调：回调中调用 Stop() 能取消下一次。重新计算失败（如超出日历范围）时定时器停止。
    (void)Start();
    cb_(due, eastern::FromUtc(due).date);
  });
  return OkStatus();
}

void EtDailyTimer::Stop() {
  if (timer_) (void)clock_.Cancel(*timer_);
  timer_.reset();
  next_.reset();
}

std::optional<TimestampUtc> EtDailyTimer::NextFireUtc() const { return next_; }

}  // namespace ts
