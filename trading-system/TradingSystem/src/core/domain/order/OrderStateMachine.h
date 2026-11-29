#pragma once
/// @file OrderStateMachine.h
/// @brief 本地订单状态机，严格按规格书 §4.4 订单状态转换表（OMS-02）。
///
/// 状态说明（§4.4）：Created = 本地已落盘、尚未发给券商；Unknown = 本地超时无回报，正在查询。
/// **工作状态** = ApiPending、PendingSubmit、PreSubmitted、Submitted。**终态** = Filled、Cancelled、ApiCancelled、Inactive。
/// WarnState 不是独立状态，只给当前状态加警告标记。部分成交 = 工作状态 + 已成交量 > 0（IBKR 没有"部分成交"状态）。
/// 成交数量以 execDetails 为准，orderStatus 只用于状态显示。
///
/// 纳入 P0 的理由：v1.0 决策（01-requirements-clarification-v1.0.md "P0 骨架"）把订单状态机列入 P0；它是纯逻辑，
/// 且 Fake 券商回放 TD-IB 序列（TST-08）需要它来判定"期望的系统最终状态"。OMS-02 的验收仍在 P3a。
///
/// 设计：OrderStateMachine::Apply 是纯函数——输入"当前订单记录 + 一个输入事件"，输出"新记录 + 要执行的动作列表 + 命中的表格行号"。
/// 执行动作（启动计时器、主动查询、记账、告警……）由 P3a 的 OMS 完成，本模块不调用任何接口。
/// 表中未列出的 (状态, 输入) 组合见 06 Q-19、C-02：成交永不丢（记账 + 告警，累计 = 订单量转 Filled，行号 10）；工作状态收到非收盘
/// Cancelled = 券商主动撤单（行号 13 + 告警）；PreCancelled 撤单被拒 = 第 15 行；Unknown 收到任一状态 = 第 7 行（ApiCancelled → 17、
/// Inactive / 拒单 → 18）；第 17、18 行不含 Created；离开 Unknown 一律附加 UnblockSymbolAutoOrders；其余表外组合 = 非法转换（状态不变、告警）。

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "domain/common/Result.h"
#include "domain/order/OrderTypes.h"

namespace ts {

/// @brief 订单状态（§4.4 / OMS-02）。
enum class OrderStatus : std::uint8_t {
  Created,
  ApiPending,
  PendingSubmit,
  PreSubmitted,
  Submitted,
  PendingCancel,
  PreCancelled,
  ApiCancelled,
  Cancelled,
  Filled,
  Inactive,
  Unknown,
};

std::string_view ToString(OrderStatus s) noexcept;
/// @brief "ApiPending" 等 IBKR 状态字符串 → 枚举（适配层与 TD-IB 解析用）。@return 失败：ParseError
Result<OrderStatus> ParseBrokerOrderStatus(std::string_view text);

/// @brief 工作状态 = ApiPending、PendingSubmit、PreSubmitted、Submitted（§4.4）。
bool IsWorking(OrderStatus s) noexcept;
/// @brief 终态 = Filled、Cancelled、ApiCancelled、Inactive（§4.4）。
bool IsTerminal(OrderStatus s) noexcept;

/// @brief 状态机输入事件的类别。
enum class OrderInputKind : std::uint8_t {
  SendSucceeded,       ///< 调用下单接口返回（第 1 行）
  LocalAbort,          ///< 风控拒绝 / 限速队列作废 / 断线（CON-03）——仅 Created（第 2 行）
  BrokerStatus,        ///< orderStatus 回调（第 3、4、5、10、12、13、17、18(Inactive)、22、24、25、26 行）
  Execution,           ///< execDetails（第 9、10、14、23、27 行）
  ExecutionCorrection, ///< 成交更正（第 28 行）
  CancelRequested,     ///< 本系统发出撤单（第 11 行）
  CancelRejected,      ///< 撤单被拒的错误码（第 15 行）
  AckTimeout,          ///< PendingSubmit 10 秒无任何回报（第 6 行）
  CancelTimeout,       ///< PendingCancel 30 秒无回报（第 16 行）
  QueryResult,         ///< Unknown 期间主动查询的结果（第 7、8 行）
  BrokerReject,        ///< 券商拒单错误码（第 18 行）
  Warning,             ///< WarnState 或警告类错误码（第 19 行）
  ParamsChanged,       ///< openOrder / orderStatus 中参数变化（第 20 行）
  SocketDisconnected,  ///< socket 断线（第 21 行）
};

/// @brief 一个输入事件。只填与 kind 相关的字段。
struct OrderInput {
  OrderInputKind kind{OrderInputKind::BrokerStatus};
  std::optional<OrderStatus> brokerStatus;   ///< BrokerStatus；CancelRejected 时为"券商最新状态"（第 15 行）；QueryResult 找到时为查询到的状态
  std::optional<Quantity> brokerFilledQty;   ///< orderStatus 中的累计成交量（只作参考，第 10 行"或 orderStatus = Filled"）
  std::optional<ExecutionReport> execution;  ///< Execution / ExecutionCorrection
  bool queryFound{false};                    ///< QueryResult：是否在未成交订单或当日成交中找到该单
  int queryAttempt{0};                       ///< QueryResult：第几次查询（1 或 2，第 8 行"间隔 10 秒查询 2 次"）
  std::optional<BrokerOrderParams> newParams;///< ParamsChanged
  int errorCode{0};                          ///< BrokerReject / CancelRejected / Warning 的 IBKR 错误码
  bool atSessionClose{false};                ///< BrokerStatus=Cancelled 时：是否为 DAY 单在收盘时被券商自动撤销（第 22 行；06 Q-19#6：DAY 单、本系统未撤、时刻 ≥ 当日实际收盘，三者同时成立才为 true，由 OMS 判定）
};

/// @brief 状态机输出的动作（由 OMS 执行）。
enum class OrderAction : std::uint8_t {
  StartAckTimer,              ///< 第 1 行：启动 10 秒回报计时
  StopAckTimer,               ///< 第 4、5 行
  StartCancelTimer,           ///< 第 11 行：启动 30 秒撤单计时
  QueryOpenOrdersAndExecutions,///< 第 6、16 行：主动查询未成交订单与当日成交
  BlockSymbolAutoOrders,      ///< 第 6 行：该标的禁止新自动单
  UnblockSymbolAutoOrders,    ///< 第 7、8 行：解除禁令
  BookExecution,              ///< 第 9、10、14、23 行：记账、归层、调整保护单（§4.1）
  ReplaceExecution,           ///< 第 28 行：替换原成交记录并保留原值
  MarkPlanItemFailed,         ///< 第 2、8、18 行
  MarkPlanItemDone,           ///< 第 10 行
  UpdatePlanRemaining,        ///< 第 13、17、22、23 行
  RestoreProtectiveQty,       ///< 第 13、17、18 行：未成交部分加回保护单（若为卖单）
  Alert,                      ///< 第 8、18、19、20(超限)、23、24、25 行及非法转换
  AddWarningFlag,             ///< 第 19 行
  RecordNewParams,            ///< 第 20 行：记录新参数、不改回
  MarkPendingVerification,    ///< 第 21 行：标记"待核实"
  Log,                        ///< 第 2、15 行等：只记日志
  IgnoreDuplicate,            ///< 第 26、27 行：幂等忽略
};

std::string_view ToString(OrderAction a) noexcept;

/// @brief 本地订单记录（状态机的状态）。
struct OrderRecord {
  OrderId orderId{0};
  InstrumentId instrument{};
  Side side{Side::Buy};
  OrderSource source{OrderSource::Auto};
  Quantity totalQty{};
  Quantity filledQty{};                 ///< 以 execDetails 累计（OMS-02）
  OrderStatus status{OrderStatus::Created};
  bool warning{false};                  ///< WarnState 标记（第 19 行）
  bool pendingVerification{false};      ///< "待核实"（第 21 行）
  BrokerOrderParams params{};           ///< 当前参数（含券商改动后的，第 20 行）
  std::optional<std::int64_t> permId;
  std::map<std::string, ExecutionReport> executions;  ///< 按 execId（OMS-03 去重）
  std::map<std::string, ExecutionReport> supersededExecutions;  ///< 被更正替换的原值（第 28 行"保留原值"）
};

/// @brief 一次转换的结果。
struct TransitionResult {
  OrderStatus from{OrderStatus::Created};
  OrderStatus to{OrderStatus::Created};
  int tableRow{0};        ///< 命中的 §4.4 表格行号（1–29）；0 = 表外：legal = true 为 Q-19 例外，legal = false 为非法（06 C-02）
  bool legal{true};       ///< false = 非法转换（第 25 行或未列出组合），状态不变
  std::vector<OrderAction> actions;  ///< 按执行顺序
  std::string alertText;  ///< actions 含 Alert 时的告警内容
};

/// @brief §4.4 状态机。
/// @req OMS-02（P3a 验收 T-OMS-02-01..32）, §4.4 第 1–29 行 @ex EX-OD-01..08, EX-AD-09（P3a/P3b 验收）
class OrderStateMachine {
 public:
  /// @brief 对订单记录应用一个输入。成功时 record 被更新为新状态（非法转换时 record 不变，仅返回告警动作）。
  /// @return 失败：IllegalOrderInput（输入本身不合法：缺必要字段、成交 orderId 与记录不符、成交股数 ≤ 0、
  ///         累计成交超过订单量）。失败时 record 不变。
  static Result<TransitionResult> Apply(OrderRecord& record, const OrderInput& input);

  /// @brief §4.4 第 29 行：某标的存在 Unknown 状态订单时，拒绝该标的的新自动单。
  /// @param ordersOfSymbol 该标的的全部本地订单
  /// @return 成功 = 允许；失败：OrderStateUnknown（ORDER_STATE_UNKNOWN）
  static Status CheckNewAutoOrderAllowed(const std::vector<OrderRecord>& ordersOfSymbol);
};

}  // namespace ts
