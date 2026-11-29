#pragma once
/// @file ErrorCode.h
/// @brief 全工程统一错误码。所有可预期的失败都通过 ts::Result<T> 携带一个 ErrorCode 返回（见 Result.h）。
///
/// 约定：
/// - 新增错误码只追加，不改已有数值（日志与测试会记录数值）。
/// - 拒单 / 计划原因等业务"原因代码"另有专门枚举（如 PlanReason、OrderRejectReason），
///   ErrorCode 表示"这次调用为什么没有成功"。
/// - 唯一使用异常的场景是 ARC-05 的定点数溢出与除零：见 NumericError.h。

#include <cstdint>
#include <string_view>

namespace ts {

enum class ErrorCode : std::int32_t {
  // ---- 通用（0–99）----
  NotImplemented = 1,        ///< 明确推迟到后续阶段的接口返回此码（P0 实现完成后只剩 MarketDataLineAllocator::ReduceBudget，DAT-12 / P1b）
  InvalidArgument = 2,       ///< 参数不合法（缺字段、负数量、未知枚举值等）
  OutOfRange = 3,            ///< 值超出允许范围
  NotFound = 4,              ///< 查不到（版本、标的、键……）
  AlreadyExists = 5,         ///< 重复（如重复的类内成员）
  ParseError = 6,            ///< 文本 / 数据文件格式错误（行号写在 message 中）
  IoError = 7,               ///< 读写失败（Fake 故障注入或真实实现）
  PreconditionFailed = 8,    ///< 调用前提不满足（如还没收到 nextValidId 就分配订单号）
  Overflow = 9,              ///< 在返回 Result 的接口中检测到溢出（例如解析超大数字）；运算符中的溢出见 NumericError
  DivisionByZero = 10,       ///< 在返回 Result 的接口中检测到除零
  Ambiguous = 11,            ///< 查询结果不唯一（ARC-07.AC2：同名代码、不同交易所）

  // ---- 时间与日历（100–199）----
  CalendarOutOfRange = 100,  ///< 日期超出交易日历数据覆盖范围（ARC-03）
  NotATradingDay = 101,      ///< 该日休市
  NonexistentLocalTime = 102,///< 美东本地时间在夏令时切换时不存在（如 2026-03-08 02:30）
  AmbiguousLocalTime = 103,  ///< 美东本地时间在夏令时结束时出现两次（如 2026-11-01 01:30）

  // ---- 配置（200–299）----
  ConfigSchemaUnsupported = 200, ///< schema 版本未知或高于当前程序（ARC-07②）
  ConfigUnknownKey = 201,        ///< 配置中出现未定义的键
  ConfigForbiddenKey = 202,      ///< 配置中出现被禁止的键（RSK-06 杠杆、ACC-03 密码类字段）
  ConfigInvalidValue = 203,      ///< 键存在但值非法

  // ---- 组合与目标（300–399）----
  TargetSumNot100 = 300,         ///< PF-03：A + B + C ≠ 100
  TargetComponentOutOfRange = 301,///< PF-03：某类不在 0–100
  WeightsSumNot100 = 302,        ///< PF-05：类内权重和 ≠ 100
  WeightComponentOutOfRange = 303,
  CashMemberMisplaced = 304,     ///< PF-05：CASH 只能是 C 类成员
  EmptyPortfolio = 305,          ///< PF-04：总市值为 0，无法算比例
  NetLiqDeviation = 306,         ///< PF-08⑤：本地净值与券商 NetLiquidation 偏差超限，不生成计划
  StalePrice = 307,              ///< PF-08④：价格过期 / 缺失
  MarketClosed = 308,            ///< 休市时不做该计算（PF-06 评估时机）
  IntradayLayerDisabled = 309,   ///< PF-07 / PF-14：日内层被禁用或锁定
  InsufficientShares = 310,      ///< 层内股数不足以完成该操作
  LayerLocked = 311,             ///< AS-01：日内层锁定为 0 期间的非 0 输入

  // ---- 账户 / 连接 / 模式（400–499）----
  ModeAccountPrefixMismatch = 400, ///< CON-04①：Paper 账户须 DU 开头，Live 不得 DU 开头
  ModePortMismatch = 401,          ///< CON-04①：端口为默认值时须与模式匹配（RT-12）
  ManagedAccountMismatch = 402,    ///< CON-04②：managedAccounts 不含配置账户或前缀与模式不符
  LiveConfirmationRequired = 403,  ///< ARC-06 / CON-04③：Live 启动未输入后 4 位
  LiveConfirmationMismatch = 404,  ///< ARC-06：后 4 位输错
  AccountNotVerified = 405,        ///< CON-04②：账户校验通过前不允许发出任何请求
  InstanceAlreadyRunning = 406,    ///< ARC-08①：已有实例运行
  NotConnected = 407,

  // ---- 订单（500–599）----
  OrderDisabled = 500,             ///< CON-08：ORDER_DISABLED，P0–P2 构建中下单/改单/撤单被编译开关禁用
  OrderStateUnknown = 501,         ///< §4.4 第 29 行：ORDER_STATE_UNKNOWN，该标的有 Unknown 订单时拒绝新自动单
  FrozenSymbol = 502,              ///< RSK-12：FROZEN_SYMBOL
  IllegalOrderInput = 503,         ///< 订单状态机输入本身不合法（如成交数量为负、成交属于别的订单）
  OrderIdNotReady = 504,           ///< ARC-08③：尚未收到券商 nextValidId

  // ---- 计算保护（600–699）----
  CalculationAborted = 600,        ///< ARC-05：计算因溢出被整体作废（由 app::CalculationGuard 转换）
};

/// @brief 错误码的稳定英文名（用于日志、测试断言消息、追溯报告）。
/// @return 例如 ErrorCode::OrderDisabled → "ORDER_DISABLED"。未知值返回 "UNKNOWN_ERROR_CODE"。
std::string_view ToString(ErrorCode code) noexcept;

}  // namespace ts
