#pragma once
/// @file IntradayQuota.h
/// @brief 启动时确定当天的日内额度（PF-07.AC2、§4.5 d）。
///
/// 规则：
/// - PF-07：日内额度以前一交易日收盘后的持仓为准；开盘后才启动、拿不到前一日持仓时当天禁用日内层。
/// - §4.5 d：开盘后才启动、没有前一日持仓快照时，用券商返回的当前持仓减去当日已知成交推算；推算不了时当天禁用日内层。
/// - AS-01 / PF-14：在孟军确认账户类型前，日内层一律锁定为 0（配置 intradayLayerLocked = true）。

#include <optional>
#include <vector>

#include "domain/common/Result.h"
#include "domain/numeric/FixedPoint.h"
#include "domain/portfolio/PortfolioTypes.h"
#include "domain/time/Time.h"

namespace ts {

/// @brief 当日已知的一笔成交（用于从当前持仓反推前一日收盘持仓）。
struct KnownFillToday {
  InstrumentId instrument{};
  Side side{Side::Buy};
  Quantity qty{};
  Layer layer{Layer::Core};  ///< 归层结果
};

/// @brief 确定当天日内额度的输入。
struct IntradayQuotaInput {
  InstrumentId instrument{};
  bool intradayLayerLocked{true};                 ///< AS-01：锁定时额度恒为 0、日内层禁用
  bool startedAfterOpen{false};                   ///< 本次启动是否晚于当天开盘
  std::optional<Quantity> prevCloseIntradayShares;  ///< 前一交易日收盘后的 Intraday 层股数快照（本地持久化）
  std::optional<Quantity> configuredIntradayShares; ///< 层划分设定中的 Intraday 股数（PF-14）
  std::optional<Quantity> brokerCurrentShares;    ///< 券商返回的当前总持股（§4.5 d 推算用）
  std::vector<KnownFillToday> todaysFills;        ///< 当日已知成交（§4.5 d 推算用）
};

struct IntradayQuotaDecision {
  bool intradayEnabled{false};
  Quantity quota{};
  enum class Basis { Locked, PrevCloseSnapshot, InferredFromBrokerAndFills, Unavailable } basis{Basis::Locked};
};

/// @brief 确定当天日内额度与日内层是否启用。
/// @return 失败：InvalidArgument（输入互相矛盾，如推算结果为负）
/// @req PF-07, PF-07.AC2, §4.5 d @ex EX-AD-11（P4 验收，P0 只验 PF-07.AC2）
Result<IntradayQuotaDecision> DetermineIntradayQuota(const IntradayQuotaInput& input);

}  // namespace ts
