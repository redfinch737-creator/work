#pragma once
/// @file ReplayEngine.h
/// @brief 回放引擎（v1.0 决策列入 P0；ARC-04 确定性、NFR-04 可复现、TST-02 集成测试的驱动器）。
///
/// 纳入 P0 的理由：01-requirements-clarification-v1.0.md "P0 骨架"明确包含回放引擎；ARC-04.AC1 / NFR-04.AC1
/// （"同一回放运行两次，规范化账本导出的 SHA-256 相同"）需要它；TST-02 的集成层定义为"Fake 券商 + 回放引擎"。
///
/// 行为：
/// - 输入一组 BusinessEvent（回放脚本），全部投入 BusinessEventQueue（重新分配入队序号 = 脚本顺序）；
/// - 依 ARC-04 排序逐个取出：先把 ISettableClock 推进到事件时间（触发其间到期的定时器），再交给 IBusinessEventHandler；
/// - 处理过程中 handler 产生的新事件可经 Post 投入同一队列，按同一排序规则处理；
/// - 记录处理顺序（事件名 + 时间 + 类别 + 序号），供 ARC-04.AC2 比较。
/// 回放引擎本身不读真实时间、不访问文件（TST-02③）。

#include <cstdint>
#include <string>
#include <vector>

#include "domain/common/Result.h"
#include "domain/events/BusinessEvent.h"
#include "domain/ports/IClock.h"

namespace ts::app {

/// @brief 业务事件处理者（P0 由测试提供；P1a 起为业务线程的分发器）。
class IBusinessEventHandler {
 public:
  virtual ~IBusinessEventHandler() = default;
  /// @return 失败时回放中止并原样返回该错误
  virtual Status Handle(const BusinessEvent& event) = 0;
};

struct ReplayScript {
  std::vector<BusinessEvent> events;  ///< 顺序 = 入队顺序（决定同时间同类别事件的先后）
};

struct ProcessedEventRecord {
  TimestampUtc time{};
  EventCategory category{EventCategory::Timer};
  std::uint64_t sequence{0};
  std::string name;
  friend bool operator==(const ProcessedEventRecord&, const ProcessedEventRecord&) = default;
};

/// @req ARC-04, ARC-04.AC1, ARC-04.AC2, NFR-04.AC1, TST-02 @ex EX-AD-12
class ReplayEngine {
 public:
  ReplayEngine(ISettableClock& clock, BusinessEventQueue& queue);

  /// @brief 运行脚本直到队列为空。@return 失败：handler 的错误、InvalidArgument（事件时间早于时钟当前时间）
  Status Run(const ReplayScript& script, IBusinessEventHandler& handler);

  /// @brief 本次 Run 的处理顺序。
  [[nodiscard]] const std::vector<ProcessedEventRecord>& Processed() const noexcept;

 private:
  ISettableClock& clock_;
  BusinessEventQueue& queue_;
  std::vector<ProcessedEventRecord> processed_;
};

}  // namespace ts::app
