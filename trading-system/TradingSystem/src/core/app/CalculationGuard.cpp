#include "app/CalculationGuard.h"

#include <string>

#include "domain/common/NumericError.h"

namespace ts::app {

CalculationGuard::CalculationGuard(IClock& clock, IAppEventSink& events, INotifier& notifier, AutoTradingController& autoTrading)
    : clock_(clock), events_(events), notifier_(notifier), autoTrading_(autoTrading) {}

Status CalculationGuard::Run(std::string_view context, const std::function<Status()>& computation) {
  try {
    return computation();
  } catch (const NumericError& e) {
    // ARC-05 / RSK-13⑥：本次计算整体作废（不截断后继续）→ "计算错误"事件 + 通知 + 自动交易暂停（只能手动解除，06 Q-32）
    const std::string what = std::string(context) + ": " + e.what();
    AppEvent ev;
    ev.kind = AppEventKind::CalculationError;
    ev.time = clock_.NowUtc();
    ev.summary = "计算错误，本次计算已作废：" + what;
    events_.Publish(ev);
    (void)notifier_.Notify(Notification{NotificationKind::CalculationError, "计算错误", "定点运算溢出或除零，自动交易已暂停"});  // 通知失败不影响处理
    autoTrading_.Pause(PauseReason::CalculationError, what);
    return MakeError(ErrorCode::CalculationAborted, "CALCULATION_ABORTED: " + what);
  }
}

}  // namespace ts::app
