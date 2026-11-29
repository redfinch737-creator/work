#pragma once
/// @file EtSchedule.h
/// @brief 按美东墙上时间设定的周期定时器（ARC-03.AC2、§4.5 j）。
///
/// 规则（§4.5 j）："所有定时器按美东本地时间计算后转 UTC，切换后重新计算"。
/// 因此每次触发后都重新用"下一个美东日期 + 时刻"换算 UTC，再向 IClock 设定一次性定时器，
/// 跨越夏令时切换（2026-03-08 02:00 ET、2026-11-01 02:00 ET）时**不丢失、不重复**（ARC-03.AC2、EX-TM-01）。

#include <functional>
#include <optional>

#include "domain/common/Result.h"
#include "domain/ports/IClock.h"
#include "domain/ports/ITradingCalendar.h"
#include "domain/time/Time.h"

namespace ts {

/// @brief 计算严格晚于 after 的下一个"美东 tod"对应的 UTC 时刻。
/// @param tradingDaysOnly true 时只取开市日（需要 calendar），false 时每个日历日
/// @param calendar tradingDaysOnly 为 true 时必填
/// @return 失败：CalendarOutOfRange、InvalidArgument（tradingDaysOnly 但未给 calendar）、NonexistentLocalTime/AmbiguousLocalTime（tod 落在切换时段）
/// @req ARC-03.AC2, §4.5 j @ex EX-TM-01
Result<TimestampUtc> NextEtOccurrence(EtTimeOfDay tod, TimestampUtc after, bool tradingDaysOnly,
                                      const ITradingCalendar* calendar);

/// @brief 每天（或每个交易日）美东固定时刻触发的定时器。不可复制。
/// @details 用法：EtDailyTimer t(clock, cal, {9,15,0}, true, cb); t.Start(); …；析构时自动 Stop。
/// @req ARC-03.AC2（例：RSK-01 每日 09:15 ET 开盘前检查、DAT-05 收盘后更新）
class EtDailyTimer {
 public:
  using Callback = std::function<void(TimestampUtc firedAtUtc, CivilDate etDate)>;

  EtDailyTimer(IClock& clock, const ITradingCalendar* calendar, EtTimeOfDay tod, bool tradingDaysOnly, Callback cb);
  ~EtDailyTimer();
  EtDailyTimer(const EtDailyTimer&) = delete;
  EtDailyTimer& operator=(const EtDailyTimer&) = delete;

  /// @brief 从当前时间起设定下一次触发。@return 失败：同 NextEtOccurrence
  Status Start();
  /// @brief 取消尚未触发的下一次。
  void Stop();
  /// @brief 下一次触发的 UTC 时刻（未启动为空）。
  [[nodiscard]] std::optional<TimestampUtc> NextFireUtc() const;

 private:
  IClock& clock_;
  const ITradingCalendar* calendar_;
  EtTimeOfDay tod_;
  bool tradingDaysOnly_;
  Callback cb_;
  std::optional<TimerId> timer_;
  std::optional<TimestampUtc> next_;
};

}  // namespace ts
