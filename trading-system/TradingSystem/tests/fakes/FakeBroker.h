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
/// → managedAccounts(SetHandshake 设定的值)。可用 SetAutoHandshake(false) 关闭。加载了脚本时不做默认握手（握手由脚本提供）。
///
/// 行为约定（06 第二轮"Fake 行为约定"确认版，测试据此断言）：
/// - 回调都经 FakeClock 定时器发出（下一次 AdvanceBy(0) 起），Connect / StartScript / 请求内部**不同步**回调监听器；
///   直接注入的 Emit*() 同步回调，不经时钟、不受任何故障注入点影响。
/// - 无 after 的步相对 StartScript() 时刻；after "req#n" 的步相对该请求第 n 次被调用的时刻（计数从 LoadScript 起）。
/// - 同一时刻的多步按脚本顺序发出。connectAck 步使 IsConnected() = true，connectionClosed 步使其 = false。
/// - kBrokerDuplicateExec：下一条 execDetails 连发两次（内容相同，中间不插其他回调）。
/// - kBrokerReorderNext：时刻不变、内容互换（第 k 步的时刻发第 k+1 步的内容）；已排定的剩余步不足 2 步时不生效、不消耗 Hit。
/// - kBrokerInjectError：与下一条回调同一时刻、紧挨在它之前插入 error(errorCode)；error.id = 该回调的 orderId，没有则 −1。
/// - kBrokerDelayNext：下一条及其后全部已排定的脚本步一起推迟 delay（保持先后顺序）。
/// - kBrokerDropAck：丢弃锚定在该次 PlaceOrder 上、属于该 orderId 的全部回调（含其 execId 的 commissionReport）。
/// - kBrokerDropCancelAck：丢弃锚定在该次 CancelOrder 上、该 orderId 的 orderStatus / openOrder / error；execDetails 不丢。
///   每次 Place / Cancel 调用最多消耗一次 Hit；查询类请求的应答不受影响。
/// - kBrokerDisconnectAfterPlace：PlaceOrder 照常成功并记录，下一次 AdvanceBy(0) 时回调 connectionClosed，IsConnected() = false。
/// - FailNextConnect：Connect 同步返回 IoError、IsConnected() = false，本次调用也记入 Requests()；error(code) 在下一次 AdvanceBy(0) 送达。
/// - 未连接时的请求：记录后返回 NotConnected。

#include <cstdint>
#include <functional>
#include <map>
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
  /// 脚本中的一步，加载时已转换成回调（字段无法转换 → LoadScript 返回 InvalidArgument）。
  struct PreparedStep {
    std::string callback;
    std::int64_t tMs{0};
    std::optional<std::string> anchor;  ///< after 的请求名
    int anchorIndex{1};
    std::optional<OrderId> orderId;     ///< 该回调所属订单（error 用 id 字段）；用于 kBrokerInjectError / kBrokerDrop*
    std::optional<std::string> execId;  ///< execDetails / commissionReport
    std::function<void(IBrokerListener&)> emit;
  };
  /// 已在时钟上排定、尚未发出的一步。
  struct Scheduled {
    std::uint64_t seq{0};
    TimestampUtc due{};
    std::size_t step{0};
    TimerId timer{0};
  };

  void Record(RecordedBrokerRequest r);
  /// 请求被调用：计数，并排定锚定在"该请求第 n 次"上的脚本步。drop 返回 true 的步直接丢弃（kBrokerDrop*）。
  void OnRequest(std::string_view anchorName, const std::function<bool(const PreparedStep&)>& drop);
  void ScheduleStep(std::size_t step, TimestampUtc due);
  void FireScheduled(std::uint64_t seq);
  void Deliver(std::size_t step);
  Status ConnectedOrError() const;

  FakeClock& clock_;
  FaultRegistry* faults_;
  IBrokerListener* listener_{nullptr};
  bool connected_{false};
  bool autoHandshake_{true};
  OrderId handshakeNextValidId_{1};
  std::vector<std::string> handshakeAccounts_;
  std::optional<int> failNextConnect_;
  bool scriptLoaded_{false};
  std::vector<PreparedStep> steps_;
  std::size_t consumed_{0};  ///< 已发出或已丢弃的步数
  std::map<std::string, int, std::less<>> requestCounts_;
  std::vector<Scheduled> scheduled_;  ///< 按 (due, seq) 升序
  std::uint64_t nextSeq_{1};
  std::vector<RecordedBrokerRequest> requests_;
};

}  // namespace ts::fakes
