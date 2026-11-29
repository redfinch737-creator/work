#pragma once
/// @file INotifier.h
/// @brief 场外通知接口（ARC-02、EVT-07）。
///
/// 首版渠道 = Windows 系统通知 + 声音（AS-14）。通知内容**不含账户号与金额明细**（EVT-07②）。
/// 真实实现：TradingInfra（P3b）；Fake：tests/fakes/FakeNotifier.h（记录每条通知）。

#include <string>

#include "domain/common/Result.h"

namespace ts {

/// @brief 通知类别（EVT-07 列出的各类 + P0 用到的启动类提醒）。
enum class NotificationKind : std::uint8_t {
  NewEvent,
  RiskRejection,
  KillSwitch,
  DisconnectedOver5Min,
  ManualLoginMaybeRequired,
  PortfolioDrawdown,
  DataNotUpToDate,
  // P0 起使用：
  InstanceAlreadyRunning,   ///< ARC-08①
  AbnormalExitDetected,     ///< ARC-08④ / CON-01③
  AccountModeMismatch,      ///< CON-04
  CalendarMismatch,         ///< ARC-03.AC3
  CalculationError,         ///< ARC-05.AC2
};

struct Notification {
  NotificationKind kind{NotificationKind::NewEvent};
  std::string title;
  std::string body;  ///< 不得含账户号与金额（EVT-07②；P3b 起由测试检查）
};

class INotifier {
 public:
  virtual ~INotifier() = default;
  /// @return 失败：IoError（通知发送失败不影响交易，只记日志）
  virtual Status Notify(const Notification& notification) = 0;
};

}  // namespace ts
