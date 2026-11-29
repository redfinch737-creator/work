#pragma once
/// @file AppEvents.h
/// @brief 应用层对外发布的事件 / 提醒（P0 用于测试断言；P3b 的事件驱动窗口 EVT 在此基础上扩展）。
///
/// P0 范围内需要"产生事件"的地方：ARC-05.AC2（计算错误事件）、PF-06/PF-20（再平衡事件草稿与"已抑制"日志）、
/// ARC-03.AC3（日历不一致提醒）、CON-04（模式错配提示）、ARC-08（实例冲突、非正常退出提醒）。

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "domain/portfolio/PortfolioTypes.h"
#include "domain/rebalance/RebalancePlan.h"
#include "domain/rebalance/TriggerSuppressor.h"
#include "domain/rebalance/Triggers.h"
#include "domain/time/Time.h"

namespace ts::app {

enum class AppEventKind : std::uint8_t {
  CalculationError,       ///< ARC-05.AC2：计算因溢出作废
  RebalanceProposal,      ///< PF-06 + PF-10：再平衡事件草稿（P3b 起成为可确认事件）
  TriggerSuppressedLog,   ///< PF-20：被抑制的触发（规则 8 必须记"已抑制"；其他规则也记日志，便于测试）
  EmptyPlanBaselineReset, ///< PF-20 规则 4：计划为空，只写日志并重置基准
  NetLiqDeviationAlert,   ///< PF-08⑤：偏差超限，不生成计划并告警
  ClassUnreachable,       ///< PF-10③：该类因 Swing/Intraday 过大无法达标，暂停该类触发器
  CalendarMismatch,       ///< ARC-03.AC3
  AccountModeMismatch,    ///< CON-04①②
  InstanceAlreadyRunning, ///< ARC-08①
  AbnormalExitDetected,   ///< ARC-08④ / CON-01③
};

std::string_view ToString(AppEventKind k) noexcept;

struct AppEvent {
  AppEventKind kind{AppEventKind::CalculationError};
  TimestampUtc time{};
  std::string summary;
  std::vector<TriggerHit> hits;                    ///< RebalanceProposal / TriggerSuppressedLog：触发原因（EVT-08① 合并后全部列出）
  std::optional<SuppressionDecision> suppression;  ///< TriggerSuppressedLog
  std::optional<RebalancePlan> plan;               ///< RebalanceProposal
  std::optional<AssetClass> assetClass;
  std::uint64_t eventId{0};                        ///< RebalanceProposal 的事件编号（TriggerSuppressor 用）
};

/// @brief 应用事件接收者。真实实现（P3b）= 事件存储 + 事件窗口 ViewModel；测试 = tests/fakes/FakeAppEventSink.h。
class IAppEventSink {
 public:
  virtual ~IAppEventSink() = default;
  virtual void Publish(const AppEvent& event) = 0;
};

}  // namespace ts::app
