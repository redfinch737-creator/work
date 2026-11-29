#pragma once
/// @file MarketDataLineAllocator.h
/// @brief 行情线分配器（ARC-07⑥ 公共模块；规则在 DAT-12，验收在 P1b）。
///
/// P0 只定义接口与骨架；测试 T-DAT-12-01..02 在 P1b。
/// 规则（DAT-12）：额度为配置项（默认 80）。按优先级分配：① 有在途订单或已开启自动策略的持仓；② 其余持仓；
/// ③ 策略引用的指数 / ETF；④ 观察池。超额部分改为每 60 秒轮询快照并标注"轮询"，**轮询标的不得用于自动交易**。
/// 收到"已达最大行情数"错误时自动降低额度并告警。同一优先级内的顺序推迟到 P1b 前裁决（06 Q-25）。
/// **P0 不实现**（06 Q-25）：Allocate 返回空分配、ReduceBudget 返回 NotImplemented；P1b 实现并验收 DAT-12。

#include <cstdint>
#include <vector>

#include "domain/common/Result.h"
#include "domain/instrument/Instrument.h"

namespace ts {

enum class LinePriority : std::uint8_t {
  ActiveTradingPosition = 1,  ///< ① 有在途订单或已开启自动策略的持仓
  OtherPosition = 2,          ///< ② 其余持仓
  StrategyReference = 3,      ///< ③ 策略引用的指数 / ETF
  Watchlist = 4,              ///< ④ 观察池
};

struct LineRequest {
  InstrumentId instrument{};
  LinePriority priority{LinePriority::Watchlist};
};

struct LineAllocation {
  std::vector<InstrumentId> realtime;
  std::vector<InstrumentId> polling;  ///< 不得用于自动交易（RSK-08⑤）
};

/// @req DAT-12（P1b）, ARC-07⑥（P0 接口）
class MarketDataLineAllocator {
 public:
  explicit MarketDataLineAllocator(int budget);
  /// @brief 按优先级分配（同一标的多次出现取最高优先级）。
  [[nodiscard]] LineAllocation Allocate(const std::vector<LineRequest>& requests) const;
  /// @brief 收到"已达最大行情数"错误：额度降为 newBudget（< 当前额度）。@return 失败：InvalidArgument
  Status ReduceBudget(int newBudget);
  [[nodiscard]] int Budget() const noexcept;

 private:
  int budget_;
};

}  // namespace ts
