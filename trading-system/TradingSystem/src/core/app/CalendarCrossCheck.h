#pragma once
/// @file CalendarCrossCheck.h
/// @brief 启动时"内置日历 vs IBKR 合约明细交易时段"核对（ARC-03：不一致发提醒；ARC-03.AC3：产生 1 条提醒）。
///
/// 一次核对发现多天不一致时只发 **1 条**提醒（列出全部日期）（06 Q-26）；全部一致时 0 条。

#include <vector>

#include "app/AppEvents.h"
#include "domain/calendar/TradingCalendar.h"
#include "domain/ports/IClock.h"
#include "domain/ports/INotifier.h"

namespace ts::app {

/// @req ARC-03, ARC-03.AC3
class CalendarCrossCheck {
 public:
  CalendarCrossCheck(const ITradingCalendar& calendar, INotifier& notifier, IAppEventSink& events, IClock& clock);

  /// @brief 执行核对。@return 不一致列表；非空时已发布 1 条 CalendarMismatch 事件并发送 1 条通知
  std::vector<CalendarMismatch> Run(const std::vector<ContractSessionHours>& contractHours);

 private:
  const ITradingCalendar& calendar_;
  INotifier& notifier_;
  IAppEventSink& events_;
  IClock& clock_;
};

}  // namespace ts::app
