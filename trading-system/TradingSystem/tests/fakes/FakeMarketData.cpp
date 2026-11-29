#include "FakeMarketData.h"

namespace ts::fakes {

FakeMarketData::FakeMarketData(FakeClock& /*clock*/, FaultRegistry* /*faults*/) {}

void FakeMarketData::SetListener(IMarketDataListener* listener) { listener_ = listener; }

Status FakeMarketData::SetMarketDataType(int type) {
  typeRequests_.push_back(type);
  return OkStatus();
}

Result<SubscriptionId> FakeMarketData::SubscribeQuotes(const Instrument& instrument) {
  ++subscribeRequests_;
  const SubscriptionId id = nextId_++;
  subscriptions_[id] = instrument.id;
  return id;
}

Result<SubscriptionId> FakeMarketData::SubscribeRealtimeBars(const Instrument& instrument) {
  ++subscribeRequests_;
  const SubscriptionId id = nextId_++;
  subscriptions_[id] = instrument.id;
  return id;
}

Status FakeMarketData::Unsubscribe(SubscriptionId id) {
  if (subscriptions_.erase(id) == 0) return MakeError(ErrorCode::NotFound, "FakeMarketData: unknown subscription");
  return OkStatus();
}

// 直接注入：同步回调监听器，不经时钟、不受故障注入点影响（06 第二轮 Fake 约定补充）
void FakeMarketData::InjectQuote(SubscriptionId id, const QuoteTick& tick) {
  if (listener_ != nullptr) listener_->OnQuote(id, tick);
}
void FakeMarketData::InjectRealtimeBar(SubscriptionId id, const RealtimeBar5s& bar) {
  if (listener_ != nullptr) listener_->OnRealtimeBar(id, bar);
}
void FakeMarketData::InjectMarketDataType(SubscriptionId id, MarketDataStatus status) {
  if (listener_ != nullptr) listener_->OnMarketDataType(id, status);
}
void FakeMarketData::InjectError(SubscriptionId id, int code, const std::string& message) {
  if (listener_ != nullptr) listener_->OnMarketDataError(id, code, message);
}

std::size_t FakeMarketData::ActiveSubscriptions() const noexcept { return subscriptions_.size(); }
std::size_t FakeMarketData::SubscribeRequestCount() const noexcept { return subscribeRequests_; }
std::vector<int> FakeMarketData::MarketDataTypeRequests() const { return typeRequests_; }

}  // namespace ts::fakes
