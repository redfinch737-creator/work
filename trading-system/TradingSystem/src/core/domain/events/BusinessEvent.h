#pragma once
/// @file BusinessEvent.h
/// @brief 业务线程的事件与确定性排序（ARC-04）。
///
/// 规则（ARC-04）：业务线程是**唯一**能修改账本、订单、组合状态的线程，单线程事件队列。
/// 同一时间戳的事件按 (时间戳, 类别优先级, 入队序号) 排序，优先级：券商回报 > 行情 > K 线收盘 > 定时器 > 用户操作。
/// 其他线程（EReader、存储、后台池、界面）只能 Post 事件，不得直接修改业务状态。

#include <cstdint>
#include <map>
#include <mutex>
#include <optional>
#include <queue>
#include <string>
#include <variant>
#include <vector>

#include "domain/common/Result.h"
#include "domain/time/Time.h"

namespace ts {

/// @brief 事件类别；数值越小优先级越高（ARC-04）。
enum class EventCategory : std::uint8_t {
  BrokerReport = 0,  ///< 券商回报（orderStatus、execDetails、error……）
  MarketData = 1,    ///< 行情
  BarClose = 2,      ///< K 线收盘
  Timer = 3,         ///< 定时器
  UserAction = 4,    ///< 用户操作
};

std::string_view ToString(EventCategory c) noexcept;

/// @brief 业务事件。payload 为通用的"名称 + 字段"形式（回放脚本与日志可直接序列化）；P1a 起可增加强类型载荷。
struct BusinessEvent {
  TimestampUtc time{};
  EventCategory category{EventCategory::Timer};
  std::uint64_t sequence{0};   ///< 入队序号，由队列在 Post 时分配（调用方填的值会被覆盖）
  std::string name;            ///< 如 "execDetails"、"bar_close_1m"、"timer:rebalance_eval"、"user:kill_switch"
  std::map<std::string, std::string> fields;  ///< 字段（文本形式，定点数用规范十进制文本）
};

/// @brief ARC-04 排序：(time, category, sequence) 字典序。@req ARC-04, ARC-04.AC2 @ex EX-AD-12
bool EventOrderLess(const BusinessEvent& a, const BusinessEvent& b) noexcept;

/// @brief 业务事件队列。Post 线程安全；Pop 只在业务线程调用。
/// @req ARC-04②, ARC-04.AC2
class BusinessEventQueue {
 public:
  /// @brief 投递事件，分配入队序号（从 1 开始单调递增）。@return 分配的序号
  std::uint64_t Post(BusinessEvent event);

  /// @brief 取出排序最前、且 time ≤ upTo 的事件；没有则返回空。
  std::optional<BusinessEvent> PopDue(TimestampUtc upTo);

  /// @brief 取出排序最前的事件（不论时间）；队列空返回空。
  std::optional<BusinessEvent> PopNext();

  [[nodiscard]] std::size_t Size() const;

 private:
  struct Greater { bool operator()(const BusinessEvent& a, const BusinessEvent& b) const noexcept { return EventOrderLess(b, a); } };
  mutable std::mutex mutex_;
  std::priority_queue<BusinessEvent, std::vector<BusinessEvent>, Greater> heap_;
  std::uint64_t nextSequence_{1};
};

}  // namespace ts
