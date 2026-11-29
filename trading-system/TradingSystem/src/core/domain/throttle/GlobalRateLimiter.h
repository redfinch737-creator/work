#pragma once
/// @file GlobalRateLimiter.h
/// @brief 全局发送限速器（ARC-07⑤ 公共模块；规则在 OMS-05，验收在 P3a）。
///
/// P0 只定义接口与骨架（ARC-07 是 P0 条目，⑤ 是其中列出的公共模块）；完整行为与测试 T-OMS-05-01..02 在 P3a。
/// 规则（OMS-05）：所有发往 TWS 的消息共用一个令牌桶，默认 40 条/秒；按优先级排队：撤单与保护单改单 > 下单 > 行情订阅 > 历史请求。
/// 另设：新单（含改单）≤ 5 条/秒、在途订单 ≤ 20 笔；Kill Switch 的撤单只受总速率限制。
/// 时间由调用方传入（取自 IClock），本类不读时钟（NFR-08）。

#include <cstdint>
#include <deque>
#include <optional>
#include <string>
#include <vector>

#include "domain/common/Result.h"
#include "domain/time/Time.h"

namespace ts {

/// @brief 消息优先级（数值越小越优先）。
enum class MessagePriority : std::uint8_t {
  CancelOrProtectiveModify = 0,
  PlaceOrder = 1,
  MarketDataSubscription = 2,
  HistoricalRequest = 3,
};

struct ThrottledMessage {
  std::uint64_t ticket{0};       ///< Submit 返回的编号
  MessagePriority priority{MessagePriority::PlaceOrder};
  bool countsAsNewOrder{false};  ///< 新单或改单（受 5 条/秒限制）
  bool killSwitchCancel{false};  ///< Kill Switch 撤单（只受总速率限制）
  std::string description;
};

struct RateLimiterConfig {
  int globalPerSecond{40};
  int newOrdersPerSecond{5};
  int maxInFlightOrders{20};
};

/// @req OMS-05（P3a）, ARC-07⑤（P0 接口）, DAT-06（历史请求也经过它）
class GlobalRateLimiter {
 public:
  explicit GlobalRateLimiter(RateLimiterConfig config);

  /// @brief 排队一条消息。@return 编号
  std::uint64_t Submit(ThrottledMessage message);

  /// @brief 取出在时刻 now 可以发出的消息（按优先级与提交顺序）。
  std::vector<ThrottledMessage> Drain(TimestampUtc now);

  /// @brief 在途订单数变化（由 OMS 通知）。
  void SetInFlightOrders(int count) noexcept;

  /// @brief 清空未发出的排队消息（CON-03 断线、RSK-09 Kill Switch）。@return 被作废的消息
  std::vector<ThrottledMessage> DiscardQueued(std::optional<MessagePriority> onlyPriority = std::nullopt);

  [[nodiscard]] std::size_t QueuedCount() const noexcept;

 private:
  // P3a 实现前这些字段尚未使用（[[maybe_unused]] 只为抑制 clang -Wunused-private-field，P3a 实现时删除该属性）
  [[maybe_unused]] RateLimiterConfig config_;
  std::deque<ThrottledMessage> queue_;
  [[maybe_unused]] std::vector<TimestampUtc> sentTimes_;
  [[maybe_unused]] std::vector<TimestampUtc> newOrderTimes_;
  [[maybe_unused]] int inFlight_{0};
  [[maybe_unused]] std::uint64_t nextTicket_{1};
};

}  // namespace ts
