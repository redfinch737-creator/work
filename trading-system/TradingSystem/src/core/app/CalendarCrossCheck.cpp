#include "app/CalendarCrossCheck.h"

namespace ts::app {

CalendarCrossCheck::CalendarCrossCheck(const ITradingCalendar& calendar, INotifier& notifier, IAppEventSink& events, IClock& clock)
    : calendar_(calendar), notifier_(notifier), events_(events), clock_(clock) {}

std::vector<CalendarMismatch> CalendarCrossCheck::Run(const std::vector<ContractSessionHours>& contractHours) {
  auto mismatches = CompareWithContractHours(calendar_, contractHours);
  if (mismatches.empty()) return mismatches;
  // 06 Q-26：每次核对最多 1 条提醒，列出全部不一致的日期
  std::string body;
  for (const auto& m : mismatches) body += (body.empty() ? "" : "；") + m.description;
  AppEvent ev;
  ev.kind = AppEventKind::CalendarMismatch;
  ev.time = clock_.NowUtc();
  ev.summary = "交易日历与合约交易时段不一致（" + std::to_string(mismatches.size()) + " 天）：" + body;
  events_.Publish(ev);
  (void)notifier_.Notify(Notification{NotificationKind::CalendarMismatch, "交易日历不一致", ev.summary});
  return mismatches;
}

}  // namespace ts::app
