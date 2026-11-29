#pragma once
/// @file IbErrorCodes.h
/// @brief IBKR 错误码表（ARC-07④）：错误码 → 类别 → 处理动作。
///
/// 规则（ARC-07④）：类别 = 连接 / 行情 / 拒单 / 限速 / 仅提示；2104、2106、2158 归为"仅提示"。
/// ARC-07.AC1：错误码表覆盖本文出现的全部错误码，每个码一个测试。规格书中出现的码：
///   100（超速，OMS-05）、162（历史数据，含 pacing 字样时为限速，DAT-06）、326（clientId 被占用，CON-02）、
///   354（无行情订阅，CON-07）、502 / 504（socket 断开 / 未连接，CON-02）、1100（TWS 与券商断开）、1101（恢复，数据丢失）、
///   1102（恢复，数据保留）、1300（TWS 改端口）、2104 / 2106 / 2158（仅提示）、2110（TWS 与券商断开，同 1100）、
///   10197（竞争会话，CON-07）。
/// "券商拒单错误码"（§4.4 第 18 行）、"撤单被拒的错误码"（第 15 行）与"警告类错误码"（第 19 行）的取值见 06 Q-20、IR-04：
///   拒单 201 / 203 / 110 → {OrderReject, OrderInactiveAndAlert}；撤单被拒 161 / 10148 / 10147 → {CancelReject, UseLatestBrokerStatusLogOnly}；
///   警告 399 / 2102 / 2109 / 2137 → {OrderWarning, WarnFlagAndAlert}；202（随撤单出现）→ {InfoOnly, LogOnly}。
/// 表外错误码（06 Q-20）：{Unknown, LogAndAlert}，只记日志并告警，**不改变任何订单状态**。
/// 162（06 Q-20）：消息含 "pacing"（不区分大小写）→ {Pacing, ThrottleBackoff}；否则 {MarketData, HistoricalDataError}。

#include <cstdint>
#include <span>
#include <string_view>

namespace ts {

enum class IbErrorCategory : std::uint8_t {
  Connection,   ///< 连接
  MarketData,   ///< 行情
  OrderReject,  ///< 拒单
  Pacing,       ///< 限速
  InfoOnly,     ///< 仅提示
  Unknown,      ///< 表外错误码（06 Q-20：只记日志并告警）
  CancelReject, ///< 撤单被拒（§4.4 第 15 行；06 IR-04，追加在末尾）
  OrderWarning, ///< 订单警告（§4.4 第 19 行；06 IR-04，追加在末尾）
};

enum class IbErrorAction : std::uint8_t {
  SocketDisconnectedReconnectLater,  ///< 502/504：暂停自动交易；300 秒后重连（CON-02 第 1 行）
  BrokerLinkLostWait,                ///< 1100/2110：暂停自动交易；不断开 socket，等待恢复（CON-02 第 2 行）
  RestoredResubscribeAndReconcile,   ///< 1101：经限速器重新订阅全部行情，然后对账（CON-02 第 3 行）
  RestoredReconcile,                 ///< 1102：对账（CON-02 第 4 行）
  RetrySameClientIdAfter30s,         ///< 326：30 秒后用同一 clientId 重试并提示（CON-02 第 5 行）
  ReconnectNewPortAndAlert,          ///< 1300：按新端口重连并告警（CON-02 第 6 行）
  MarkNoSubscription,                ///< 354：行情状态 = 无订阅，禁止自动交易（CON-07）
  MarkCompetingSession,              ///< 10197：行情状态 = 竞争会话，禁止自动交易（CON-07）
  ThrottleBackoff,                   ///< 100 / 162(pacing)：限速退避（OMS-05、DAT-06）
  HistoricalDataError,               ///< 162（不含 pacing）：历史数据错误，按 DAT-03/04 处理
  LogOnly,                           ///< 2104/2106/2158：只记日志
  LogAndAlert,                       ///< 表外错误码：记日志 + 告警，不改变订单状态（06 Q-20）
  OrderInactiveAndAlert,             ///< 201/203/110：订单 → Inactive、告警（§4.4 第 18 行；06 IR-04）
  UseLatestBrokerStatusLogOnly,      ///< 161/10148/10147：以券商最新状态为准、只记录（§4.4 第 15 行；06 IR-04）
  WarnFlagAndAlert,                  ///< 399/2102/2109/2137：加警告标记、告警（§4.4 第 19 行；06 IR-04）
};

struct IbErrorInfo {
  int code{0};
  IbErrorCategory category{IbErrorCategory::Unknown};
  IbErrorAction action{IbErrorAction::LogAndAlert};
  std::string_view meaning;  ///< 简短说明
  std::string_view specRef;  ///< 规格书出处，如 "CON-02"
};

/// @brief 按错误码分类。162 需要看消息文本：含 "pacing"（不区分大小写）→ Pacing / ThrottleBackoff，否则 HistoricalDataError。
/// @return 表外错误码返回 {code, Unknown, LogAndAlert}。
/// @req ARC-07④, ARC-07.AC1
IbErrorInfo ClassifyIbError(int code, std::string_view message = {});

/// @brief 表中全部已知错误码（测试遍历用：每个码一个测试）。
std::span<const IbErrorInfo> KnownIbErrors() noexcept;

}  // namespace ts
