#pragma once
/// @file TriggerSuppressor.h
/// @brief 事件抑制与冷却（PF-20，规则全文见规格书 §4.3）。
///
/// | §4.3 # | 规则 | 本类中的落点 |
/// |---|---|---|
/// | 1 | 同一触发器对同一类别同时最多一个未处理事件 | Decide → SuppressedPendingEvent |
/// | 2 | 事件被否决、超时取消或作废后进入冷却：直到下一个交易日开盘，或偏离比上次触发时再扩大 ≥ 2 个百分点（盈亏触发器 ≥ Y/2） | OnEventClosed + Decide → SuppressedCooldown |
/// | 3 | 收盘前 30 分钟内新成立的再平衡触发推迟到下一个交易日开盘后（开盘后重新计算，条件不再成立则不发） | Decide → DeferredToNextOpen |
/// | 4 | 计划为空时不发事件、只写日志，视为一次"再平衡完成"重置基准 | 由 app::RebalanceMonitor 执行（本类只提供 OnEmptyPlan 记账） |
/// | 5 | 策略触发：同一策略、同一标的，同一根 bar 内最多触发一次 | StrategyBarDeduper |
/// | 6 | 再平衡计划执行中，同类别的再平衡触发器不评估 | SuppressionContext::classPlanExecuting → SuppressedPlanExecuting |
/// | 7 | 止损冻结使某类无法达标、或 PF-10③ 报"该类无法达标"时，该类触发器暂停，直到孟军处理事件或层设置改变 | PauseClass / ResumeClass → SuppressedClassPaused |
/// | 8 | Kill Switch 只读期间触发器继续计算，只记"已抑制"日志 | SuppressionContext::readOnly → SuppressedReadOnly |
///
/// 判定顺序（多个规则同时适用时取第一个）：8 → 7 → 6 → 1 → 2 → 3 → Emit。顺序本身若需调整，见待澄清 Q-14。

#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <vector>

#include "domain/common/Result.h"
#include "domain/numeric/FixedPoint.h"
#include "domain/portfolio/PortfolioTypes.h"
#include "domain/ports/ITradingCalendar.h"
#include "domain/rebalance/Triggers.h"
#include "domain/time/Time.h"

namespace ts {

using EventId = std::uint64_t;

/// @brief 抑制判定结果。除 Emit 外都不生成事件；SuppressedReadOnly 需写"已抑制"日志（规则 8）。
enum class SuppressionDecision : std::uint8_t {
  Emit,                     ///< 生成（或合并进）事件
  SuppressedPendingEvent,   ///< 规则 1
  SuppressedCooldown,       ///< 规则 2
  DeferredToNextOpen,       ///< 规则 3
  SuppressedPlanExecuting,  ///< 规则 6
  SuppressedClassPaused,    ///< 规则 7
  SuppressedReadOnly,       ///< 规则 8
};

std::string_view ToString(SuppressionDecision d) noexcept;

/// @brief 事件的结束方式（EVT 在 P3b 实现；P0 由调用方 / 测试直接给出）。
enum class EventOutcome : std::uint8_t {
  Approved,          ///< 同意执行（不进入冷却；执行中由规则 6 管）
  Rejected,          ///< 否决 → 冷却
  TimeoutCancelled,  ///< 超时取消 → 冷却
  Voided,            ///< 作废 → 冷却
};

/// @brief 抑制键 = (触发器 ID, 类别)。定期触发器类别为空。
struct SuppressionKey {
  std::string triggerId;
  std::optional<AssetClass> assetClass;
  friend auto operator<=>(const SuppressionKey&, const SuppressionKey&) = default;
  friend bool operator==(const SuppressionKey&, const SuppressionKey&) = default;
};

/// @brief 抑制规则参数（取自 TradingConfig，默认值见 §4.6）。
struct SuppressionConfig {
  Ratio cooldownDeviationIncreasePp{Ratio::FromRaw(20'000)};  ///< 规则 2：偏离再扩大 ≥ 2 个百分点
  Ratio cooldownPnLIncreaseFractionOfY{Ratio::FromRaw(500'000)};  ///< 规则 2：盈亏再扩大 ≥ Y/2（= 0.5 × Y）
  Ratio pnlThresholdY{Ratio::FromRaw(100'000)};               ///< Y = 10%（用于换算 Y/2）
  Duration noNewTriggerBeforeClose{std::chrono::minutes(30)}; ///< 规则 3
};

/// @brief 判定时的外部状态。
struct SuppressionContext {
  bool readOnly{false};                       ///< 规则 8：Kill Switch 只读
  PerClass<bool> classPlanExecuting{};        ///< 规则 6：该类有执行中的再平衡计划（PF-21 状态 = 执行中）
};

/// @brief PF-20 规则 1/2/3/6/7/8 的状态机。单线程使用（业务线程）。
/// @req PF-20, PF-20.AC（§4.3 各条验收）@ex EX-PF-05, EX-AD-05（P3a）
class TriggerSuppressor {
 public:
  TriggerSuppressor(SuppressionConfig config, const ITradingCalendar& calendar);

  /// @brief 对一次命中做判定。不改变状态（判定为 Emit 后，调用方创建事件并调用 OnEventRaised）。
  /// @return 失败：CalendarOutOfRange（规则 2/3 需查日历）
  /// @req PF-20 规则 1、2、3、6、7、8
  Result<SuppressionDecision> Decide(const TriggerHit& hit, TimestampUtc now, const SuppressionContext& ctx) const;

  /// @brief 记录已为该键生成事件（规则 1）。magnitude 保存为"上次触发时的偏离 / 盈亏"（规则 2 的比较基准，见待澄清 Q-14）。
  /// @return 失败：AlreadyExists（该键已有未处理事件）
  Status OnEventRaised(const SuppressionKey& key, EventId eventId, Ratio magnitudeAtTrigger, TimestampUtc at);

  /// @brief 事件结束。Rejected / TimeoutCancelled / Voided → 该键进入冷却（直到 at 之后的下一个交易日开盘）；Approved → 只解除规则 1。
  /// @return 失败：NotFound（未知事件）、CalendarOutOfRange
  Status OnEventClosed(EventId eventId, EventOutcome outcome, TimestampUtc at);

  /// @brief 规则 7：暂停某类的全部触发器。reason 记日志。
  void PauseClass(AssetClass cls, std::string reason);
  /// @brief 规则 7：孟军处理事件或层设置改变后恢复。
  void ResumeClass(AssetClass cls);
  [[nodiscard]] bool IsClassPaused(AssetClass cls) const noexcept;

  /// @brief 当前未处理事件数（测试用：规则 1"始终 ≤ 1"）。
  [[nodiscard]] std::size_t PendingCount(const SuppressionKey& key) const noexcept;

  /// @brief 当前是否在冷却中（测试用）。
  [[nodiscard]] bool InCooldown(const SuppressionKey& key, TimestampUtc now) const;

 private:
  struct Pending { SuppressionKey key; Ratio magnitude; TimestampUtc at; };
  struct Cooldown { Ratio magnitudeAtLastTrigger; TimestampUtc until; TriggerKind kind; };

  SuppressionConfig config_;
  const ITradingCalendar& calendar_;
  std::map<EventId, Pending> pendingByEvent_;
  std::map<SuppressionKey, EventId> pendingByKey_;
  std::map<SuppressionKey, Cooldown> cooldowns_;
  PerClass<bool> paused_{};
  PerClass<std::string> pauseReason_{};
};

/// @brief PF-20 规则 5：同一策略、同一标的，在同一根 bar 内最多触发一次（STR 在 P2，规则在 P0 定义）。
/// @req PF-20 规则 5
class StrategyBarDeduper {
 public:
  /// @brief 是否允许本次触发；允许时同时记录。
  /// @param barOpenTime 该 bar 的开始时刻（唯一标识一根 bar）
  /// @return true = 本 bar 内首次，可以触发；false = 已触发过
  bool TryFire(std::string_view strategyId, InstrumentId instrument, TimestampUtc barOpenTime);
  /// @brief 清理早于 t 的记录（防止无限增长）。
  void PurgeBefore(TimestampUtc t);

 private:
  std::map<std::tuple<std::string, InstrumentId>, TimestampUtc> lastFiredBar_;
};

}  // namespace ts
