#include "domain/config/ConfigCodec.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <chrono>
#include <optional>
#include <string>
#include <system_error>
#include <vector>

#include "domain/risk/LeveragePolicy.h"

namespace ts {

namespace {

using T = ConfigValueType;

// 配置 schema（ARC-07②）。这是接口定义的一部分（键名、类型、默认值文本、运行中可改、出处），不是业务逻辑。
// 默认值文本必须与 TradingConfig{} 一致（§4.6）；由测试 T-ARC-07 校验二者一致。
constexpr std::array kFields = {
    ConfigFieldInfo{"schema_version", T::Int, "1", false, "ARC-07②", "配置 schema 版本"},
    ConfigFieldInfo{"mode", T::Enum, "paper", false, "ARC-06", "运行模式 replay / paper / live"},
    ConfigFieldInfo{"connection.host", T::Text, "127.0.0.1", false, "ACC-05", "TWS/Gateway 主机（只接受本机，P1a）"},
    ConfigFieldInfo{"connection.port", T::Int, "7497", false, "CON-04①/RT-12（非 §4.6，Q-02）", "TWS/Gateway 端口"},
    ConfigFieldInfo{"connection.client_id", T::Int, "7", false, "ARC-08②", "固定 clientId"},
    ConfigFieldInfo{"connection.account_id", T::Text, "", false, "CON-04（P0 暂存，P1a 移入 ISecretStore，Q-02）", "账户号"},
    ConfigFieldInfo{"startup.auto_trading_paper", T::Bool, "true", true, "CON-01/AS-11", "Paper 启动后自动交易"},
    ConfigFieldInfo{"startup.auto_trading_live", T::Bool, "false", true, "CON-01/AS-11", "Live 启动后自动交易"},

    ConfigFieldInfo{"rebalance.weight_deviation_enabled", T::Bool, "true", true, "PF-06①/DV-02", "权重偏离触发器"},
    ConfigFieldInfo{"rebalance.weight_deviation_pp", T::PercentRatio, "5", true, "PF-06①", "X：权重偏离阈值（百分点）"},
    ConfigFieldInfo{"rebalance.class_pnl_enabled", T::Bool, "true", true, "PF-06②/DV-02", "类别盈亏触发器"},
    ConfigFieldInfo{"rebalance.class_pnl_pct", T::PercentRatio, "10", true, "PF-06②", "Y：类别盈亏阈值（相对该类当前市值）"},
    ConfigFieldInfo{"rebalance.periodic_enabled", T::Bool, "false", true, "PF-06③", "定期再平衡"},
    ConfigFieldInfo{"rebalance.periodic_interval", T::Enum, "quarterly", true, "PF-06③", "monthly / quarterly"},
    ConfigFieldInfo{"rebalance.periodic_time_et", T::TimeOfDayEt, "10:00", true, "PF-06③", "定期评估时刻（美东）"},
    ConfigFieldInfo{"rebalance.cooldown_deviation_increase_pp", T::PercentRatio, "2", true, "PF-20 第 2 条", "冷却：偏离再扩大"},
    ConfigFieldInfo{"rebalance.cooldown_pnl_increase_fraction_of_y_pct", T::PercentRatio, "50", true, "PF-20 第 2 条", "冷却：盈亏再扩大 ≥ Y × 50%"},
    ConfigFieldInfo{"rebalance.no_new_trigger_before_close_min", T::DurationMin, "30", true, "PF-20 第 3 条", "收盘前不发新触发"},
    ConfigFieldInfo{"rebalance.min_trade_floor", T::MoneyValue, "200", true, "PF-10⑤", "最小交易额下限（美元）"},
    ConfigFieldInfo{"rebalance.min_trade_nav_pct", T::PercentRatio, "0.2", true, "PF-10⑤", "最小交易额（净值比例）"},
    ConfigFieldInfo{"rebalance.cash_buffer_floor", T::MoneyValue, "500", true, "RSK-05⑧/PF-05", "现金缓冲下限（美元）"},
    ConfigFieldInfo{"rebalance.cash_buffer_nav_pct", T::PercentRatio, "0.5", true, "RSK-05⑧/PF-05", "现金缓冲（净值比例）"},
    ConfigFieldInfo{"rebalance.manual_trade_ask_threshold_pp", T::PercentRatio, "1", true, "PF-09", "手动交易询问阈值"},
    ConfigFieldInfo{"rebalance.net_liq_tolerance_pct", T::PercentRatio, "0.5", true, "PF-08⑤", "本地净值与券商净值允许偏差"},
    ConfigFieldInfo{"rebalance.unexplained_cash_change", T::MoneyValue, "10", true, "PF-11/PF-12", "无法解释的现金变化（美元）"},
    ConfigFieldInfo{"rebalance.execution_recheck_price_pct", T::PercentRatio, "2", true, "PF-21", "执行中价格重检阈值"},
    ConfigFieldInfo{"rebalance.frozen_allocation", T::Enum, "cash_placeholder", true, "RSK-12/AS-09", "cash_placeholder / redistribute_in_class"},

    ConfigFieldInfo{"fees.per_share", T::PriceValue, "0.005", true, "PF-10⑥（Q-18）", "预估手续费：每股（美元）"},
    ConfigFieldInfo{"fees.min_per_order", T::MoneyValue, "1", true, "PF-10⑥（Q-18）", "预估手续费：每单最低（美元）"},
    ConfigFieldInfo{"fees.max_pct_of_value", T::PercentRatio, "1", true, "PF-10⑥（Q-18）", "预估手续费：每单最高（成交额比例）"},

    ConfigFieldInfo{"risk.max_order_nav_pct", T::PercentRatio, "5", true, "RSK-05①/OMS-07", "单笔（子单）上限"},
    ConfigFieldInfo{"risk.max_daily_turnover_nav_pct", T::PercentRatio, "50", true, "RSK-05②", "当日累计成交额上限"},
    ConfigFieldInfo{"risk.per_symbol_extra_pp", T::PercentRatio, "2", true, "RSK-05③", "单标的上限 = 目标权重 + X + 本值"},
    ConfigFieldInfo{"risk.outside_portfolio_symbol_pct", T::PercentRatio, "5", true, "RSK-05③", "组合外标的上限"},
    ConfigFieldInfo{"risk.max_price_deviation_pct", T::PercentRatio, "2", true, "RSK-05④", "价格偏离上限"},
    ConfigFieldInfo{"risk.stale_quote_sec", T::DurationSec, "15", true, "RSK-08", "行情过期 N 秒"},
    ConfigFieldInfo{"risk.stop_loss_pct", T::PercentRatio, "5", true, "RSK-01", "止损 Z"},
    ConfigFieldInfo{"risk.take_profit_trail_pct", T::PercentRatio, "8", true, "RSK-03", "止盈回撤"},
    ConfigFieldInfo{"risk.take_profit_activation_pct", T::PercentRatio, "10", true, "RSK-03", "止盈启动阈值"},
    ConfigFieldInfo{"risk.take_profit_atr_period", T::Int, "14", true, "RSK-03", "ATR 周期（日线）"},
    ConfigFieldInfo{"risk.take_profit_atr_multiple", T::PlainRatio, "3", true, "RSK-03", "ATR 倍数"},
    ConfigFieldInfo{"risk.auto_loss_circuit_pct", T::PercentRatio, "1", true, "RSK-10①", "自动交易亏损熔断 L1"},
    ConfigFieldInfo{"risk.portfolio_drawdown_alert_pct", T::PercentRatio, "3", true, "RSK-10②", "组合回撤提醒 L2"},
    ConfigFieldInfo{"risk.clock_drift_warn_sec", T::DurationSec, "2", false, "RSK-13⑤", "时钟偏差告警"},
    ConfigFieldInfo{"risk.clock_drift_pause_sec", T::DurationSec, "30", false, "RSK-13⑤", "时钟偏差暂停"},
    ConfigFieldInfo{"risk.disk_free_warn_gib", T::Int, "5", true, "RSK-13④", "磁盘剩余告警（GB）"},
    ConfigFieldInfo{"risk.intraday_round_trips_per_day", T::Int, "1", true, "AUT-05", "日内来回次数 R"},
    ConfigFieldInfo{"risk.intraday_layer_locked", T::Bool, "true", false, "AS-01/PF-14（非 §4.6，Q-02）", "日内层锁定为 0"},

    ConfigFieldInfo{"events.timeout_min", T::DurationMin, "5", true, "EVT-04", "事件超时"},
    ConfigFieldInfo{"events.void_price_change_pct", T::PercentRatio, "2", true, "EVT-05", "事件作废价格变化"},
    ConfigFieldInfo{"events.strategy_event_validity_min", T::DurationMin, "30", true, "EVT-05", "策略事件有效期"},
    ConfigFieldInfo{"events.paper_guardrail_event_pct", T::PercentRatio, "25", true, "EVT-04", "Paper 护栏 P"},
    ConfigFieldInfo{"events.paper_guardrail_daily_pct", T::PercentRatio, "50", true, "EVT-04", "Paper 护栏 Q"},
    ConfigFieldInfo{"events.live_guardrail_event_pct", T::PercentRatio, "5", true, "EVT-04", "Live 护栏 P"},
    ConfigFieldInfo{"events.live_guardrail_daily_pct", T::PercentRatio, "20", true, "EVT-04", "Live 护栏 Q"},
    ConfigFieldInfo{"events.paper_default_mode", T::Enum, "timeout_execute", true, "EVT-04/AS-10", "manual / timeout_execute / immediate"},
    ConfigFieldInfo{"events.live_default_mode", T::Enum, "manual", true, "EVT-04/AS-10", "manual / timeout_execute / immediate"},
    ConfigFieldInfo{"events.max_pending", T::Int, "50", false, "EVT-08", "待处理事件上限"},

    ConfigFieldInfo{"execution.rebalance_deadline_before_close_min", T::DurationMin, "10", true, "PF-15a", "再平衡截止"},
    ConfigFieldInfo{"execution.cancel_all_before_close_min", T::DurationMin, "2", true, "PF-15a/AUT-05", "收盘前撤单"},
    ConfigFieldInfo{"execution.intraday_rebuy_before_close_min", T::DurationMin, "20", true, "AUT-05", "日内回补"},
    ConfigFieldInfo{"execution.marketable_limit_min_ticks", T::Int, "2", true, "术语/PF-15a", "可成交限价幅度（最小价位数）"},
    ConfigFieldInfo{"execution.marketable_limit_pct", T::PercentRatio, "0.1", true, "术语/PF-15a", "可成交限价幅度（价格比例）"},
    ConfigFieldInfo{"execution.marketable_repost_after_sec", T::DurationSec, "60", true, "PF-15a", "未成交重挂等待"},
    ConfigFieldInfo{"execution.marketable_max_reposts", T::Int, "1", true, "PF-15a", "最多重挂次数"},
    ConfigFieldInfo{"execution.sliced_limit_segments", T::Int, "4", true, "术语/PF-15a", "分段限价段数"},
    ConfigFieldInfo{"execution.pending_submit_timeout_sec", T::DurationSec, "10", false, "§4.4", "PendingSubmit 超时"},
    ConfigFieldInfo{"execution.pending_cancel_timeout_sec", T::DurationSec, "30", false, "§4.4", "PendingCancel 超时"},
    ConfigFieldInfo{"execution.unknown_query_interval_sec", T::DurationSec, "10", false, "§4.4 第 8 行", "Unknown 查询间隔"},
    ConfigFieldInfo{"execution.unknown_query_attempts", T::Int, "2", false, "§4.4 第 8 行", "Unknown 查询次数"},

    ConfigFieldInfo{"throttle.global_messages_per_second", T::Int, "40", false, "OMS-05", "全局消息速率"},
    ConfigFieldInfo{"throttle.new_orders_per_second", T::Int, "5", false, "OMS-05", "新单速率"},
    ConfigFieldInfo{"throttle.max_in_flight_orders", T::Int, "20", false, "OMS-05", "在途订单上限"},

    ConfigFieldInfo{"reconnect.interval_sec", T::DurationSec, "300", false, "CON-02", "断线重连间隔"},
    ConfigFieldInfo{"reconnect.interval_near_close_with_obligation_sec", T::DurationSec, "30", false, "CON-02/DV-14", "收盘前有义务时重连间隔"},
    ConfigFieldInfo{"reconnect.near_close_window_min", T::DurationMin, "30", false, "CON-02", "收盘前窗口"},
    ConfigFieldInfo{"reconnect.client_id_in_use_retry_sec", T::DurationSec, "30", false, "CON-02", "326 重试等待"},
    ConfigFieldInfo{"reconnect.manual_login_alert_after_failures", T::Int, "3", true, "CON-06", "需要人工登录提醒"},
    ConfigFieldInfo{"reconnect.daily_restart_tolerance_min", T::DurationMin, "10", true, "CON-02（非 §4.6，Q-02）", "TWS 每日重启时间容差"},

    ConfigFieldInfo{"timing.confidence_threshold", T::PlainRatio, "0.6", true, "TRD-05", "择时阈值 confidence_raw"},
    ConfigFieldInfo{"timing.max_wait_min", T::DurationMin, "30", true, "TRD-05", "最长等待 M"},

    ConfigFieldInfo{"data.market_data_lines", T::Int, "80", true, "DAT-12/AS-17", "行情线额度"},
    ConfigFieldInfo{"data.polling_interval_sec", T::DurationSec, "60", true, "DAT-12", "轮询间隔"},
    ConfigFieldInfo{"data.historical_in_flight", T::Int, "5", true, "DAT-06", "历史请求在途"},
    ConfigFieldInfo{"data.historical_min_interval_sec", T::DurationSec, "1", true, "DAT-06", "历史请求间隔"},
    ConfigFieldInfo{"data.historical_backoff_initial_sec", T::DurationSec, "30", true, "DAT-06", "退避初值"},
    ConfigFieldInfo{"data.historical_backoff_max_sec", T::DurationSec, "600", true, "DAT-06", "退避上限"},
    ConfigFieldInfo{"data.historical_no_response_timeout_sec", T::DurationSec, "60", true, "DAT-06", "请求无响应超时"},
    ConfigFieldInfo{"data.minute_lookback", T::Enum, "years", true, "DAT-03/AS-13", "years / all"},
    ConfigFieldInfo{"data.minute_lookback_years", T::Int, "2", true, "DAT-03/AS-13", "1 分钟线回溯年数"},
    ConfigFieldInfo{"data.jump_threshold_daily_pct", T::PercentRatio, "20", true, "DAT-07", "异常跳变（日线）"},
    ConfigFieldInfo{"data.jump_threshold_minute_pct", T::PercentRatio, "10", true, "DAT-07", "异常跳变（分钟线）"},
    ConfigFieldInfo{"data.synthesis_tolerance_abs", T::PriceValue, "0.01", true, "DAT-02", "合成核对容差（美元）"},
    ConfigFieldInfo{"data.synthesis_tolerance_pct", T::PercentRatio, "0.1", true, "DAT-02", "合成核对容差（比例）"},

    ConfigFieldInfo{"logging.journal_batch_flush_ms", T::DurationMs, "200", false, "LOG-03", "日志批量刷盘间隔"},
    ConfigFieldInfo{"logging.journal_batch_flush_count", T::Int, "100", false, "LOG-03", "日志批量刷盘条数"},
    ConfigFieldInfo{"logging.backup_retention_days", T::Int, "30", true, "NFR-05", "备份保留天数"},
    ConfigFieldInfo{"logging.log_retention_days", T::Int, "90", true, "NFR-06", "日志保留天数"},
};


// ---------------------------------------------------------------- 值的解析与格式化（格式见 ConfigCodec.h 文件头）
Error Invalid(std::string_view what, std::string_view value) {
  return MakeError(ErrorCode::ConfigInvalidValue, std::string(what) + ": '" + std::string(value) + "'");
}

/// 去掉定点十进制文本的尾随 0 与小数点（"200.0000" → "200"、"0.0050" → "0.005"）。
std::string TrimDecimal(std::string s) {
  while (s.back() == '0') s.pop_back();
  if (s.back() == '.') s.pop_back();
  return s;
}

Status ParseBool(std::string_view v, bool& out) {
  if (v == "true") {
    out = true;
  } else if (v == "false") {
    out = false;
  } else {
    return Invalid("expected true / false", v);
  }
  return OkStatus();
}
std::string FormatBool(bool b) { return b ? "true" : "false"; }

/// 非负十进制整数（配置中没有负的整数项）。
template <class I>
Status ParseInt(std::string_view v, I& out) {
  I n{};
  const auto res = std::from_chars(v.data(), v.data() + v.size(), n);
  if (res.ec != std::errc{} || res.ptr != v.data() + v.size() || n < 0) return Invalid("expected a non-negative integer", v);
  out = n;
  return OkStatus();
}
template <class I>
std::string FormatInt(I n) { return std::to_string(n); }

/// 时长：键名后缀（_sec / _min / _ms）决定单位，单位已由字段的 chrono 类型确定。
template <class D>
Status ParseDur(std::string_view v, D& out) {
  typename D::rep n{};
  if (auto s = ParseInt(v, n); !s) return s;
  out = D{n};
  return OkStatus();
}
template <class D>
std::string FormatDur(D d) { return std::to_string(d.count()); }

/// 金额 / 价格：十进制美元文本，非负。
template <class F>
Status ParseFixedNonNeg(std::string_view v, F& out) {
  const auto r = F::Parse(v);
  if (!r || r.value().IsNegative()) return Invalid("expected a non-negative decimal", v);
  out = r.value();
  return OkStatus();
}
Status ParseMoney(std::string_view v, Money& out) { return ParseFixedNonNeg(v, out); }
std::string FormatMoney(Money m) { return TrimDecimal(m.ToString()); }
Status ParsePrice(std::string_view v, Price& out) { return ParseFixedNonNeg(v, out); }
std::string FormatPrice(Price p) { return TrimDecimal(p.ToString()); }

/// 百分数（_pct / _pp）："5" = 5% = Ratio raw 50'000。百分数精度 10⁻⁴（= Ratio 10⁻⁶），用 4 位定点文本解析恰好得到 Ratio raw。
Status ParsePct(std::string_view v, Ratio& out) {
  Money asPercentE4{};
  if (auto s = ParseFixedNonNeg(v, asPercentE4); !s) return s;
  out = Ratio::FromRaw(asPercentE4.raw());
  return OkStatus();
}
std::string FormatPct(Ratio r) { return TrimDecimal(Money::FromRaw(r.raw()).ToString()); }

/// 普通比例（小数，如 ATR 倍数 "3"、置信度 "0.6"）。
Status ParsePlain(std::string_view v, Ratio& out) { return ParseFixedNonNeg(v, out); }
std::string FormatPlain(Ratio r) { return TrimDecimal(r.ToString()); }

Status ParseText(std::string_view v, std::string& out) {
  out = std::string(v);
  return OkStatus();
}
std::string FormatText(const std::string& s) { return s; }

/// 美东时刻 "HH:MM"。
Status ParseTod(std::string_view v, EtTimeOfDay& out) {
  const auto digit = [](char c) { return c >= '0' && c <= '9'; };
  if (v.size() != 5 || v[2] != ':' || !digit(v[0]) || !digit(v[1]) || !digit(v[3]) || !digit(v[4])) return Invalid("expected HH:MM", v);
  const auto h = static_cast<unsigned>((v[0] - '0') * 10 + (v[1] - '0'));
  const auto m = static_cast<unsigned>((v[3] - '0') * 10 + (v[4] - '0'));
  if (h > 23 || m > 59) return Invalid("expected HH:MM", v);
  out = EtTimeOfDay{h, m, 0};
  return OkStatus();
}
std::string FormatTod(EtTimeOfDay t) {
  const auto two = [](unsigned n) { return std::string(n < 10 ? "0" : "") + std::to_string(n); };
  return two(t.hour) + ":" + two(t.minute);
}

/// 枚举：小写英文名。
template <class E, std::size_t N>
Status ParseEnum(std::string_view v, E& out, const std::array<std::pair<std::string_view, E>, N>& names) {
  for (const auto& [text, value] : names) {
    if (text == v) {
      out = value;
      return OkStatus();
    }
  }
  return Invalid("unknown enum value", v);
}
template <class E, std::size_t N>
std::string FormatEnum(E e, const std::array<std::pair<std::string_view, E>, N>& names) {
  // 每个枚举值都在表中（ARC-07 测试对每个枚举值做序列化往返）
  return std::string(std::find_if(names.begin(), names.end(), [e](const auto& p) { return p.second == e; })->first);
}

constexpr std::array<std::pair<std::string_view, RunMode>, 3> kModes = {
    {{"replay", RunMode::Replay}, {"paper", RunMode::Paper}, {"live", RunMode::Live}}};
constexpr std::array<std::pair<std::string_view, PeriodicInterval>, 2> kIntervals = {
    {{"monthly", PeriodicInterval::Monthly}, {"quarterly", PeriodicInterval::Quarterly}}};
constexpr std::array<std::pair<std::string_view, FrozenAllocationMode>, 2> kFrozenModes = {
    {{"cash_placeholder", FrozenAllocationMode::CashPlaceholder}, {"redistribute_in_class", FrozenAllocationMode::RedistributeInClass}}};
constexpr std::array<std::pair<std::string_view, EventMode>, 3> kEventModes = {
    {{"manual", EventMode::Manual}, {"timeout_execute", EventMode::TimeoutExecute}, {"immediate", EventMode::Immediate}}};
constexpr std::array<std::pair<std::string_view, MinuteBarLookback>, 2> kLookbacks = {
    {{"years", MinuteBarLookback::Years}, {"all", MinuteBarLookback::All}}};

Status ParseMode(std::string_view v, RunMode& out) { return ParseEnum(v, out, kModes); }
std::string FormatMode(RunMode m) { return FormatEnum(m, kModes); }
Status ParseInterval(std::string_view v, PeriodicInterval& out) { return ParseEnum(v, out, kIntervals); }
std::string FormatInterval(PeriodicInterval i) { return FormatEnum(i, kIntervals); }
Status ParseFrozen(std::string_view v, FrozenAllocationMode& out) { return ParseEnum(v, out, kFrozenModes); }
std::string FormatFrozen(FrozenAllocationMode m) { return FormatEnum(m, kFrozenModes); }
Status ParseEventModeV(std::string_view v, EventMode& out) { return ParseEnum(v, out, kEventModes); }
std::string FormatEventModeV(EventMode m) { return FormatEnum(m, kEventModes); }
Status ParseLookback(std::string_view v, MinuteBarLookback& out) { return ParseEnum(v, out, kLookbacks); }
std::string FormatLookback(MinuteBarLookback l) { return FormatEnum(l, kLookbacks); }

struct Binding {
  std::string_view key;
  Status (*parse)(TradingConfig&, std::string_view);
  std::string (*format)(const TradingConfig&);
};

// 每个键与 TradingConfig 字段的绑定（顺序与 kFields 一一对应，static_assert 校验）。
#define TS_BIND(KEY, KIND, MEMBER)                                                                      \
  Binding {                                                                                             \
    KEY, [](TradingConfig& c, std::string_view v) -> Status { return Parse##KIND(v, c.MEMBER); },       \
        [](const TradingConfig& c) -> std::string { return Format##KIND(c.MEMBER); }                    \
  }

constexpr std::array kBindings = {
    Binding{"schema_version",
            [](TradingConfig& c, std::string_view v) -> Status {
              int n = 0;
              if (auto s = ParseInt(v, n); !s) return s;
              if (n != kCurrentConfigSchemaVersion) return MakeError(ErrorCode::ConfigSchemaUnsupported, "schema_version must be current");
              c.schemaVersion = n;
              return OkStatus();
            },
            [](const TradingConfig& c) -> std::string { return std::to_string(c.schemaVersion); }},
    Binding{"mode",
            [](TradingConfig& c, std::string_view v) -> Status {
              if (auto s = ParseMode(v, c.mode); !s) return s;
              c.connection.mode = c.mode;  // 06 C-04：唯一真值 = mode，解析时两处同写
              return OkStatus();
            },
            [](const TradingConfig& c) -> std::string { return FormatMode(c.mode); }},
    TS_BIND("connection.host", Text, connection.host),
    TS_BIND("connection.port", Int, connection.port),
    TS_BIND("connection.client_id", Int, connection.clientId),
    TS_BIND("connection.account_id", Text, connection.accountId),
    TS_BIND("startup.auto_trading_paper", Bool, autoTradingOnStartPaper),
    TS_BIND("startup.auto_trading_live", Bool, autoTradingOnStartLive),

    TS_BIND("rebalance.weight_deviation_enabled", Bool, rebalance.weightDeviationEnabled),
    TS_BIND("rebalance.weight_deviation_pp", Pct, rebalance.weightDeviationPp),
    TS_BIND("rebalance.class_pnl_enabled", Bool, rebalance.classPnLEnabled),
    TS_BIND("rebalance.class_pnl_pct", Pct, rebalance.classPnLPct),
    TS_BIND("rebalance.periodic_enabled", Bool, rebalance.periodicEnabled),
    TS_BIND("rebalance.periodic_interval", Interval, rebalance.periodicInterval),
    TS_BIND("rebalance.periodic_time_et", Tod, rebalance.periodicTimeEt),
    TS_BIND("rebalance.cooldown_deviation_increase_pp", Pct, rebalance.cooldownDeviationIncreasePp),
    TS_BIND("rebalance.cooldown_pnl_increase_fraction_of_y_pct", Pct, rebalance.cooldownPnLIncreaseFractionOfY),
    TS_BIND("rebalance.no_new_trigger_before_close_min", Dur, rebalance.noNewTriggerBeforeClose),
    TS_BIND("rebalance.min_trade_floor", Money, rebalance.minTrade.floor),
    TS_BIND("rebalance.min_trade_nav_pct", Pct, rebalance.minTrade.pctOfNav),
    TS_BIND("rebalance.cash_buffer_floor", Money, rebalance.cashBuffer.floor),
    TS_BIND("rebalance.cash_buffer_nav_pct", Pct, rebalance.cashBuffer.pctOfNav),
    TS_BIND("rebalance.manual_trade_ask_threshold_pp", Pct, rebalance.manualTradeAskThresholdPp),
    TS_BIND("rebalance.net_liq_tolerance_pct", Pct, rebalance.netLiqTolerance),
    TS_BIND("rebalance.unexplained_cash_change", Money, rebalance.unexplainedCashChange),
    TS_BIND("rebalance.execution_recheck_price_pct", Pct, rebalance.executionRecheckPricePct),
    TS_BIND("rebalance.frozen_allocation", Frozen, rebalance.frozenAllocation),

    TS_BIND("fees.per_share", Price, fees.perShare),
    TS_BIND("fees.min_per_order", Money, fees.minPerOrder),
    TS_BIND("fees.max_pct_of_value", Pct, fees.maxPctOfValue),

    TS_BIND("risk.max_order_nav_pct", Pct, risk.maxOrderPctOfNav),
    TS_BIND("risk.max_daily_turnover_nav_pct", Pct, risk.maxDailyTurnoverPctOfNav),
    TS_BIND("risk.per_symbol_extra_pp", Pct, risk.perSymbolExtraPp),
    TS_BIND("risk.outside_portfolio_symbol_pct", Pct, risk.outsidePortfolioSymbolPct),
    TS_BIND("risk.max_price_deviation_pct", Pct, risk.maxPriceDeviationPct),
    TS_BIND("risk.stale_quote_sec", Dur, risk.staleQuoteAfter),
    TS_BIND("risk.stop_loss_pct", Pct, risk.stopLossPct),
    TS_BIND("risk.take_profit_trail_pct", Pct, risk.takeProfitTrailPct),
    TS_BIND("risk.take_profit_activation_pct", Pct, risk.takeProfitActivationPct),
    TS_BIND("risk.take_profit_atr_period", Int, risk.takeProfitAtrPeriod),
    TS_BIND("risk.take_profit_atr_multiple", Plain, risk.takeProfitAtrMultiple),
    TS_BIND("risk.auto_loss_circuit_pct", Pct, risk.autoLossCircuitPct),
    TS_BIND("risk.portfolio_drawdown_alert_pct", Pct, risk.portfolioDrawdownAlertPct),
    TS_BIND("risk.clock_drift_warn_sec", Dur, risk.clockDriftWarn),
    TS_BIND("risk.clock_drift_pause_sec", Dur, risk.clockDriftPause),
    TS_BIND("risk.disk_free_warn_gib", Int, risk.diskFreeWarnGiB),
    TS_BIND("risk.intraday_round_trips_per_day", Int, risk.intradayRoundTripsPerDay),
    TS_BIND("risk.intraday_layer_locked", Bool, risk.intradayLayerLocked),

    TS_BIND("events.timeout_min", Dur, events.timeout),
    TS_BIND("events.void_price_change_pct", Pct, events.voidPriceChangePct),
    TS_BIND("events.strategy_event_validity_min", Dur, events.strategyEventValidity),
    TS_BIND("events.paper_guardrail_event_pct", Pct, events.paperGuardrail.perEventPctOfNav),
    TS_BIND("events.paper_guardrail_daily_pct", Pct, events.paperGuardrail.dailyPctOfNav),
    TS_BIND("events.live_guardrail_event_pct", Pct, events.liveGuardrail.perEventPctOfNav),
    TS_BIND("events.live_guardrail_daily_pct", Pct, events.liveGuardrail.dailyPctOfNav),
    TS_BIND("events.paper_default_mode", EventModeV, events.paperDefaultMode),
    TS_BIND("events.live_default_mode", EventModeV, events.liveDefaultMode),
    TS_BIND("events.max_pending", Int, events.maxPendingEvents),

    TS_BIND("execution.rebalance_deadline_before_close_min", Dur, execution.rebalanceDeadlineBeforeClose),
    TS_BIND("execution.cancel_all_before_close_min", Dur, execution.cancelAllBeforeClose),
    TS_BIND("execution.intraday_rebuy_before_close_min", Dur, execution.intradayRebuyBeforeClose),
    TS_BIND("execution.marketable_limit_min_ticks", Int, execution.marketableLimitMinTicks),
    TS_BIND("execution.marketable_limit_pct", Pct, execution.marketableLimitPct),
    TS_BIND("execution.marketable_repost_after_sec", Dur, execution.marketableRepostAfter),
    TS_BIND("execution.marketable_max_reposts", Int, execution.marketableMaxReposts),
    TS_BIND("execution.sliced_limit_segments", Int, execution.slicedLimitSegments),
    TS_BIND("execution.pending_submit_timeout_sec", Dur, execution.pendingSubmitTimeout),
    TS_BIND("execution.pending_cancel_timeout_sec", Dur, execution.pendingCancelTimeout),
    TS_BIND("execution.unknown_query_interval_sec", Dur, execution.unknownQueryInterval),
    TS_BIND("execution.unknown_query_attempts", Int, execution.unknownQueryAttempts),

    TS_BIND("throttle.global_messages_per_second", Int, throttle.globalMessagesPerSecond),
    TS_BIND("throttle.new_orders_per_second", Int, throttle.newOrdersPerSecond),
    TS_BIND("throttle.max_in_flight_orders", Int, throttle.maxInFlightOrders),

    TS_BIND("reconnect.interval_sec", Dur, reconnect.interval),
    TS_BIND("reconnect.interval_near_close_with_obligation_sec", Dur, reconnect.intervalNearCloseWithObligation),
    TS_BIND("reconnect.near_close_window_min", Dur, reconnect.nearCloseWindow),
    TS_BIND("reconnect.client_id_in_use_retry_sec", Dur, reconnect.clientIdInUseRetry),
    TS_BIND("reconnect.manual_login_alert_after_failures", Int, reconnect.manualLoginAlertAfterFailures),
    TS_BIND("reconnect.daily_restart_tolerance_min", Dur, reconnect.dailyRestartTolerance),

    TS_BIND("timing.confidence_threshold", Plain, timing.confidenceThreshold),
    TS_BIND("timing.max_wait_min", Dur, timing.maxWait),

    TS_BIND("data.market_data_lines", Int, data.marketDataLines),
    TS_BIND("data.polling_interval_sec", Dur, data.pollingInterval),
    TS_BIND("data.historical_in_flight", Int, data.historicalInFlight),
    TS_BIND("data.historical_min_interval_sec", Dur, data.historicalMinInterval),
    TS_BIND("data.historical_backoff_initial_sec", Dur, data.historicalBackoffInitial),
    TS_BIND("data.historical_backoff_max_sec", Dur, data.historicalBackoffMax),
    TS_BIND("data.historical_no_response_timeout_sec", Dur, data.historicalNoResponseTimeout),
    TS_BIND("data.minute_lookback", Lookback, data.minuteLookback),
    TS_BIND("data.minute_lookback_years", Int, data.minuteLookbackYears),
    TS_BIND("data.jump_threshold_daily_pct", Pct, data.jumpThresholdDaily),
    TS_BIND("data.jump_threshold_minute_pct", Pct, data.jumpThresholdMinute),
    TS_BIND("data.synthesis_tolerance_abs", Price, data.synthesisTolerance.absolute),
    TS_BIND("data.synthesis_tolerance_pct", Pct, data.synthesisTolerance.relative),

    TS_BIND("logging.journal_batch_flush_ms", Dur, logging.journalBatchFlushInterval),
    TS_BIND("logging.journal_batch_flush_count", Int, logging.journalBatchFlushCount),
    TS_BIND("logging.backup_retention_days", Int, logging.backupRetentionDays),
    TS_BIND("logging.log_retention_days", Int, logging.logRetentionDays),
};
#undef TS_BIND

static_assert(kBindings.size() == kFields.size(), "每个配置键都必须有字段绑定");
// 只在编译期求值（consteval：不生成目标代码，不进入覆盖率统计）
consteval bool BindingsMatchFields() {
  for (std::size_t i = 0; i < kFields.size(); ++i) {
    if (kFields[i].key != kBindings[i].key) return false;
  }
  return true;
}
static_assert(BindingsMatchFields(), "kBindings 的顺序与键名必须与 kFields 一致");

const Binding* FindBinding(std::string_view key) {
  for (const auto& b : kBindings) {
    if (b.key == key) return &b;
  }
  return nullptr;
}

// ---------------------------------------------------------------- 文本行
std::string_view TrimWs(std::string_view s) {
  const auto b = s.find_first_not_of(" \t\r");
  if (b == std::string_view::npos) return {};
  const auto e = s.find_last_not_of(" \t\r");
  return s.substr(b, e - b + 1);
}

struct ConfigLine {
  std::size_t lineNo{0};
  std::string_view key;
  std::string_view value;
};

/// 拆出有效行（去掉空行与 # 注释行）。没有 '=' 的行 → ParseError。
Result<std::vector<ConfigLine>> SplitLines(std::string_view text) {
  std::vector<ConfigLine> out;
  std::size_t pos = 0;
  std::size_t lineNo = 0;
  while (pos < text.size()) {
    std::size_t eol = text.find('\n', pos);
    if (eol == std::string_view::npos) eol = text.size();
    const std::string_view line = TrimWs(text.substr(pos, eol - pos));
    pos = eol + 1;
    ++lineNo;
    if (line.empty() || line.front() == '#') continue;
    const auto eq = line.find('=');
    if (eq == std::string_view::npos) {
      return MakeError(ErrorCode::ParseError, "config line " + std::to_string(lineNo) + ": expected 'key = value'");
    }
    out.push_back(ConfigLine{lineNo, TrimWs(line.substr(0, eq)), TrimWs(line.substr(eq + 1))});
  }
  return out;
}

/// 第一条有效行必须是 schema_version = N。
Result<int> SchemaVersionOf(const std::vector<ConfigLine>& lines) {
  int v = 0;
  if (lines.empty() || lines.front().key != "schema_version" || !ParseInt(lines.front().value, v)) {
    return MakeError(ErrorCode::ParseError, "config: first line must be 'schema_version = N'");
  }
  return v;
}

/// schema 0（合成旧版本，06 Q-28，TD-CFG-01 README）→ schema 1：扁平键名改为点分键名，值不变。
std::string MigrateV0ToV1(const std::vector<ConfigLine>& lines) {
  static constexpr std::array<std::pair<std::string_view, std::string_view>, 6> kRename = {{
      {"account", "connection.account_id"},
      {"port", "connection.port"},
      {"client_id", "connection.client_id"},
      {"deviation_threshold_pp", "rebalance.weight_deviation_pp"},
      {"pnl_threshold_pct", "rebalance.class_pnl_pct"},
      {"min_trade_usd", "rebalance.min_trade_floor"},
  }};
  std::string out = "schema_version = 1\n";
  for (std::size_t i = 1; i < lines.size(); ++i) {
    std::string_view key = lines[i].key;
    for (const auto& [from, to] : kRename) {
      if (key == from) key = to;
    }
    out += std::string(key) + " = " + std::string(lines[i].value) + "\n";
  }
  return out;
}

}  // namespace

std::span<const ConfigFieldInfo> ConfigFields() noexcept { return kFields; }

bool IsForbiddenSecretKey(std::string_view key) noexcept {
  // ACC-03.AC1：键名包含以下任一子串（不区分大小写）即禁止
  static constexpr std::array<std::string_view, 4> kForbiddenSecretWords = {"password", "passwd", "pwd", "secret"};
  std::string lower(key);
  for (char& ch : lower) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
  for (const auto w : kForbiddenSecretWords) {
    if (lower.find(w) != std::string::npos) return true;
  }
  return false;
}

Result<TradingConfig> ParseConfig(std::string_view text) {
  const auto lines = SplitLines(text);
  if (!lines) return lines.error();
  const auto version = SchemaVersionOf(lines.value());
  if (!version) return version.error();
  if (version.value() != kCurrentConfigSchemaVersion) {
    return MakeError(ErrorCode::ConfigSchemaUnsupported,
                     "config schema " + std::to_string(version.value()) + " is not current (migrate first with MigrateConfigText)");
  }
  TradingConfig config{};
  std::vector<std::string_view> seen;
  for (const auto& line : lines.value()) {
    const std::string where = "config line " + std::to_string(line.lineNo) + " (" + std::string(line.key) + ")";
    if (IsForbiddenSecretKey(line.key) || risk::IsForbiddenLeverageKey(line.key)) {
      return MakeError(ErrorCode::ConfigForbiddenKey, where + ": forbidden key (ACC-03 / RSK-06)");  // 06 Q-23：拒绝整份配置
    }
    const Binding* b = FindBinding(line.key);
    if (b == nullptr) return MakeError(ErrorCode::ConfigUnknownKey, where + ": unknown key");
    for (const auto k : seen) {
      if (k == line.key) return MakeError(ErrorCode::ParseError, where + ": duplicate key");
    }
    seen.push_back(line.key);
    if (auto s = b->parse(config, line.value); !s) return MakeError(s.error().code, where + ": " + s.error().message);
  }
  return config;
}

std::string SerializeConfig(const TradingConfig& config) {
  std::string out;
  for (const auto& b : kBindings) out += std::string(b.key) + " = " + b.format(config) + "\n";
  return out;
}

Result<std::string> MigrateConfigText(std::string_view text) {
  const auto lines = SplitLines(text);
  if (!lines) return lines.error();
  const auto version = SchemaVersionOf(lines.value());
  if (!version) return version.error();
  if (version.value() == kCurrentConfigSchemaVersion) return std::string(text);
  if (version.value() == 0) return MigrateV0ToV1(lines.value());  // 逐版本迁移：目前只有 0 → 1
  return MakeError(ErrorCode::ConfigSchemaUnsupported, "config schema " + std::to_string(version.value()) + " is unknown or newer");
}

Result<int> ReadSchemaVersion(std::string_view text) {
  const auto lines = SplitLines(text);
  if (!lines) return lines.error();
  return SchemaVersionOf(lines.value());
}

Status CheckRuntimeModifiable(std::string_view key) {
  for (const auto& f : kFields) {
    if (f.key != key) continue;
    if (!f.runtimeModifiable) return MakeError(ErrorCode::PreconditionFailed, std::string(key) + " requires restart (§4.6)");
    return OkStatus();
  }
  return MakeError(ErrorCode::ConfigUnknownKey, "unknown config key " + std::string(key));
}

}  // namespace ts
