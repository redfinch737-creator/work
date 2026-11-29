#pragma once
/// @file IBroker.h
/// @brief 券商接口（ARC-02）：连接、下单 / 改单 / 撤单、查询，以及回调监听器。
///
/// 约定：
/// - 真实实现在 TradingInfra（TWS API 适配，P1a；下单能力受 CON-08 编译开关控制）；Fake = tests/fakes/FakeBroker.h（TST-08）。
/// - 回调在 EReader 线程触发（ARC-04③），实现**只**把回调转成 BusinessEvent 投递到业务队列，不做业务判断；
///   Fake 在 FakeClock 推进时同步调用回调（测试中业务线程 = 测试线程）。
/// - 所有 IBKR double 在适配层边界转成定点（ARC-05）。
/// - **接口中刻意没有 reqGlobalCancel**（RSK-09：禁止使用，它会撤掉保护单和手工单；RT-15）。
/// - 连接后、managedAccounts 校验通过前不得发出任何请求（CON-04②）：由 app::AccountVerifiedBroker 装饰器保证。
/// - 下单 / 改单 / 撤单在 P0–P2 返回 OrderDisabled（CON-08）：由 app::OrderEntryGuardBroker 装饰器与 TradingInfra 内的编译开关共同保证。

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "domain/common/Result.h"
#include "domain/numeric/FixedPoint.h"
#include "domain/order/OrderStateMachine.h"
#include "domain/order/OrderTypes.h"

namespace ts {

/// @brief 连接参数。
struct BrokerConnectParams {
  std::string host{"127.0.0.1"};
  int port{7497};
  int clientId{7};
};

/// @brief 持仓回报（position 回调）。
struct BrokerPosition {
  std::string account;
  InstrumentId instrument{};
  Quantity shares{};
  std::optional<Price> averageCost;  ///< 券商平均成本（PF-08①）
};

/// @brief 订单状态回报（orderStatus 回调）。
struct BrokerOrderStatus {
  OrderId orderId{0};
  OrderStatus status{OrderStatus::Submitted};
  Quantity filled{};
  Quantity remaining{};
  std::optional<Price> avgFillPrice;
  std::optional<std::int64_t> permId;
  int clientId{0};
  std::string whyHeld;
};

/// @brief 未成交订单回报（openOrder 回调）。
struct BrokerOpenOrder {
  OrderId orderId{0};
  int clientId{0};
  std::optional<std::int64_t> permId;
  std::string orderRef;
  OrderRequest order;          ///< 券商端当前参数（可能被券商改过，§4.4 第 20 行）
  OrderStatus status{OrderStatus::Submitted};
};

/// @brief 错误回调（error）。reqId / orderId 为 −1 表示与具体请求无关。
struct BrokerError {
  std::int64_t id{-1};
  int code{0};
  std::string message;
};

/// @brief 券商回调监听器。
class IBrokerListener {
 public:
  virtual ~IBrokerListener() = default;
  virtual void OnConnected() = 0;                                         ///< connectAck
  virtual void OnConnectionClosed() = 0;                                  ///< connectionClosed
  virtual void OnNextValidId(OrderId id) = 0;                             ///< nextValidId（ARC-08③）
  virtual void OnManagedAccounts(const std::vector<std::string>& accounts) = 0;  ///< managedAccounts（CON-04②）
  virtual void OnOrderStatus(const BrokerOrderStatus& status) = 0;
  virtual void OnOpenOrder(const BrokerOpenOrder& order) = 0;
  virtual void OnOpenOrderEnd() = 0;
  virtual void OnExecution(const ExecutionReport& exec) = 0;              ///< execDetails
  virtual void OnExecutionsEnd(std::int64_t reqId) = 0;
  virtual void OnCommission(const CommissionReport& report) = 0;
  virtual void OnPosition(const BrokerPosition& position) = 0;
  virtual void OnPositionEnd() = 0;
  virtual void OnError(const BrokerError& error) = 0;
  virtual void OnCurrentTime(TimestampUtc brokerTime) = 0;                ///< RSK-13⑤ 时钟校对（P3a）
};

/// @brief 成交查询过滤条件（reqExecutions）。
struct ExecutionFilter {
  std::optional<int> clientId;
  std::optional<std::string> account;
  std::optional<TimestampUtc> since;
};

class IBroker {
 public:
  virtual ~IBroker() = default;

  /// @brief 设置监听器（不转移所有权；须在 Connect 前设置）。
  virtual void SetListener(IBrokerListener* listener) = 0;

  /// @brief 发起连接（异步：结果经 OnConnected / OnError / OnConnectionClosed 回报）。
  /// @return 失败：InvalidArgument（参数非法）、IoError（立即失败）
  virtual Status Connect(const BrokerConnectParams& params) = 0;
  virtual void Disconnect() = 0;
  [[nodiscard]] virtual bool IsConnected() const = 0;

  /// @brief 下单（含保护单）。@return 失败：OrderDisabled（CON-08）、AccountNotVerified（CON-04②）、NotConnected
  virtual Status PlaceOrder(const OrderRequest& order) = 0;
  /// @brief 改单（IBKR 用同一 orderId 再次 placeOrder；改单须用原 clientId）。@return 失败同 PlaceOrder
  virtual Status ModifyOrder(const OrderRequest& order) = 0;
  /// @brief 撤销本系统下的一张订单（逐张撤，RSK-09）。@return 失败同 PlaceOrder
  virtual Status CancelOrder(OrderId orderId) = 0;

  /// @brief 请求全部未成交订单（主 clientId 下包含 TWS 手工单，RT-01）。@return 失败：AccountNotVerified、NotConnected
  virtual Status RequestOpenOrders() = 0;
  /// @brief 请求成交（当天，Gateway 只返回当天，E-07）。@return 失败：AccountNotVerified、NotConnected
  virtual Status RequestExecutions(std::int64_t reqId, const ExecutionFilter& filter) = 0;
  /// @brief 请求全部持仓。@return 失败：AccountNotVerified、NotConnected
  virtual Status RequestPositions() = 0;
  /// @brief 请求券商服务器时间（RSK-13⑤）。@return 失败：AccountNotVerified、NotConnected
  virtual Status RequestCurrentTime() = 0;
};

}  // namespace ts
