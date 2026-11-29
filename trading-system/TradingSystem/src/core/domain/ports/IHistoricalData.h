#pragma once
/// @file IHistoricalData.h
/// @brief 历史 K 线接口（ARC-02、ARC-03 时间格式、DAT-02..06）。
///
/// ARC-03：适配层请求历史数据一律用 formatDate=2（时间戳），endDateTime 中显式写时区 US/Eastern；
/// 日线日期按美东交易日解释；入库前统一转 UTC。只取 RTH、TRADES 类型（DAT-02）。请求经全局限速器（DAT-06、OMS-05）。
/// 真实实现：TradingInfra（P1b）；Fake：tests/fakes/FakeHistoricalData.h。

#include <cstdint>
#include <string>
#include <vector>

#include "domain/common/Result.h"
#include "domain/instrument/Instrument.h"
#include "domain/numeric/FixedPoint.h"
#include "domain/time/Time.h"

namespace ts {

enum class BarSize : std::uint8_t { Minute1, Minute5, Day1, Week1, Month1 };

/// @brief 一根 K 线（TD-BAR-01 的行与之对应）。
struct Bar {
  InstrumentId instrument{};
  BarSize size{BarSize::Minute1};
  TimestampUtc start{};        ///< K 线开始时刻（UTC）
  Price open{}, high{}, low{}, close{};
  Quantity volume{};
  friend bool operator==(const Bar&, const Bar&) = default;
};

struct HistoricalRequest {
  std::int64_t reqId{0};
  InstrumentId instrument{};
  BarSize size{BarSize::Minute1};
  TimestampUtc endUtc{};       ///< 适配层转成 "yyyymmdd hh:mm:ss US/Eastern"
  std::string duration;        ///< IBKR durationStr，如 "1 D"
};

class IHistoricalDataListener {
 public:
  virtual ~IHistoricalDataListener() = default;
  virtual void OnBars(std::int64_t reqId, const std::vector<Bar>& bars, bool finished) = 0;
  virtual void OnHeadTimestamp(std::int64_t reqId, TimestampUtc earliest) = 0;
  virtual void OnHistoricalError(std::int64_t reqId, int code, const std::string& message) = 0;
};

class IHistoricalData {
 public:
  virtual ~IHistoricalData() = default;
  virtual void SetListener(IHistoricalDataListener* listener) = 0;
  /// @return 失败：NotConnected、AccountNotVerified、InvalidArgument
  virtual Status RequestBars(const HistoricalRequest& request) = 0;
  /// @brief reqHeadTimestamp（DAT-03）。@return 失败同上
  virtual Status RequestHeadTimestamp(std::int64_t reqId, const Instrument& instrument) = 0;
  virtual Status Cancel(std::int64_t reqId) = 0;
};

}  // namespace ts
