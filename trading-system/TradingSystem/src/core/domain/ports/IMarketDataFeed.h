#pragma once
/// @file IMarketDataFeed.h
/// @brief 实时行情接口（ARC-02、CON-07、DAT-13、DAT-15）。
///
/// 真实实现：TradingInfra（TWS reqMktData / reqRealTimeBars，P1a/P1b）；Fake：tests/fakes/FakeMarketData.h。
/// 连接后固定调用 SetMarketDataType(1)（只要实时，CON-07）。行情请求经全局限速器（OMS-05）。

#include <cstdint>
#include <optional>

#include "domain/common/Result.h"
#include "domain/instrument/Instrument.h"
#include "domain/numeric/FixedPoint.h"
#include "domain/pricing/PriceResolver.h"
#include "domain/time/Time.h"

namespace ts {

using SubscriptionId = std::int64_t;

/// @brief 一条报价更新（适配层已转定点；字段为空 = 本次未更新）。
struct QuoteTick {
  InstrumentId instrument{};
  std::optional<Price> bid;
  std::optional<Price> ask;
  std::optional<Price> last;
  std::optional<Quantity> lastSize;
  TimestampUtc time{};
};

/// @brief 5 秒实时 K 线（reqRealTimeBars，DAT-13）。
struct RealtimeBar5s {
  InstrumentId instrument{};
  TimestampUtc start{};
  Price open{}, high{}, low{}, close{};
  Quantity volume{};
};

class IMarketDataListener {
 public:
  virtual ~IMarketDataListener() = default;
  virtual void OnQuote(SubscriptionId id, const QuoteTick& tick) = 0;
  virtual void OnRealtimeBar(SubscriptionId id, const RealtimeBar5s& bar) = 0;
  /// @brief marketDataType 回调：1 实时 / 2 冻结 / 3 延迟 / 4 延迟冻结（CON-07）
  virtual void OnMarketDataType(SubscriptionId id, MarketDataStatus status) = 0;
  /// @brief 行情相关错误（354 无订阅、10197 竞争会话等）
  virtual void OnMarketDataError(SubscriptionId id, int code, const std::string& message) = 0;
};

class IMarketDataFeed {
 public:
  virtual ~IMarketDataFeed() = default;
  virtual void SetListener(IMarketDataListener* listener) = 0;
  /// @brief reqMarketDataType。@return 失败：NotConnected、AccountNotVerified
  virtual Status SetMarketDataType(int type) = 0;
  /// @brief 订阅报价。@return 订阅编号；失败：NotConnected、AccountNotVerified
  virtual Result<SubscriptionId> SubscribeQuotes(const Instrument& instrument) = 0;
  /// @brief 订阅 5 秒 K 线（TRADES）。@return 订阅编号；失败同上
  virtual Result<SubscriptionId> SubscribeRealtimeBars(const Instrument& instrument) = 0;
  virtual Status Unsubscribe(SubscriptionId id) = 0;
};

}  // namespace ts
