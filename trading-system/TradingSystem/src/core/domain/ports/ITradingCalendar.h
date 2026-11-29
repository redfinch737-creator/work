#pragma once
/// @file ITradingCalendar.h
/// @brief 交易日历接口（ARC-02、ARC-03、§4.5）。
///
/// 规则（ARC-03）：
/// - 日历数据 = 内置数据文件（2000-01-01 至当年 +1 年），每年人工更新一次并评审；格式见 calendar/TradingCalendar.h。
/// - 所有"收盘"指当天**实际**收盘（提前收盘日 13:00 ET，§4.5）。
/// - 查询超出数据覆盖范围返回 CalendarOutOfRange，**不猜测**。
///
/// 实现：核心逻辑 = calendar/TradingCalendar.h 的 DataTradingCalendar（纯函数，TradingCore 内，便于 100% 覆盖）；
/// 真实部署时由 TradingInfra 读取数据文件字节交给它；Fake = tests/fakes/FakeTradingCalendar.h。

#include <optional>
#include <string>
#include <vector>

#include "domain/common/Result.h"
#include "domain/time/Time.h"

namespace ts {

/// @brief 一个美东日期的市场状态。
enum class SessionKind {
  Regular,         ///< 正常交易日 09:30–16:00 ET
  EarlyClose,      ///< 提前收盘日（如感恩节次日、平安夜），收盘时间见 closeUtc（通常 13:00 ET）
  Holiday,         ///< 法定休市
  SpecialClosure,  ///< 临时休市（如 2025-01-09）
  Weekend,         ///< 周六、周日
};

/// @brief 一个美东日期的交易时段（RTH）。休市日 openUtc/closeUtc 无意义（为 0）。
struct TradingSession {
  CivilDate etDate{};
  SessionKind kind{SessionKind::Regular};
  TimestampUtc openUtc{};
  TimestampUtc closeUtc{};
  std::string note;  ///< 数据文件中的说明（如 "National Day of Mourning"）

  [[nodiscard]] bool IsOpenDay() const noexcept { return kind == SessionKind::Regular || kind == SessionKind::EarlyClose; }
};

class ITradingCalendar {
 public:
  virtual ~ITradingCalendar() = default;

  /// @brief 数据覆盖的第一天与最后一天（美东日期，含）。
  [[nodiscard]] virtual CivilDate FirstDate() const = 0;
  [[nodiscard]] virtual CivilDate LastDate() const = 0;

  /// @brief 美东日期 etDate 的交易时段。@return 失败：CalendarOutOfRange、InvalidArgument（非法日期）
  /// @req ARC-03.AC1 @ex EX-TM-01, EX-TM-03
  [[nodiscard]] virtual Result<TradingSession> SessionOn(CivilDate etDate) const = 0;

  /// @brief etDate 是否开市（Regular 或 EarlyClose）。@return 失败：CalendarOutOfRange
  [[nodiscard]] virtual Result<bool> IsTradingDay(CivilDate etDate) const = 0;

  /// @brief etDate 之后（不含）的第一个开市日。@return 失败：CalendarOutOfRange
  /// @req PF-06③（定期触发顺延）、PF-20 第 2/3 条（"下一个交易日开盘"）、§4.5 i
  [[nodiscard]] virtual Result<TradingSession> NextTradingSession(CivilDate etDate) const = 0;

  /// @brief etDate 之前（不含）的最后一个开市日。@return 失败：CalendarOutOfRange
  [[nodiscard]] virtual Result<TradingSession> PreviousTradingSession(CivilDate etDate) const = 0;

  /// @brief t 是否在 RTH 内：openUtc ≤ t < closeUtc。@return 失败：CalendarOutOfRange
  /// @req PF-06（休市不评估）@ex EX-TM-03
  [[nodiscard]] virtual Result<bool> IsWithinRth(TimestampUtc t) const = 0;

  /// @brief t 所在美东日期的时段（不论是否开市）。@return 失败：CalendarOutOfRange
  [[nodiscard]] virtual Result<TradingSession> SessionContaining(TimestampUtc t) const = 0;

  /// @brief t 之后（严格晚于 t）的下一次开盘时刻。@return 失败：CalendarOutOfRange
  /// @req PF-20 第 2 条（冷却到下一个交易日开盘）、第 3 条（推迟到下一个交易日开盘后）
  [[nodiscard]] virtual Result<TradingSession> NextOpenAfter(TimestampUtc t) const = 0;
};

}  // namespace ts
