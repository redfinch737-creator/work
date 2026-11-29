#pragma once
/// @file Triggers.h
/// @brief 可插拔的再平衡触发器（PF-06）。
///
/// 规则（PF-06）：
/// - 可多个同时启用：① 权重偏离 |Actual − 有效目标| ≥ X 个百分点（默认 5）；
///   ② 类别盈亏 |自上次再平衡以来的盈亏| ≥ 该类**当前**市值 × Y%（默认 10%）；
///   ③ 定期：每月或每季度第一个交易日 10:00 ET 评估（默认关；当天休市顺延）。① 与 ② 默认启用（DV-02）。
/// - 评估时机：RTH 内每根 1 分钟 K 线收盘评估一次；休市时不评估；含过期行情标的的类别本次不评估
///   （这些"时机"规则由 app::RebalanceMonitor 执行，触发器本身只看 TriggerContext）。
/// - 资金转入**不是**触发器（PF-11）。触发后的抑制与冷却见 TriggerSuppressor（PF-20）。
///
/// 扩展：新触发器实现 IRebalanceTrigger 并加入 TriggerSet，无需修改监控与抑制代码。

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "domain/common/Result.h"
#include "domain/numeric/FixedPoint.h"
#include "domain/portfolio/PortfolioTypes.h"
#include "domain/ports/ITradingCalendar.h"
#include "domain/time/Time.h"

namespace ts {

enum class TriggerKind : std::uint8_t {
  WeightDeviation = 0,  ///< PF-06①
  ClassPnL = 1,         ///< PF-06②
  Periodic = 2,         ///< PF-06③
};

/// @brief 一次评估的输入（由 app::RebalanceMonitor 组装）。
struct TriggerContext {
  TimestampUtc now{};                  ///< 本次评估时刻（1 分钟 K 线收盘时刻）
  PerClass<Ratio> actual{};            ///< Actual 比例（PF-07）
  PerClass<Ratio> effectiveTarget{};   ///< 有效目标（RSK-12 现金占位后；无冻结时 = Target / 100）
  PerClass<Money> classValue{};        ///< 各类当前市值（PF-07）
  PerClass<Money> classPnL{};          ///< ComputeClassPnL 的结果
  PerClass<bool> classEvaluable{};     ///< false = 该类本次不评估（含过期行情标的等）
  const ITradingCalendar* calendar{nullptr};  ///< 定期触发器需要
};

/// @brief 一次命中。
struct TriggerHit {
  std::string triggerId;              ///< 触发器实例 ID（抑制键的一部分，PF-20 第 1 条）
  TriggerKind kind{TriggerKind::WeightDeviation};
  std::optional<AssetClass> assetClass;  ///< 命中的类别；定期触发器为整体（空，06 Q-12）
  Ratio magnitude{};                  ///< 偏离：|Actual − 目标|（百分点，Ratio）；盈亏：|盈亏| ÷ 当前市值；定期：0
  Money pnl{};                        ///< 仅 ClassPnL：带符号盈亏
  std::string description;            ///< 事件详情中显示的原因（EVT-02、EVT-08①）
};

/// @brief 触发器接口。实现必须是纯函数式的（相同输入相同输出），状态（如"本期是否已触发"）只能保存在对象内，且可被重置。
class IRebalanceTrigger {
 public:
  virtual ~IRebalanceTrigger() = default;
  [[nodiscard]] virtual std::string_view Id() const = 0;
  [[nodiscard]] virtual TriggerKind Kind() const = 0;
  [[nodiscard]] virtual bool Enabled() const = 0;
  /// @brief 评估。@return 命中列表（可为空）；失败：InvalidArgument（上下文缺字段）、CalendarOutOfRange
  virtual Result<std::vector<TriggerHit>> Evaluate(const TriggerContext& ctx) = 0;
};

/// @brief PF-06① 权重偏离：|Actual − 有效目标| ≥ threshold 时命中（≥，含等于）。
/// @req PF-06①, PF-06.AC1（4.99 / 5.00 / 5.01 个百分点 → 不触发 / 触发 / 触发）
class WeightDeviationTrigger final : public IRebalanceTrigger {
 public:
  WeightDeviationTrigger(std::string id, Ratio thresholdPp, bool enabled = true);
  [[nodiscard]] std::string_view Id() const override;
  [[nodiscard]] TriggerKind Kind() const override;
  [[nodiscard]] bool Enabled() const override;
  Result<std::vector<TriggerHit>> Evaluate(const TriggerContext& ctx) override;

 private:
  std::string id_;
  Ratio threshold_;
  bool enabled_;
};

/// @brief PF-06② 类别盈亏：|盈亏| ≥ 当前市值 × Y 时命中（≥）。当前市值 ≤ 0 的类别不评估（06 Q-11）。
///        判定用精确整数比较 |盈亏 raw| × 10⁶ ≥ Y raw × 当前市值 raw；magnitude = |盈亏| ÷ 当前市值（四舍五入到 10⁻⁶），只用于显示与冷却基准（06 C-01）。
/// @req PF-06②, PF-06.AC2（9.99% / 10.00% → 不触发 / 触发）, PF-06.AC3 @ex EX-PF-03, EX-PF-04, EX-PF-07
class ClassPnLTrigger final : public IRebalanceTrigger {
 public:
  ClassPnLTrigger(std::string id, Ratio thresholdPctOfClassValue, bool enabled = true);
  [[nodiscard]] std::string_view Id() const override;
  [[nodiscard]] TriggerKind Kind() const override;
  [[nodiscard]] bool Enabled() const override;
  Result<std::vector<TriggerHit>> Evaluate(const TriggerContext& ctx) override;

 private:
  std::string id_;
  Ratio threshold_;
  bool enabled_;
};

/// @brief 定期周期。
enum class PeriodicInterval : std::uint8_t { Monthly, Quarterly };

/// @brief PF-06③ 定期：每月 / 每季度第一个交易日（当天休市顺延到下一交易日）的 evalTime（默认 10:00 ET）起，
///        第一次评估命中一次；同一期内不再命中。06 Q-12：在 RTH 内、时刻 ≥ 本期评估时刻、本期尚未命中的第一次评估命中一次
///        （晚启动在本期内补评估，跨期不补）；需要 TriggerContext::calendar。
/// @req PF-06③, PF-06.AC4（季度首日为节假日时顺延）, §4.5 i @ex EX-TM-03
class PeriodicTrigger final : public IRebalanceTrigger {
 public:
  PeriodicTrigger(std::string id, PeriodicInterval interval, EtTimeOfDay evalTime, bool enabled);
  [[nodiscard]] std::string_view Id() const override;
  [[nodiscard]] TriggerKind Kind() const override;
  [[nodiscard]] bool Enabled() const override;
  Result<std::vector<TriggerHit>> Evaluate(const TriggerContext& ctx) override;

  /// @brief 本期的评估时刻（UTC）：本期第一个交易日的 evalTime。@return 失败：CalendarOutOfRange
  [[nodiscard]] Result<TimestampUtc> PeriodEvaluationTime(CivilDate anyEtDateInPeriod, const ITradingCalendar& cal) const;

  /// @brief 已命中过的期（"YYYY-MM" 或 "YYYY-Qn"），用于持久化恢复。
  [[nodiscard]] const std::vector<std::string>& FiredPeriods() const noexcept { return firedPeriods_; }
  void RestoreFiredPeriods(std::vector<std::string> periods);

 private:
  std::string id_;
  PeriodicInterval interval_;
  EtTimeOfDay evalTime_;
  bool enabled_;
  std::vector<std::string> firedPeriods_;
};

/// @brief 一组触发器（可插拔）。按加入顺序评估；命中结果按 (触发器加入顺序, 类别 A→B→C) 排序，保证确定性（ARC-04、NFR-04）。
class TriggerSet {
 public:
  /// @return 失败：AlreadyExists（同 Id 已存在）、InvalidArgument（空指针）
  Status Add(std::unique_ptr<IRebalanceTrigger> trigger);
  /// @brief 评估全部启用的触发器。@return 合并后的命中列表；任一触发器失败则整体失败
  Result<std::vector<TriggerHit>> EvaluateAll(const TriggerContext& ctx);
  [[nodiscard]] std::size_t Size() const noexcept;
  /// @brief 按 Id 查找（测试与配置热更新用）。@return 找不到返回 nullptr
  IRebalanceTrigger* Find(std::string_view id);

 private:
  std::vector<std::unique_ptr<IRebalanceTrigger>> triggers_;
};

}  // namespace ts
