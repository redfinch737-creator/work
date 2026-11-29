#pragma once
/// @file PriceResolver.h
/// @brief 当前价口径（PF-08④）与行情状态。
///
/// 规则（PF-08④）：
/// - 当前价 = RTH 内最新成交价；无成交用买卖中间价（EX-MD-04）；
/// - 休市时用最近收盘价显示，**触发器不计算**，界面注明"休市，按收盘价"；
/// - 某标的行情过期时用上一个有效价显示并标黄，**含该标的的类别不做触发判断、不生成该标的订单**。
/// 过期判定本身（RSK-08：类型非实时、N 秒无更新、断线、清洗连续丢弃、轮询标的）在 P3a 实现；
/// P0 只接收"是否过期"的结论作为输入（QuoteState::stale）。

#include <optional>
#include <string>

#include "domain/common/Result.h"
#include "domain/numeric/FixedPoint.h"
#include "domain/time/Time.h"

namespace ts {

/// @brief 行情状态（CON-07；P1a 由行情适配器维护）。
enum class MarketDataStatus {
  Realtime,          ///< marketDataType = 1
  Frozen,            ///< 2
  Delayed,           ///< 3
  DelayedFrozen,     ///< 4
  NoSubscription,    ///< 错误码 354
  CompetingSession,  ///< 错误码 10197
  Polling,           ///< DAT-12 超出行情线额度的轮询标的
};

/// @brief 一个标的的最新行情（适配层已转为定点）。
struct QuoteState {
  std::optional<Price> lastTrade;      ///< RTH 内最新成交价（当天无成交为空）
  std::optional<Price> bid;
  std::optional<Price> ask;
  std::optional<Price> lastClose;      ///< 最近一个交易日收盘价
  std::optional<Price> lastValid;      ///< 上一个有效价（过期时显示用）
  MarketDataStatus status{MarketDataStatus::Realtime};
  bool stale{false};                   ///< RSK-08 结论（P0 由调用方 / 测试给出）
  TimestampUtc lastUpdate{};
};

/// @brief 当前价的来源。
enum class PriceBasis {
  LastTrade,        ///< 最新成交价
  MidQuote,         ///< (bid + ask) / 2，四舍五入远离零到 10⁻⁴
  LastClose,        ///< 休市，按收盘价
  LastValidStale,   ///< 过期，用上一个有效价（标黄）
};

struct ResolvedPrice {
  Price price{};
  PriceBasis basis{PriceBasis::LastTrade};
  bool marketOpen{true};
  bool stale{false};
  bool usableForTriggers{true};  ///< PF-08④：休市或过期为 false
  bool usableForOrders{true};    ///< PF-08④ / RSK-08：过期为 false；休市为 false
  std::string displayNote;       ///< "休市，按收盘价" / "行情过期" 等（UI-02/07 使用）
};

/// @brief 按 PF-08④ 确定当前价。
/// @param marketOpen 当前是否在 RTH 内（由 ITradingCalendar::IsWithinRth 给出）
/// @return 失败：StalePrice（所需的价格字段都缺失，例如休市但无收盘价、过期但无上一个有效价、开市但既无成交也无完整买卖价）
/// @req PF-08④, PF-08.AC3 @ex EX-MD-04
Result<ResolvedPrice> ResolveCurrentPrice(const QuoteState& quote, bool marketOpen);

}  // namespace ts
