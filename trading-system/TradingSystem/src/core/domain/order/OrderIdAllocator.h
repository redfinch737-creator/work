#pragma once
/// @file OrderIdAllocator.h
/// @brief 本地订单编号分配（ARC-08③）。
///
/// 规则（ARC-08③）：本地订单编号 = max(券商 nextValidId, 本地已用最大值 + 1)，持久化。
/// 持久化由调用方负责：每次 Allocate 成功后、发单前把 LocalMax() 写入 IStorage（键 kOrderIdHighWaterKey），
/// 与"准备下单"记录一起落盘（LOG-03，P3a）。

#include <cstdint>
#include <optional>
#include <string_view>

#include "domain/common/Result.h"
#include "domain/order/OrderTypes.h"

namespace ts {

/// @brief IStorage 元数据键：本地已用最大订单号。
inline constexpr std::string_view kOrderIdHighWaterKey = "order_id.local_max";

/// @req ARC-08③, ARC-08.AC2 @ex EX-AD-03
class OrderIdAllocator {
 public:
  /// @param persistedLocalMax 从存储恢复的本地已用最大编号（首次运行为空）
  explicit OrderIdAllocator(std::optional<OrderId> persistedLocalMax);

  /// @brief 收到券商 nextValidId 回调（每次连接都会收到；可能比本地小，ARC-08.AC2）。
  /// @return 失败：InvalidArgument（id ≤ 0）
  Status OnBrokerNextValidId(OrderId id);

  /// @brief 分配一个新编号 = max(nextValidId, localMax + 1)，并把 localMax 更新为该编号。
  /// @return 失败：OrderIdNotReady（本次连接尚未收到 nextValidId）
  Result<OrderId> Allocate();

  /// @brief 本地已用最大编号（用于持久化）；从未分配过为空。
  [[nodiscard]] std::optional<OrderId> LocalMax() const noexcept;

  /// @brief 断线时调用：下一次连接必须重新收到 nextValidId 才能分配。
  void OnDisconnected() noexcept;

 private:
  std::optional<OrderId> localMax_;
  std::optional<OrderId> brokerNext_;
};

}  // namespace ts
