#pragma once
/// @file CalculationGuard.h
/// @brief ARC-05 溢出处理的唯一入口：捕获 NumericError，作废本次计算、发"计算错误"事件、暂停自动交易。
///
/// 规则（ARC-05、RSK-13⑥）：溢出时抛出领域异常：本次计算整体作废，产生"计算错误"事件，自动交易暂停，**不得截断后继续**。
/// 所有可能做定点运算的应用层入口（触发评估、计划计算、成交记账……）都必须经过 Run 执行。

#include <functional>
#include <string_view>

#include "app/AppEvents.h"
#include "app/AutoTradingController.h"
#include "domain/common/Result.h"
#include "domain/ports/IClock.h"
#include "domain/ports/INotifier.h"

namespace ts::app {

/// @req ARC-05, ARC-05.AC2, RSK-13⑥ @ex EX-NM-01
class CalculationGuard {
 public:
  CalculationGuard(IClock& clock, IAppEventSink& events, INotifier& notifier, AutoTradingController& autoTrading);

  /// @brief 执行一次计算。
  /// @param context 计算名称（写入事件与日志，如 "RebalancePlanner::Compute"）
  /// @param computation 计算本体；返回其自身的 Status
  /// @return computation 的结果；若抛出 NumericError：返回 CalculationAborted，并已发布 AppEventKind::CalculationError、
  ///         发送 NotificationKind::CalculationError、调用 autoTrading.Pause(CalculationError)。其他异常不捕获（属于程序缺陷）。
  Status Run(std::string_view context, const std::function<Status()>& computation);

 private:
  IClock& clock_;
  IAppEventSink& events_;
  INotifier& notifier_;
  AutoTradingController& autoTrading_;
};

}  // namespace ts::app
