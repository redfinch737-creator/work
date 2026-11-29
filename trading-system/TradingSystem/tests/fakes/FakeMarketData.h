#pragma once
/// @file FakeMarketData.h
/// @brief Fake 实时行情（ARC-02、CON-07、DAT-15、RSK-08）：记录订阅请求；测试直接注入报价、行情类型与错误码。
///        注入是同步的（不经时钟、不受故障注入影响，06 第二轮 Fake 约定），因此构造参数 clock / faults 目前不使用（为 P1a 的定时轮询保留签名）。

#include <cstdint>
#include <map>
#include <vector>

#include "FakeClock.h"
#include "FaultRegistry.h"
#include "domain/ports/IMarketDataFeed.h"

namespace ts::fakes {

class FakeMarketData final : public IMarketDataFeed {
 public:
  explicit FakeMarketData(FakeClock& clock, FaultRegistry* faults = nullptr);

  void SetListener(IMarketDataListener* listener) override;
  Status SetMarketDataType(int type) override;
  Result<SubscriptionId> SubscribeQuotes(const Instrument& instrument) override;
  Result<SubscriptionId> SubscribeRealtimeBars(const Instrument& instrument) override;
  Status Unsubscribe(SubscriptionId id) override;

  // ---- 注入（立即回调监听器）----
  void InjectQuote(SubscriptionId id, const QuoteTick& tick);
  void InjectRealtimeBar(SubscriptionId id, const RealtimeBar5s& bar);
  void InjectMarketDataType(SubscriptionId id, MarketDataStatus status);
  void InjectError(SubscriptionId id, int code, const std::string& message);

  // ---- 观测 ----
  [[nodiscard]] std::size_t ActiveSubscriptions() const noexcept;
  [[nodiscard]] std::size_t SubscribeRequestCount() const noexcept;  ///< CON-02 1101 重订阅计数
  [[nodiscard]] std::vector<int> MarketDataTypeRequests() const;     ///< CON-07：应为 {1}

 private:
  IMarketDataListener* listener_{nullptr};
  SubscriptionId nextId_{1};
  std::map<SubscriptionId, InstrumentId> subscriptions_;
  std::size_t subscribeRequests_{0};
  std::vector<int> typeRequests_;
};

}  // namespace ts::fakes
