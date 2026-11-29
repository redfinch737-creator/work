#pragma once
/// @file TradingCalendar.h
/// @brief 基于内置数据文件的交易日历（ARC-03）与"日历 vs 合约交易时段"核对（ARC-03.AC3）。
///
/// **内置日历数据文件格式**（UTF-8 CSV，LF 或 CRLF，'#' 开头为注释，首个非注释行为表头）：
/// @code
///   # nyse-calendar v<版本>, coverage 2000-01-01..2027-12-31, reviewed-by <人> <日期>
///   date,kind,close_et,note
///   2025-01-01,HOLIDAY,,New Year's Day
///   2025-01-09,SPECIAL_CLOSURE,,National Day of Mourning (President Carter)
///   2026-11-27,EARLY_CLOSE,13:00,Day after Thanksgiving
/// @endcode
/// - 只列**例外日**（HOLIDAY / SPECIAL_CLOSURE / EARLY_CLOSE）；其余周一至周五为 Regular 09:30–16:00 ET，周六日为 Weekend。
/// - 覆盖范围写在注释行 "coverage A..B" 中（必填）；范围外查询返回 CalendarOutOfRange。
/// - EARLY_CLOSE 必须填 close_et（HH:MM，美东）；其他 kind 的 close_et 必须为空。
/// - 开盘统一 09:30 ET（若将来出现推迟开盘，需求变更后再加 open_et 列）。
///
/// 注意：TD-CAL-01（测试数据集）是**另一份**逐日列出 UTC 开收盘时间的预期表，用来独立校验本实现，见 testdata/TD-CAL-01/README.md。

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "domain/common/Result.h"
#include "domain/ports/ITradingCalendar.h"
#include "domain/time/Time.h"

namespace ts {

/// @brief 数据文件中的一行例外日。
struct CalendarException {
  CivilDate etDate{};
  SessionKind kind{SessionKind::Holiday};  ///< 只能是 Holiday / SpecialClosure / EarlyClose
  std::optional<EtTimeOfDay> closeEt;      ///< 仅 EarlyClose
  std::string note;
};

/// @brief 解析后的日历数据。
struct CalendarData {
  CivilDate firstDate{};
  CivilDate lastDate{};
  std::string versionLine;  ///< 文件首行注释（版本、评审人），记入日志
  std::vector<CalendarException> exceptions;  ///< 按日期升序、无重复
};

/// @brief 解析日历数据文件内容（文件读取由调用方完成）。
/// @return 失败：ParseError（行号写在 message）、InvalidArgument（kind 与 close_et 不匹配、日期重复、超出 coverage、缺 coverage）
/// @req ARC-03
Result<CalendarData> ParseCalendarCsv(std::string_view content);

/// @brief ITradingCalendar 的标准实现。构造后不可变，可跨线程只读共享。
/// @req ARC-03, ARC-03.AC1 @ex EX-TM-01, EX-TM-03
class DataTradingCalendar final : public ITradingCalendar {
 public:
  explicit DataTradingCalendar(CalendarData data);

  [[nodiscard]] CivilDate FirstDate() const override;
  [[nodiscard]] CivilDate LastDate() const override;
  [[nodiscard]] Result<TradingSession> SessionOn(CivilDate etDate) const override;
  [[nodiscard]] Result<bool> IsTradingDay(CivilDate etDate) const override;
  [[nodiscard]] Result<TradingSession> NextTradingSession(CivilDate etDate) const override;
  [[nodiscard]] Result<TradingSession> PreviousTradingSession(CivilDate etDate) const override;
  [[nodiscard]] Result<bool> IsWithinRth(TimestampUtc t) const override;
  [[nodiscard]] Result<TradingSession> SessionContaining(TimestampUtc t) const override;
  [[nodiscard]] Result<TradingSession> NextOpenAfter(TimestampUtc t) const override;

 private:
  CalendarData data_;
};

/// @brief 券商合约明细给出的某一天交易时段（适配层把 IBKR liquidHours 字符串解析成此结构；解析在 TradingInfra）。
struct ContractSessionHours {
  CivilDate etDate{};
  bool closed{false};
  TimestampUtc openUtc{};
  TimestampUtc closeUtc{};
};

/// @brief 一条不一致记录。
struct CalendarMismatch {
  CivilDate etDate{};
  std::optional<TradingSession> calendar;  ///< 本地日历（超出范围时为空）
  ContractSessionHours contract{};
  std::string description;
};

/// @brief 比较本地日历与合约交易时段（RTH）。只比较 contractHours 中出现的日期。
/// @return 不一致列表（空 = 一致）。是否、如何提醒由 app::CalendarCrossCheck 决定（ARC-03.AC3"产生 1 条提醒"）。
/// @req ARC-03, ARC-03.AC3
std::vector<CalendarMismatch> CompareWithContractHours(const ITradingCalendar& calendar,
                                                       const std::vector<ContractSessionHours>& contractHours);

}  // namespace ts
