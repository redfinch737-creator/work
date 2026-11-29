#pragma once
/// @file BrokerGuards.h
/// @brief IBroker 的两个装饰器：
///   - AccountVerifiedBroker：CON-04② —— 连接后、managedAccounts 校验通过前不发出任何请求；不匹配则立即断开、记日志、提示。
///   - OrderEntryGuardBroker：CON-08 —— P0–P2 构建中下单 / 改单 / 撤单直接返回 ORDER_DISABLED（编译开关 TS_ORDER_ENTRY_ENABLED）。
///
/// 组装顺序（TradingApp 与集成测试相同）：OrderEntryGuardBroker( AccountVerifiedBroker( 真实券商或 FakeBroker ) )。
/// 两者都把内层的回调转发给外层设置的监听器（managedAccounts 校验失败时不转发后续回调）。

#include <string>
#include <vector>

#include "app/AppEvents.h"
#include "domain/account/AccountMode.h"
#include "domain/ports/IBroker.h"
#include "domain/ports/INotifier.h"

namespace ts::app {

/// @brief CON-04② 账户校验装饰器。
/// @req CON-04②, CON-04.AC2（Fake 券商返回不匹配账户号时，断开前发出的请求数 = 0）
class AccountVerifiedBroker final : public IBroker, private IBrokerListener {
 public:
  AccountVerifiedBroker(IBroker& inner, AccountConnectionConfig expected, INotifier& notifier, IAppEventSink& events);

  /// @brief 是否已通过 managedAccounts 校验（每次 Connect 或断线后重置为 false）。
  [[nodiscard]] bool AccountVerified() const noexcept;

  // IBroker：Connect / Disconnect / IsConnected 直接转发；其余请求在未校验时返回 AccountNotVerified 且**不调用内层**。
  void SetListener(IBrokerListener* listener) override;
  Status Connect(const BrokerConnectParams& params) override;
  void Disconnect() override;
  [[nodiscard]] bool IsConnected() const override;
  Status PlaceOrder(const OrderRequest& order) override;
  Status ModifyOrder(const OrderRequest& order) override;
  Status CancelOrder(OrderId orderId) override;
  Status RequestOpenOrders() override;
  Status RequestExecutions(std::int64_t reqId, const ExecutionFilter& filter) override;
  Status RequestPositions() override;
  Status RequestCurrentTime() override;

 private:
  // IBrokerListener（来自内层）
  void OnConnected() override;
  void OnConnectionClosed() override;
  void OnNextValidId(OrderId id) override;
  void OnManagedAccounts(const std::vector<std::string>& accounts) override;  ///< 校验：CheckManagedAccounts；失败 → inner.Disconnect()、通知、发布 AccountModeMismatch
  void OnOrderStatus(const BrokerOrderStatus& status) override;
  void OnOpenOrder(const BrokerOpenOrder& order) override;
  void OnOpenOrderEnd() override;
  void OnExecution(const ExecutionReport& exec) override;
  void OnExecutionsEnd(std::int64_t reqId) override;
  void OnCommission(const CommissionReport& report) override;
  void OnPosition(const BrokerPosition& position) override;
  void OnPositionEnd() override;
  void OnError(const BrokerError& error) override;
  void OnCurrentTime(TimestampUtc brokerTime) override;

  IBroker& inner_;
  AccountConnectionConfig expected_;
  INotifier& notifier_;
  IAppEventSink& events_;
  IBrokerListener* outer_{nullptr};
  bool verified_{false};
  bool rejected_{false};  ///< 本次连接 managedAccounts 校验失败：不再转发任何回调，直到下一次 Connect
};

/// @brief CON-08 只读护栏装饰器。kEnabled = TS_ORDER_ENTRY_ENABLED（CMake 选项，P0–P2 必须为 OFF）。
/// @req CON-08, CON-08.AC1, CON-08.AC2
class OrderEntryGuardBroker final : public IBroker {
 public:
  explicit OrderEntryGuardBroker(IBroker& inner);

  /// @brief 本构建是否编译进下单能力（= BuildInfo OrderEntryCompiledIn()）。
  static bool OrderEntryEnabled() noexcept;

  void SetListener(IBrokerListener* listener) override;
  Status Connect(const BrokerConnectParams& params) override;
  void Disconnect() override;
  [[nodiscard]] bool IsConnected() const override;
  /// @return 下单能力未编译进时：OrderDisabled（ORDER_DISABLED），**不调用内层**
  Status PlaceOrder(const OrderRequest& order) override;
  /// @return 同 PlaceOrder
  Status ModifyOrder(const OrderRequest& order) override;
  /// @return 同 PlaceOrder
  Status CancelOrder(OrderId orderId) override;
  Status RequestOpenOrders() override;
  Status RequestExecutions(std::int64_t reqId, const ExecutionFilter& filter) override;
  Status RequestPositions() override;
  Status RequestCurrentTime() override;

 private:
  IBroker& inner_;
};

}  // namespace ts::app
