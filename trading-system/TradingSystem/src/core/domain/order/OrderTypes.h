#pragma once
/// @file OrderTypes.h
/// @brief 订单基础类型：本地订单号、来源码、订单类型、有效期、成交回报、orderRef 格式（OMS-01、OMS-04、ARC-08）。
///
/// OMS 本身在 P3a；P0 需要这些类型来定义 IBroker 接口、订单状态机（§4.4）、订单号分配（ARC-08③）与 Fake 券商。

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "domain/common/Result.h"
#include "domain/numeric/FixedPoint.h"
#include "domain/portfolio/PortfolioTypes.h"
#include "domain/time/Time.h"

namespace ts {

/// @brief 本地订单编号 = 发给 IBKR 的 orderId（ARC-08③：max(券商 nextValidId, 本地已用最大值 + 1)）。
using OrderId = std::int64_t;

/// @brief 指令来源码（OMS-01）。A = 策略自动，R = 再平衡，M = 本系统界面手动，P = 保护单，F = 日内回补义务单。
enum class OrderSource : char { Auto = 'A', Rebalance = 'R', Manual = 'M', Protective = 'P', IntradayObligation = 'F' };

/// @brief 来源的英文名（与枚举符号同名：Auto / Rebalance / Manual / Protective / IntradayObligation），
///        用于规范化账本导出的 source 列（06 C-03）。来源码字符（'R' 等）只用于 orderRef（OMS-04）。
std::string_view ToString(OrderSource s) noexcept;

/// @brief orderRef = "PPQ-{来源码}-{本地编号}"（OMS-04）。例：FormatOrderRef(Rebalance, 1234) = "PPQ-R-1234"。
std::string FormatOrderRef(OrderSource source, OrderId localId);

/// @brief 解析 orderRef。注意：带 PPQ- 前缀**不能**证明来源（LOG-02③、EX-SC-04），必须再与本地记录比对。
/// @return 失败：ParseError（不是本系统格式）
struct ParsedOrderRef { OrderSource source; OrderId localId; };
Result<ParsedOrderRef> ParseOrderRef(std::string_view orderRef);

enum class OrderType : std::uint8_t { Market, Limit, Stop, StopLimit, Trail };
enum class TimeInForce : std::uint8_t { Day, Gtc };

/// @brief 发给券商的订单参数（适配层负责转成 IBKR Order）。
struct OrderRequest {
  OrderId orderId{0};
  InstrumentId instrument{};
  Side side{Side::Buy};
  std::int64_t shares{0};      ///< 系统只下整数股（§4.1）
  OrderType type{OrderType::Limit};
  std::optional<Price> limitPrice;
  std::optional<Price> auxPrice;          ///< 止损价 / 跟踪金额
  std::optional<Ratio> trailingPercent;   ///< TRAIL 百分比（RSK-03，P4）
  TimeInForce tif{TimeInForce::Day};
  std::string orderRef;                   ///< FormatOrderRef 的结果
  std::string ocaGroup;                   ///< RSK-02 OCA 组（P3a），空 = 无
  std::string account;                    ///< 下单账户号（CON-04）
};

/// @brief 券商可能改动的订单参数（§4.4 第 20 行）。
struct BrokerOrderParams {
  std::int64_t totalShares{0};
  std::optional<Price> limitPrice;
  std::optional<Price> auxPrice;
  friend bool operator==(const BrokerOrderParams&, const BrokerOrderParams&) = default;
};

/// @brief 一笔成交回报（execDetails，适配层已转定点）。成交数量以 execDetails 为准（OMS-02）。
struct ExecutionReport {
  std::string execId;          ///< 去重键（OMS-03）
  OrderId orderId{0};
  std::optional<std::int64_t> permId;
  int clientId{0};
  std::string orderRef;
  InstrumentId instrument{};
  Side side{Side::Buy};
  Quantity shares{};           ///< 本笔成交股数（> 0）
  Price price{};
  TimestampUtc time{};         ///< 券商给的成交时间（§4.5 e：按成交时间归交易日）
  std::string account;
  std::optional<std::string> correctsExecId;  ///< 成交更正（RT-10）：被替换的原 execId
};

/// @brief 手续费回报（commissionReport），按 execId 关联（OMS-03，先到晚到均可）。
struct CommissionReport {
  std::string execId;
  Money commission{};
};

}  // namespace ts
