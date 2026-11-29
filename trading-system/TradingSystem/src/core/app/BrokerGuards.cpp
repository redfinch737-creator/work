#include "app/BrokerGuards.h"

#include <utility>

#include "domain/common/BuildInfo.h"

namespace ts::app {

// ======================= AccountVerifiedBroker（CON-04②）=======================
AccountVerifiedBroker::AccountVerifiedBroker(IBroker& inner, AccountConnectionConfig expected, INotifier& notifier,
                                             IAppEventSink& events)
    : inner_(inner), expected_(std::move(expected)), notifier_(notifier), events_(events) {
  inner_.SetListener(this);
}

bool AccountVerifiedBroker::AccountVerified() const noexcept { return verified_; }
void AccountVerifiedBroker::SetListener(IBrokerListener* listener) { outer_ = listener; }

Status AccountVerifiedBroker::Connect(const BrokerConnectParams& params) {
  verified_ = false;
  rejected_ = false;
  return inner_.Connect(params);
}

void AccountVerifiedBroker::Disconnect() {
  verified_ = false;
  inner_.Disconnect();
}

bool AccountVerifiedBroker::IsConnected() const { return inner_.IsConnected(); }

namespace {
Error NotVerified() { return MakeError(ErrorCode::AccountNotVerified, "CON-04②: managedAccounts not verified yet; request blocked"); }
}  // namespace

// 校验通过前：返回 AccountNotVerified 且**不调用内层**（CON-04.AC2：断开前发出的请求数 = 0）
Status AccountVerifiedBroker::PlaceOrder(const OrderRequest& order) { return verified_ ? inner_.PlaceOrder(order) : NotVerified(); }
Status AccountVerifiedBroker::ModifyOrder(const OrderRequest& order) { return verified_ ? inner_.ModifyOrder(order) : NotVerified(); }
Status AccountVerifiedBroker::CancelOrder(OrderId orderId) { return verified_ ? inner_.CancelOrder(orderId) : NotVerified(); }
Status AccountVerifiedBroker::RequestOpenOrders() { return verified_ ? inner_.RequestOpenOrders() : NotVerified(); }
Status AccountVerifiedBroker::RequestExecutions(std::int64_t reqId, const ExecutionFilter& filter) {
  return verified_ ? inner_.RequestExecutions(reqId, filter) : NotVerified();
}
Status AccountVerifiedBroker::RequestPositions() { return verified_ ? inner_.RequestPositions() : NotVerified(); }
Status AccountVerifiedBroker::RequestCurrentTime() { return verified_ ? inner_.RequestCurrentTime() : NotVerified(); }

void AccountVerifiedBroker::OnManagedAccounts(const std::vector<std::string>& accounts) {
  if (rejected_) return;
  if (auto s = CheckManagedAccounts(expected_, accounts); !s) {
    // CON-04②：立即断开、记日志（事件）、提示
    rejected_ = true;
    verified_ = false;
    inner_.Disconnect();
    AppEvent ev;
    ev.kind = AppEventKind::AccountModeMismatch;
    ev.summary = s.error().message;
    events_.Publish(ev);
    (void)notifier_.Notify(Notification{NotificationKind::AccountModeMismatch, "账户与模式不符", "券商返回的账户与配置不符，已断开连接"});
    return;
  }
  verified_ = true;
  if (outer_ != nullptr) outer_->OnManagedAccounts(accounts);
}

// 其余回调：校验失败后一律不转发；否则原样转发给外层
#define TS_FORWARD(CALL)                     \
  do {                                       \
    if (!rejected_ && outer_ != nullptr) {   \
      outer_->CALL;                          \
    }                                        \
  } while (false)

void AccountVerifiedBroker::OnConnected() { TS_FORWARD(OnConnected()); }
void AccountVerifiedBroker::OnConnectionClosed() {
  verified_ = false;
  TS_FORWARD(OnConnectionClosed());
}
void AccountVerifiedBroker::OnNextValidId(OrderId id) { TS_FORWARD(OnNextValidId(id)); }
void AccountVerifiedBroker::OnOrderStatus(const BrokerOrderStatus& status) { TS_FORWARD(OnOrderStatus(status)); }
void AccountVerifiedBroker::OnOpenOrder(const BrokerOpenOrder& order) { TS_FORWARD(OnOpenOrder(order)); }
void AccountVerifiedBroker::OnOpenOrderEnd() { TS_FORWARD(OnOpenOrderEnd()); }
void AccountVerifiedBroker::OnExecution(const ExecutionReport& exec) { TS_FORWARD(OnExecution(exec)); }
void AccountVerifiedBroker::OnExecutionsEnd(std::int64_t reqId) { TS_FORWARD(OnExecutionsEnd(reqId)); }
void AccountVerifiedBroker::OnCommission(const CommissionReport& report) { TS_FORWARD(OnCommission(report)); }
void AccountVerifiedBroker::OnPosition(const BrokerPosition& position) { TS_FORWARD(OnPosition(position)); }
void AccountVerifiedBroker::OnPositionEnd() { TS_FORWARD(OnPositionEnd()); }
void AccountVerifiedBroker::OnError(const BrokerError& error) { TS_FORWARD(OnError(error)); }
void AccountVerifiedBroker::OnCurrentTime(TimestampUtc brokerTime) { TS_FORWARD(OnCurrentTime(brokerTime)); }
#undef TS_FORWARD

// ======================= OrderEntryGuardBroker（CON-08）=======================
OrderEntryGuardBroker::OrderEntryGuardBroker(IBroker& inner) : inner_(inner) {}
bool OrderEntryGuardBroker::OrderEntryEnabled() noexcept { return OrderEntryCompiledIn(); }
void OrderEntryGuardBroker::SetListener(IBrokerListener* listener) { inner_.SetListener(listener); }
Status OrderEntryGuardBroker::Connect(const BrokerConnectParams& params) { return inner_.Connect(params); }
void OrderEntryGuardBroker::Disconnect() { inner_.Disconnect(); }
bool OrderEntryGuardBroker::IsConnected() const { return inner_.IsConnected(); }

#if TS_ORDER_ENTRY_ENABLED
// P3a 起（CON-08 解禁后）的构建：转发给内层
Status OrderEntryGuardBroker::PlaceOrder(const OrderRequest& order) { return inner_.PlaceOrder(order); }
Status OrderEntryGuardBroker::ModifyOrder(const OrderRequest& order) { return inner_.ModifyOrder(order); }
Status OrderEntryGuardBroker::CancelOrder(OrderId orderId) { return inner_.CancelOrder(orderId); }
#else
// P0–P2 构建（TS_ORDER_ENTRY_ENABLED=OFF）：下单 / 改单 / 撤单直接返回 ORDER_DISABLED，不调用内层（CON-08.AC1/AC2）
namespace {
Error Disabled() { return MakeError(ErrorCode::OrderDisabled, "ORDER_DISABLED: order entry is compiled out in this build (CON-08)"); }
}  // namespace
Status OrderEntryGuardBroker::PlaceOrder(const OrderRequest& /*order*/) { return Disabled(); }
Status OrderEntryGuardBroker::ModifyOrder(const OrderRequest& /*order*/) { return Disabled(); }
Status OrderEntryGuardBroker::CancelOrder(OrderId /*orderId*/) { return Disabled(); }
#endif

Status OrderEntryGuardBroker::RequestOpenOrders() { return inner_.RequestOpenOrders(); }
Status OrderEntryGuardBroker::RequestExecutions(std::int64_t reqId, const ExecutionFilter& filter) {
  return inner_.RequestExecutions(reqId, filter);
}
Status OrderEntryGuardBroker::RequestPositions() { return inner_.RequestPositions(); }
Status OrderEntryGuardBroker::RequestCurrentTime() { return inner_.RequestCurrentTime(); }

}  // namespace ts::app
