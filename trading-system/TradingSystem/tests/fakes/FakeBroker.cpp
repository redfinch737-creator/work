#include "FakeBroker.h"

#include <algorithm>
#include <utility>

#include "domain/account/AccountMode.h"

namespace ts::fakes {

namespace {

using nlohmann::json;

/// 字段转换失败时抛出，由 LoadScript 转成 InvalidArgument（仅测试支撑代码内部使用）。
struct FieldError {
  std::string what;
};

std::string Text(const json& f, const char* key, std::string fallback = {}) {
  if (!f.contains(key)) return fallback;
  const json& v = f.at(key);
  if (v.is_string()) return v.get<std::string>();
  if (v.is_number_integer()) return std::to_string(v.get<std::int64_t>());
  throw FieldError{std::string("field ") + key + " must be a string"};
}

std::int64_t Int(const json& f, const char* key, std::int64_t fallback = 0) {
  if (!f.contains(key)) return fallback;
  const json& v = f.at(key);
  if (v.is_number_integer()) return v.get<std::int64_t>();
  if (v.is_string()) {
    try {
      return std::stoll(v.get<std::string>());
    } catch (...) {
    }
  }
  throw FieldError{std::string("field ") + key + " must be an integer"};
}

template <class F>
F Decimal(const json& f, const char* key) {
  const auto r = F::Parse(Text(f, key, "0"));
  if (!r) throw FieldError{std::string("field ") + key + " is not a decimal"};
  return r.value();
}

template <class F>
std::optional<F> OptDecimal(const json& f, const char* key) {
  if (!f.contains(key)) return std::nullopt;
  return Decimal<F>(f, key);
}

OrderStatus StatusField(const json& f) {
  const auto s = ParseBrokerOrderStatus(Text(f, "status"));
  if (!s) throw FieldError{"bad orderStatus.status"};
  return s.value();
}

Side SideOf(const json& f) {
  const std::string s = Text(f, "side", "BOT");
  if (s == "BOT" || s == "BUY") return Side::Buy;
  if (s == "SLD" || s == "SELL") return Side::Sell;
  throw FieldError{"bad side " + s};
}

TimestampUtc TimeOf(const json& f, const char* key) {
  const auto t = ParseIso8601Utc(Text(f, key));
  if (!t) throw FieldError{std::string("bad time field ") + key};
  return t.value();
}

std::optional<std::int64_t> OptInt(const json& f, const char* key) {
  if (!f.contains(key)) return std::nullopt;
  return Int(f, key);
}

}  // namespace

FakeBroker::FakeBroker(FakeClock& clock, FaultRegistry* faults) : clock_(clock), faults_(faults) {}

// ---------------------------------------------------------------- 请求
void FakeBroker::Record(RecordedBrokerRequest r) {
  r.at = clock_.NowUtc();
  requests_.push_back(std::move(r));
}

Status FakeBroker::ConnectedOrError() const {
  if (!connected_) return MakeError(ErrorCode::NotConnected, "FakeBroker: not connected");
  return OkStatus();
}

void FakeBroker::SetListener(IBrokerListener* listener) { listener_ = listener; }

Status FakeBroker::Connect(const BrokerConnectParams& params) {
  RecordedBrokerRequest r;
  r.kind = BrokerRequestKind::Connect;
  r.connect = params;
  Record(std::move(r));
  if (failNextConnect_) {
    const int code = *failNextConnect_;
    failNextConnect_.reset();
    clock_.ScheduleAt(clock_.NowUtc(), [this, code](TimerId, TimestampUtc) {
      if (listener_ != nullptr) listener_->OnError(BrokerError{-1, code, "Couldn't connect to TWS (injected)"});
    });
    return MakeError(ErrorCode::IoError, "FakeBroker: injected connect failure");
  }
  connected_ = true;
  if (!scriptLoaded_ && autoHandshake_) {
    clock_.ScheduleAt(clock_.NowUtc(), [this](TimerId, TimestampUtc) {
      if (listener_ == nullptr) return;
      listener_->OnConnected();
      listener_->OnNextValidId(handshakeNextValidId_);
      listener_->OnManagedAccounts(handshakeAccounts_);
    });
  }
  OnRequest("connect", nullptr);
  return OkStatus();
}

void FakeBroker::Disconnect() {
  RecordedBrokerRequest r;
  r.kind = BrokerRequestKind::Disconnect;
  Record(std::move(r));
  connected_ = false;
}

bool FakeBroker::IsConnected() const { return connected_; }

Status FakeBroker::PlaceOrder(const OrderRequest& order) {
  RecordedBrokerRequest r;
  r.kind = BrokerRequestKind::PlaceOrder;
  r.order = order;
  Record(std::move(r));
  if (auto s = ConnectedOrError(); !s) return s;
  const bool dropAck = faults_ != nullptr && faults_->Hit(fault::kBrokerDropAck);
  std::vector<std::string> droppedExecIds;
  const OrderId id = order.orderId;
  OnRequest("placeOrder", [&](const PreparedStep& st) {
    if (!dropAck) return false;
    if (st.orderId == id) {
      if (st.execId) droppedExecIds.push_back(*st.execId);
      return true;
    }
    return st.callback == "commissionReport" && st.execId &&
           std::find(droppedExecIds.begin(), droppedExecIds.end(), *st.execId) != droppedExecIds.end();
  });
  if (faults_ != nullptr && faults_->Hit(fault::kBrokerDisconnectAfterPlace)) {
    clock_.ScheduleAt(clock_.NowUtc(), [this](TimerId, TimestampUtc) {
      connected_ = false;
      if (listener_ != nullptr) listener_->OnConnectionClosed();
    });
  }
  return OkStatus();
}

Status FakeBroker::ModifyOrder(const OrderRequest& order) {
  RecordedBrokerRequest r;
  r.kind = BrokerRequestKind::ModifyOrder;
  r.order = order;
  Record(std::move(r));
  if (auto s = ConnectedOrError(); !s) return s;
  OnRequest("modifyOrder", nullptr);
  return OkStatus();
}

Status FakeBroker::CancelOrder(OrderId orderId) {
  RecordedBrokerRequest r;
  r.kind = BrokerRequestKind::CancelOrder;
  r.orderId = orderId;
  Record(std::move(r));
  if (auto s = ConnectedOrError(); !s) return s;
  const bool drop = faults_ != nullptr && faults_->Hit(fault::kBrokerDropCancelAck);
  OnRequest("cancelOrder", [&](const PreparedStep& st) {
    return drop && st.orderId == orderId &&
           (st.callback == "orderStatus" || st.callback == "openOrder" || st.callback == "error");
  });
  return OkStatus();
}

Status FakeBroker::RequestOpenOrders() {
  Record(RecordedBrokerRequest{BrokerRequestKind::RequestOpenOrders, {}, std::nullopt, std::nullopt, std::nullopt});
  if (auto s = ConnectedOrError(); !s) return s;
  OnRequest("reqOpenOrders", nullptr);
  return OkStatus();
}

Status FakeBroker::RequestExecutions(std::int64_t /*reqId*/, const ExecutionFilter& /*filter*/) {
  Record(RecordedBrokerRequest{BrokerRequestKind::RequestExecutions, {}, std::nullopt, std::nullopt, std::nullopt});
  if (auto s = ConnectedOrError(); !s) return s;
  OnRequest("reqExecutions", nullptr);
  return OkStatus();
}

Status FakeBroker::RequestPositions() {
  Record(RecordedBrokerRequest{BrokerRequestKind::RequestPositions, {}, std::nullopt, std::nullopt, std::nullopt});
  if (auto s = ConnectedOrError(); !s) return s;
  OnRequest("reqPositions", nullptr);
  return OkStatus();
}

Status FakeBroker::RequestCurrentTime() {
  Record(RecordedBrokerRequest{BrokerRequestKind::RequestCurrentTime, {}, std::nullopt, std::nullopt, std::nullopt});
  if (auto s = ConnectedOrError(); !s) return s;
  OnRequest("reqCurrentTime", nullptr);
  return OkStatus();
}

// ---------------------------------------------------------------- 握手设置
void FakeBroker::SetHandshake(OrderId nextValidId, std::vector<std::string> managedAccounts) {
  handshakeNextValidId_ = nextValidId;
  handshakeAccounts_ = std::move(managedAccounts);
}
void FakeBroker::SetAutoHandshake(bool enabled) noexcept { autoHandshake_ = enabled; }
void FakeBroker::FailNextConnect(int errorCode) { failNextConnect_ = errorCode; }

// ---------------------------------------------------------------- 脚本
Status FakeBroker::LoadScript(const TdIbScript& script) {
  std::vector<PreparedStep> prepared;
  try {
    for (const auto& st : script.steps) {
      PreparedStep p;
      p.callback = st.callback;
      p.tMs = st.tMs;
      p.anchor = st.afterRequest;
      p.anchorIndex = st.afterRequestIndex;
      const json& f = st.fields;
      const std::string& cb = st.callback;
      if (cb == "connectAck") {
        p.emit = [](IBrokerListener& l) { l.OnConnected(); };
      } else if (cb == "connectionClosed") {
        p.emit = [](IBrokerListener& l) { l.OnConnectionClosed(); };
      } else if (cb == "nextValidId") {
        const OrderId id = Int(f, "orderId");
        p.emit = [id](IBrokerListener& l) { l.OnNextValidId(id); };
      } else if (cb == "managedAccounts") {
        const auto accounts = SplitManagedAccounts(Text(f, "accounts"));
        p.emit = [accounts](IBrokerListener& l) { l.OnManagedAccounts(accounts); };
      } else if (cb == "orderStatus") {
        BrokerOrderStatus s;
        s.orderId = Int(f, "orderId");
        s.status = StatusField(f);
        s.filled = Decimal<Quantity>(f, "filled");
        s.remaining = Decimal<Quantity>(f, "remaining");
        s.avgFillPrice = OptDecimal<Price>(f, "avgFillPrice");
        s.permId = OptInt(f, "permId");
        s.clientId = static_cast<int>(Int(f, "clientId"));
        s.whyHeld = Text(f, "whyHeld");
        p.orderId = s.orderId;
        p.emit = [s](IBrokerListener& l) { l.OnOrderStatus(s); };
      } else if (cb == "openOrder") {
        BrokerOpenOrder o;
        o.orderId = Int(f, "orderId");
        o.clientId = static_cast<int>(Int(f, "clientId"));
        o.permId = OptInt(f, "permId");
        o.orderRef = Text(f, "orderRef");
        o.status = StatusField(f);
        o.order.orderId = o.orderId;
        o.order.instrument = InstrumentId{Int(f, "conId")};
        o.order.side = SideOf(f);
        o.order.shares = Int(f, "totalQuantity");
        o.order.limitPrice = OptDecimal<Price>(f, "lmtPrice");
        o.order.auxPrice = OptDecimal<Price>(f, "auxPrice");
        o.order.orderRef = o.orderRef;
        p.orderId = o.orderId;
        p.emit = [o](IBrokerListener& l) { l.OnOpenOrder(o); };
      } else if (cb == "openOrderEnd") {
        p.emit = [](IBrokerListener& l) { l.OnOpenOrderEnd(); };
      } else if (cb == "execDetails") {
        ExecutionReport e;
        e.execId = Text(f, "execId");
        e.orderId = Int(f, "orderId");
        e.permId = OptInt(f, "permId");
        e.clientId = static_cast<int>(Int(f, "clientId"));
        e.orderRef = Text(f, "orderRef");
        e.instrument = InstrumentId{Int(f, "conId")};
        e.side = SideOf(f);
        e.shares = Decimal<Quantity>(f, "shares");
        e.price = Decimal<Price>(f, "price");
        e.time = TimeOf(f, "time");
        e.account = Text(f, "account");
        if (f.contains("correctsExecId")) e.correctsExecId = Text(f, "correctsExecId");
        p.orderId = e.orderId;
        p.execId = e.execId;
        p.emit = [e](IBrokerListener& l) { l.OnExecution(e); };
      } else if (cb == "execDetailsEnd") {
        const std::int64_t reqId = Int(f, "reqId");
        p.emit = [reqId](IBrokerListener& l) { l.OnExecutionsEnd(reqId); };
      } else if (cb == "commissionReport") {
        CommissionReport c;
        c.execId = Text(f, "execId");
        c.commission = Decimal<Money>(f, "commission");
        p.execId = c.execId;
        p.emit = [c](IBrokerListener& l) { l.OnCommission(c); };
      } else if (cb == "position") {
        BrokerPosition pos;
        pos.account = Text(f, "account");
        pos.instrument = InstrumentId{Int(f, "conId")};
        pos.shares = Decimal<Quantity>(f, "shares");
        pos.averageCost = OptDecimal<Price>(f, "avgCost");
        p.emit = [pos](IBrokerListener& l) { l.OnPosition(pos); };
      } else if (cb == "positionEnd") {
        p.emit = [](IBrokerListener& l) { l.OnPositionEnd(); };
      } else if (cb == "error") {
        const BrokerError e{Int(f, "id", -1), static_cast<int>(Int(f, "code")), Text(f, "message")};
        if (e.id >= 0) p.orderId = e.id;
        p.emit = [e](IBrokerListener& l) { l.OnError(e); };
      } else if (cb == "currentTime") {
        const TimestampUtc t = TimeOf(f, "time");
        p.emit = [t](IBrokerListener& l) { l.OnCurrentTime(t); };
      } else {
        // marketDataType / tickPrice 属于行情接口（IMarketDataFeed），IBrokerListener 无对应回调：回放时跳过
        p.emit = [](IBrokerListener&) {};
      }
      prepared.push_back(std::move(p));
    }
  } catch (const FieldError& e) {
    return MakeError(ErrorCode::InvalidArgument, "FakeBroker::LoadScript: " + e.what);
  }
  for (const auto& s : scheduled_) (void)clock_.Cancel(s.timer);
  scheduled_.clear();
  steps_ = std::move(prepared);
  consumed_ = 0;
  requestCounts_.clear();
  scriptLoaded_ = true;
  return OkStatus();
}

Status FakeBroker::StartScript() {
  if (!scriptLoaded_) return MakeError(ErrorCode::PreconditionFailed, "FakeBroker::StartScript: no script loaded");
  const TimestampUtc t0 = clock_.NowUtc();
  for (std::size_t i = 0; i < steps_.size(); ++i) {
    if (!steps_[i].anchor) ScheduleStep(i, t0 + Duration{steps_[i].tMs});
  }
  return OkStatus();
}

std::size_t FakeBroker::RemainingScriptSteps() const noexcept { return steps_.size() - consumed_; }

void FakeBroker::OnRequest(std::string_view anchorName, const std::function<bool(const PreparedStep&)>& drop) {
  if (!scriptLoaded_) return;
  const auto it = requestCounts_.find(anchorName);
  const int n = (it == requestCounts_.end() ? 0 : it->second) + 1;
  requestCounts_[std::string(anchorName)] = n;
  const TimestampUtc now = clock_.NowUtc();
  for (std::size_t i = 0; i < steps_.size(); ++i) {
    const PreparedStep& st = steps_[i];
    if (!st.anchor || *st.anchor != anchorName || st.anchorIndex != n) continue;
    if (drop && drop(st)) {
      ++consumed_;
      continue;
    }
    ScheduleStep(i, now + Duration{st.tMs});
  }
}

void FakeBroker::ScheduleStep(std::size_t step, TimestampUtc due) {
  Scheduled s;
  s.seq = nextSeq_++;
  s.due = due;
  s.step = step;
  const std::uint64_t seq = s.seq;
  s.timer = clock_.ScheduleAt(due, [this, seq](TimerId, TimestampUtc) { FireScheduled(seq); });
  const auto pos = std::upper_bound(scheduled_.begin(), scheduled_.end(), s, [](const Scheduled& a, const Scheduled& b) {
    return a.due < b.due || (a.due == b.due && a.seq < b.seq);
  });
  scheduled_.insert(pos, s);
}

void FakeBroker::FireScheduled(std::uint64_t seq) {
  const auto it = std::find_if(scheduled_.begin(), scheduled_.end(), [seq](const Scheduled& s) { return s.seq == seq; });
  if (it == scheduled_.end()) return;
  // kBrokerDelayNext：本步及其后全部已排定的步一起推迟（保持顺序，不产生乱序；约定 #5）
  if (faults_ != nullptr && faults_->IsEnabled(fault::kBrokerDelayNext)) {
    const Duration delay = faults_->Spec(fault::kBrokerDelayNext)->delay;
    if (faults_->Hit(fault::kBrokerDelayNext)) {
      std::vector<Scheduled> pending;
      pending.swap(scheduled_);
      for (const auto& s : pending) (void)clock_.Cancel(s.timer);  // 当前步的定时器已触发，Cancel 对它无效果
      for (const auto& s : pending) ScheduleStep(s.step, s.due + delay);
      return;
    }
  }
  // kBrokerReorderNext：与下一条已排定的步交换内容（时刻不变）；不足 2 步不生效、不消耗 Hit（约定 #3）
  const auto next = std::next(it);
  if (next != scheduled_.end() && faults_ != nullptr && faults_->Hit(fault::kBrokerReorderNext)) std::swap(it->step, next->step);
  const std::size_t step = it->step;
  scheduled_.erase(it);
  // kBrokerInjectError：同一时刻、紧挨在下一条回调之前插入 error（约定 #4）
  if (faults_ != nullptr && faults_->IsEnabled(fault::kBrokerInjectError)) {
    const int code = faults_->Spec(fault::kBrokerInjectError)->errorCode;
    if (faults_->Hit(fault::kBrokerInjectError) && listener_ != nullptr) {
      listener_->OnError(BrokerError{steps_[step].orderId.value_or(-1), code, "injected error"});
    }
  }
  Deliver(step);
}

void FakeBroker::Deliver(std::size_t step) {
  ++consumed_;
  const PreparedStep& st = steps_[step];
  if (st.callback == "connectAck") connected_ = true;
  if (st.callback == "connectionClosed") connected_ = false;
  if (listener_ == nullptr) return;
  st.emit(*listener_);
  // kBrokerDuplicateExec：下一条 execDetails 连发两次，内容完全相同（约定 #2）
  if (st.callback == "execDetails" && faults_ != nullptr && faults_->Hit(fault::kBrokerDuplicateExec)) st.emit(*listener_);
}

// ---------------------------------------------------------------- 直接注入（同步）
void FakeBroker::EmitConnected() {
  connected_ = true;
  if (listener_ != nullptr) listener_->OnConnected();
}
void FakeBroker::EmitConnectionClosed() {
  connected_ = false;
  if (listener_ != nullptr) listener_->OnConnectionClosed();
}
void FakeBroker::EmitNextValidId(OrderId id) {
  if (listener_ != nullptr) listener_->OnNextValidId(id);
}
void FakeBroker::EmitManagedAccounts(const std::vector<std::string>& accounts) {
  if (listener_ != nullptr) listener_->OnManagedAccounts(accounts);
}
void FakeBroker::EmitOrderStatus(const BrokerOrderStatus& status) {
  if (listener_ != nullptr) listener_->OnOrderStatus(status);
}
void FakeBroker::EmitOpenOrder(const BrokerOpenOrder& order) {
  if (listener_ != nullptr) listener_->OnOpenOrder(order);
}
void FakeBroker::EmitExecution(const ExecutionReport& exec) {
  if (listener_ != nullptr) listener_->OnExecution(exec);
}
void FakeBroker::EmitCommission(const CommissionReport& report) {
  if (listener_ != nullptr) listener_->OnCommission(report);
}
void FakeBroker::EmitPosition(const BrokerPosition& position) {
  if (listener_ != nullptr) listener_->OnPosition(position);
}
void FakeBroker::EmitError(const BrokerError& error) {
  if (listener_ != nullptr) listener_->OnError(error);
}

// ---------------------------------------------------------------- 请求记录
const std::vector<RecordedBrokerRequest>& FakeBroker::Requests() const noexcept { return requests_; }

std::size_t FakeBroker::CountRequests(BrokerRequestKind kind) const noexcept {
  return static_cast<std::size_t>(
      std::count_if(requests_.begin(), requests_.end(), [kind](const RecordedBrokerRequest& r) { return r.kind == kind; }));
}

std::size_t FakeBroker::OrderEntryRequestCount() const noexcept {
  return CountRequests(BrokerRequestKind::PlaceOrder) + CountRequests(BrokerRequestKind::ModifyOrder) +
         CountRequests(BrokerRequestKind::CancelOrder);
}

std::size_t FakeBroker::NonConnectionRequestCount() const noexcept {
  return requests_.size() - CountRequests(BrokerRequestKind::Connect) - CountRequests(BrokerRequestKind::Disconnect);
}

void FakeBroker::ClearRequests() noexcept { requests_.clear(); }

}  // namespace ts::fakes
