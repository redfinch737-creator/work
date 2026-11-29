#include "FakeMarketData.h"

#include "domain/common/Stub.h"

namespace ts::fakes {

// P0 空实现
FakeMarketData::FakeMarketData(FakeClock& clock, FaultRegistry* faults) : clock_(clock), faults_(faults) {}
void FakeMarketData::SetListener(IMarketDataListener* listener) { listener_ = listener; }
Status FakeMarketData::SetMarketDataType(int /*type*/) { TS_NOT_IMPLEMENTED(); }
Result<SubscriptionId> FakeMarketData::SubscribeQuotes(const Instrument& /*instrument*/) { TS_NOT_IMPLEMENTED(); }
Result<SubscriptionId> FakeMarketData::SubscribeRealtimeBars(const Instrument& /*instrument*/) { TS_NOT_IMPLEMENTED(); }
Status FakeMarketData::Unsubscribe(SubscriptionId /*id*/) { TS_NOT_IMPLEMENTED(); }
void FakeMarketData::InjectQuote(SubscriptionId /*id*/, const QuoteTick& /*tick*/) {}
void FakeMarketData::InjectRealtimeBar(SubscriptionId /*id*/, const RealtimeBar5s& /*bar*/) {}
void FakeMarketData::InjectMarketDataType(SubscriptionId /*id*/, MarketDataStatus /*status*/) {}
void FakeMarketData::InjectError(SubscriptionId /*id*/, int /*code*/, const std::string& /*message*/) {}
std::size_t FakeMarketData::ActiveSubscriptions() const noexcept { return subscriptions_.size(); }
std::size_t FakeMarketData::SubscribeRequestCount() const noexcept { return subscribeRequests_; }
std::vector<int> FakeMarketData::MarketDataTypeRequests() const { return typeRequests_; }

}  // namespace ts::fakes
