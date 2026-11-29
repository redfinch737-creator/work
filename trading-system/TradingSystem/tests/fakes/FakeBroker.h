#pragma once
/// @file FakeBroker.h
/// @brief Fake 券商（ARC-02、TST-08）：按脚本回放 TD-IB 回调序列；可在任意两条回调之间插入延迟、断线、错误码、重复、乱序；
///        记录收到的全部请求（CON-04.AC2"断开前发出的请求数 = 0"、CON-08.AC2"下单请求数 = 0"）。
///
/// 时间完全由 FakeClock 驱动：LoadScript 后，每一步按其 t_ms（相对脚本启动或相对锚定请求）在 FakeClock 上设定定时器，
/// 测试推进时钟时回调被同步调用（测试线程 = 业务线程）。
///
/// 两种用法：
/// 1. 脚本：LoadScript(ParseTdIbScript(...)) → StartScript() → clock.AdvanceBy(...)
/// 2. 直接注入：Emit*() 立即调用监听器（单元测试里最简单）。
/// 握手默认行为（未加载脚本时）：Connect() 成功后在同一虚拟时刻依次回调 connectAck → nextValidId(SetHandshake 设定的值)
/// → managedAccounts(SetHandshake 设定的值)。可用 SetAutoHandshake(false) 关闭。

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "FakeClock.h"
#include "FaultRegistry.h"
#include "TdIbScript.h"
#include "domain/ports/IBroker.h"

namespace ts::fakes {

enum class BrokerRequestKind : std::uint8_t {
  Connect, Disconnect, PlaceOrder, ModifyOrder, CancelOrder, RequestOpenOrders, RequestExecutions, RequestPositions, RequestCurrentTime,
};

struct RecordedBrokerRequest {
  BrokerRequestKind kind{BrokerRequestKind::Connect};
  TimestampUtc at{};
  std::optional<OrderRequest> order;   ///< Place / Modify
  std::optional<OrderId> orderId;      ///< Cancel
  std::optional<BrokerConnectParams> connect;
};

class FakeBroker final : public IBroker {
 public:
  explicit FakeBroker(FakeClock& clock, FaultRegistry* faults = nullptr);

  // ---------------- IBroker ----------------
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

  // ---------------- 握手设置 ----------------
  void SetHandshake(OrderId nextValidId, std::vector<std::string> managedAccounts);
  void SetAutoHandshake(bool enabled) noexcept;
  /// @brief 让下一次 Connect 直接失败（返回 IoError，并回调 error(502)）。
  void FailNextConnect(int errorCode = 502);

  // ---------------- 脚本回放（TST-08）----------------
  /// @return 失败：InvalidArgument（脚本含未知回调或字段无法转换）
  Status LoadScript(const TdIbScript& script);
  /// @brief 以当前时钟时刻为脚本零点开始回放。@return 失败：PreconditionFailed（未加载脚本）
  Status StartScript();
  /// @brief 脚本中尚未发出的步数。
  [[nodiscard]] std::size_t RemainingScriptSteps() const noexcept;

  // ---------------- 直接注入（立即回调监听器）----------------
  void EmitConnected();
  void EmitConnectionClosed();
  void EmitNextValidId(OrderId id);
  void EmitManagedAccounts(const std::vector<std::string>& accounts);
  void EmitOrderStatus(const BrokerOrderStatus& status);
  void EmitOpenOrder(const BrokerOpenOrder& order);
  void EmitExecution(const ExecutionReport& exec);
  void EmitCommission(const CommissionReport& report);
  void EmitPosition(const BrokerPosition& position);
  void EmitError(const BrokerError& error);

  // ---------------- 请求记录 ----------------
  [[nodiscard]] const std::vector<RecordedBrokerRequest>& Requests() const noexcept;
  [[nodiscard]] std::size_t CountRequests(BrokerRequestKind kind) const noexcept;
  /// @brief 下单 + 改单 + 撤单请求总数（CON-08.AC2）。
  [[nodiscard]] std::size_t OrderEntryRequestCount() const noexcept;
  /// @brief 除 Connect / Disconnect 外的全部请求数（CON-04.AC2）。
  [[nodiscard]] std::size_t NonConnectionRequestCount() const noexcept;
  void ClearRequests() noexcept;

 private:
  FakeClock& clock_;
  FaultRegistry* faults_;
  IBrokerListener* listener_{nullptr};
  bool connected_{false};
  bool autoHandshake_{true};
  OrderId handshakeNextValidId_{1};
  std::vector<std::string> handshakeAccounts_;
  std::optional<int> failNextConnect_;
  std::optional<TdIbScript> script_;
  std::size_t nextStep_{0};
  std::vector<RecordedBrokerRequest> requests_;
};

}  // namespace ts::fakes
