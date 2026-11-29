#pragma once
/// @file TradingConfig.h
/// @brief 全部可配置参数的唯一结构（ARC-07②）。**默认值严格取自规格书 §4.6 参数默认值表**。
///
/// 说明：
/// - 字段名后的注释写明 §4.6 中的原文默认值与出处条目；"运行中可改"属性见 ConfigCodec.h 的 ConfigFields()。
/// - 默认值全部用 FromRaw 常量书写，不依赖任何待实现的函数（P0 空实现阶段默认值也是正确的）。
///   换算：Money / Price raw = 美元 × 10⁴；Ratio raw = 比例 × 10⁶（1% = 10'000，1 个百分点 = 10'000）。
/// - 形如 "max(200 美元, 净值 0.2%)" 的参数拆成 floor + pctOfNav 两个字段，求值用 MaxOfFloorAndNavPct。
/// - 不包含：任何密码类字段（ACC-03）、任何杠杆字段（RSK-06）。账户号属于敏感配置，P1a 起经 ISecretStore 保存（ACC-04），
///   P0 为了 CON-04 / TD-CFG-01 测试暂放在 connection.accountId（06 Q-02）。
/// - §4.6 未列出、但工程需要的项（标"非 §4.6"）给出了暂定默认值，均登记在 06 Q-02。

#include <chrono>
#include <cstdint>
#include <string>

#include "domain/account/AccountMode.h"
#include "domain/numeric/FixedPoint.h"
#include "domain/rebalance/EffectiveTarget.h"
#include "domain/rebalance/Triggers.h"
#include "domain/time/Time.h"

namespace ts {

/// @brief 当前配置 schema 版本（ARC-07②）。旧版本由 MigrateConfigText 自动迁移。
inline constexpr int kCurrentConfigSchemaVersion = 1;

/// @brief "max(floor 美元, 净值 × pct)" 形式的参数。
struct MoneyFloorOrNavPct {
  Money floor{};
  Ratio pctOfNav{};
  friend bool operator==(const MoneyFloorOrNavPct&, const MoneyFloorOrNavPct&) = default;
};

/// @brief "max(绝对值, 相对比例 × 价格)" 形式的容差（DAT-02 合成核对）。
struct AbsOrRelTolerance {
  Price absolute{};
  Ratio relative{};
  friend bool operator==(const AbsOrRelTolerance&, const AbsOrRelTolerance&) = default;
};

/// @brief 事件处理模式（EVT-04）：A 手动 / B 超时执行 / C 立即执行。
enum class EventMode : std::uint8_t { Manual = 'A', TimeoutExecute = 'B', Immediate = 'C' };

/// @brief B、C 模式护栏（EVT-04）。
struct EventGuardrail {
  Ratio perEventPctOfNav{};  ///< P：单个事件执行总额 ≤ 净值 P%
  Ratio dailyPctOfNav{};     ///< Q：当天所有 B/C 模式累计执行 ≤ 净值 Q%
  friend bool operator==(const EventGuardrail&, const EventGuardrail&) = default;
};

/// @brief 1 分钟线回溯范围（DAT-03、AS-13）。
enum class MinuteBarLookback : std::uint8_t { Years, All };

struct TradingConfig {
  int schemaVersion{kCurrentConfigSchemaVersion};

  // ---------------- 模式与连接（ARC-06、ARC-08、CON-01、CON-04）----------------
  RunMode mode{RunMode::Paper};                       ///< ARC-06：默认 Paper
  AccountConnectionConfig connection{};               ///< host 127.0.0.1、port 7497（非 §4.6，06 Q-02）、clientId 7（§4.6，不可运行中改）。
                                                      ///< connection.mode 以 TradingConfig::mode 为准（06 C-04：ParseConfig 两处同写，StartupSequence 只看 mode）
  bool autoTradingOnStartPaper{true};                 ///< CON-01 / AS-11：Paper 默认启动后自动交易
  bool autoTradingOnStartLive{false};                 ///< CON-01 / AS-11：Live 默认关

  // ---------------- 再平衡触发（PF-06、PF-20）----------------
  struct Rebalance {
    bool weightDeviationEnabled{true};                ///< PF-06① 默认启用（DV-02）
    Ratio weightDeviationPp{Ratio::FromRaw(50'000)};  ///< X = 5 个百分点
    bool classPnLEnabled{true};                       ///< PF-06② 默认启用（DV-02）
    Ratio classPnLPct{Ratio::FromRaw(100'000)};       ///< Y = 10%（相对该类当前市值）
    bool periodicEnabled{false};                      ///< PF-06③ 默认关
    PeriodicInterval periodicInterval{PeriodicInterval::Quarterly};  ///< 启用时每季度首个交易日
    EtTimeOfDay periodicTimeEt{10, 0, 0};             ///< 10:00 ET
    // 触发评估频率："RTH 内每根 1 分钟 K 线收盘"——固定，不可配置（§4.6 运行中可改 = 否），故不设字段
    Ratio cooldownDeviationIncreasePp{Ratio::FromRaw(20'000)};  ///< PF-20 冷却：偏离再扩大 ≥ 2 个百分点
    Ratio cooldownPnLIncreaseFractionOfY{Ratio::FromRaw(500'000)}; ///< PF-20 冷却：盈亏再扩大 ≥ Y/2
    std::chrono::minutes noNewTriggerBeforeClose{30}; ///< PF-20 收盘前 30 分钟不发新触发
    MoneyFloorOrNavPct minTrade{Money::FromRaw(200 * 10'000), Ratio::FromRaw(2'000)};   ///< PF-10⑤ max(200, 净值 0.2%)
    MoneyFloorOrNavPct cashBuffer{Money::FromRaw(500 * 10'000), Ratio::FromRaw(5'000)}; ///< RSK-05⑧ / PF-05 max(500, 净值 0.5%)
    Ratio manualTradeAskThresholdPp{Ratio::FromRaw(10'000)};  ///< PF-09 任一类变化 ≥ 1 个百分点
    Ratio netLiqTolerance{Ratio::FromRaw(5'000)};     ///< PF-08⑤ 0.5%
    Money unexplainedCashChange{Money::FromRaw(10 * 10'000)}; ///< PF-11 / PF-12 > 10 美元
    Ratio executionRecheckPricePct{Ratio::FromRaw(20'000)};   ///< PF-21 执行中价格重检 2%
    FrozenAllocationMode frozenAllocation{FrozenAllocationMode::CashPlaceholder}; ///< RSK-12 / AS-09（非 §4.6 表内，但为默认处理）
  } rebalance{};

  // ---------------- 预估手续费（PF-10⑥；06 Q-18 / IR-01：IBKR Pro Fixed，§4.6 未列，均运行中可改）----------------
  struct Fees {
    Price perShare{Price::FromRaw(50)};          ///< 0.005 美元/股（Q-18）
    Money minPerOrder{Money::FromRaw(10'000)};   ///< 每单最低 1.00
    Ratio maxPctOfValue{Ratio::FromRaw(10'000)}; ///< 每单最高 = 成交额 1%
  } fees{};

  // ---------------- 风控（RSK）----------------
  struct Risk {
    Ratio maxOrderPctOfNav{Ratio::FromRaw(50'000)};        ///< RSK-05① / OMS-07 单笔（子单）上限 净值 5%
    Ratio maxDailyTurnoverPctOfNav{Ratio::FromRaw(500'000)}; ///< RSK-05② 当日累计成交额上限 净值 50%
    Ratio perSymbolExtraPp{Ratio::FromRaw(20'000)};        ///< RSK-05③ 单标的上限 = 目标权重 + X + 2 个百分点
    Ratio outsidePortfolioSymbolPct{Ratio::FromRaw(50'000)}; ///< RSK-05③ 组合外标的 5%
    Ratio maxPriceDeviationPct{Ratio::FromRaw(20'000)};    ///< RSK-05④ 价格偏离上限 2%
    std::chrono::seconds staleQuoteAfter{15};              ///< RSK-08 行情过期 N = 15 秒（可按标的设置：P3a 加覆盖表）
    Ratio stopLossPct{Ratio::FromRaw(50'000)};             ///< RSK-01 止损 Z = 5%（方式①）
    Ratio takeProfitTrailPct{Ratio::FromRaw(80'000)};      ///< RSK-03 止盈回撤 8%
    Ratio takeProfitActivationPct{Ratio::FromRaw(100'000)};///< RSK-03 启动阈值 +10%（且 ≥ X/(1 − X)）
    int takeProfitAtrPeriod{14};                           ///< RSK-03 ATR(14, 日线)
    Ratio takeProfitAtrMultiple{Ratio::FromRaw(3'000'000)};///< RSK-03 × 3
    Ratio autoLossCircuitPct{Ratio::FromRaw(10'000)};      ///< RSK-10① L1 = 前一交易日收盘净值 1%
    Ratio portfolioDrawdownAlertPct{Ratio::FromRaw(30'000)}; ///< RSK-10② L2 = 3%
    std::chrono::seconds clockDriftWarn{2};                ///< RSK-13⑤ 2 秒（不可运行中改）
    std::chrono::seconds clockDriftPause{30};              ///< RSK-13⑤ 30 秒（不可运行中改）
    std::int64_t diskFreeWarnGiB{5};                       ///< RSK-13④ 5 GB
    int intradayRoundTripsPerDay{1};                       ///< AUT-05 R = 1
    bool intradayLayerLocked{true};                        ///< AS-01 / PF-14：孟军确认账户类型前日内层锁定为 0（非 §4.6 表内，冻结记录 Q2）
  } risk{};

  // ---------------- 事件（EVT）----------------
  struct Events {
    std::chrono::minutes timeout{5};                       ///< EVT-04 事件超时 5 分钟
    Ratio voidPriceChangePct{Ratio::FromRaw(20'000)};      ///< EVT-05 作废价格变化 2%
    std::chrono::minutes strategyEventValidity{30};        ///< EVT-05 策略事件有效期 30 分钟
    EventGuardrail paperGuardrail{Ratio::FromRaw(250'000), Ratio::FromRaw(500'000)};  ///< EVT-04 Paper P 25% / Q 50%
    EventGuardrail liveGuardrail{Ratio::FromRaw(50'000), Ratio::FromRaw(200'000)};    ///< EVT-04 Live P 5% / Q 20%
    EventMode paperDefaultMode{EventMode::TimeoutExecute}; ///< EVT-04 Paper 全部 B（各事件类型的覆盖表 P3b 加）
    EventMode liveDefaultMode{EventMode::Manual};          ///< EVT-04 Live 全部 A
    int maxPendingEvents{50};                              ///< EVT-08 待处理事件上限 50（不可运行中改）
  } events{};

  // ---------------- 执行时间线（PF-15a、AUT-05、§4.5）----------------
  struct Execution {
    std::chrono::minutes rebalanceDeadlineBeforeClose{10}; ///< PF-15a 截止 = 收盘 − 10 分钟
    std::chrono::minutes cancelAllBeforeClose{2};          ///< PF-15a 撤单 = 收盘 − 2 分钟
    std::chrono::minutes intradayRebuyBeforeClose{20};     ///< AUT-05 回补 = 收盘 − 20 分钟（顺序须保持：回补 < 截止 < 撤单）
    int marketableLimitMinTicks{2};                        ///< 可成交限价幅度 max(2 个最小价位, …)
    Ratio marketableLimitPct{Ratio::FromRaw(1'000)};       ///< … 价格 × 0.1%，不超过价格偏离上限
    std::chrono::seconds marketableRepostAfter{60};        ///< 60 秒未成交重挂
    int marketableMaxReposts{1};                           ///< 重挂 1 次
    int slicedLimitSegments{4};                            ///< 分段限价段数 4
    std::chrono::seconds pendingSubmitTimeout{10};         ///< §4.4 PendingSubmit 超时 10 秒（不可运行中改）
    std::chrono::seconds pendingCancelTimeout{30};         ///< §4.4 PendingCancel 超时 30 秒（不可运行中改）
    std::chrono::seconds unknownQueryInterval{10};         ///< §4.4 第 8 行 间隔 10 秒查询 2 次（表内固定值）
    int unknownQueryAttempts{2};
  } execution{};

  // ---------------- 限速（OMS-05，均不可运行中改）----------------
  struct Throttle {
    int globalMessagesPerSecond{40};
    int newOrdersPerSecond{5};
    int maxInFlightOrders{20};
  } throttle{};

  // ---------------- 断线重连（CON-02、CON-06）----------------
  struct Reconnect {
    std::chrono::seconds interval{300};                    ///< 300 秒（不可运行中改）
    std::chrono::seconds intervalNearCloseWithObligation{30}; ///< 收盘前 30 分钟有义务时 30 秒
    std::chrono::minutes nearCloseWindow{30};              ///< "收盘前 30 分钟"（CON-02 表）
    std::chrono::seconds clientIdInUseRetry{30};           ///< 326 时 30 秒
    int manualLoginAlertAfterFailures{3};                  ///< CON-06 连续 3 次重连失败
    std::chrono::minutes dailyRestartTolerance{10};        ///< CON-02：配置的重启时间 ±10 分钟
    // 每周认证时间窗口、TWS 每日自动重启时间由孟军在 P1a 前填入（AS-17），P1a 加字段
  } reconnect{};

  // ---------------- 择时（TRD-05，P4）----------------
  struct Timing {
    Ratio confidenceThreshold{Ratio::FromRaw(600'000)};    ///< confidence_raw ≥ 0.6
    std::chrono::minutes maxWait{30};                      ///< 最长等待 M = 30 分钟（不超过收盘 − 10 分钟）
  } timing{};

  // ---------------- 数据（DAT）----------------
  struct Data {
    int marketDataLines{80};                               ///< DAT-12 行情线额度 80
    std::chrono::seconds pollingInterval{60};              ///< DAT-12 轮询间隔 60 秒
    int historicalInFlight{5};                             ///< DAT-06 在途 5 个
    std::chrono::seconds historicalMinInterval{1};         ///< DAT-06 间隔 1 秒
    std::chrono::seconds historicalBackoffInitial{30};     ///< DAT-06 退避 30、60、120……
    std::chrono::seconds historicalBackoffMax{600};        ///< 上限 600 秒
    std::chrono::seconds historicalNoResponseTimeout{60};  ///< DAT-06 请求 60 秒无响应
    MinuteBarLookback minuteLookback{MinuteBarLookback::Years};
    int minuteLookbackYears{2};                            ///< DAT-03 1 分钟线回溯 2 年
    Ratio jumpThresholdDaily{Ratio::FromRaw(200'000)};     ///< DAT-07 异常跳变 日线 20%
    Ratio jumpThresholdMinute{Ratio::FromRaw(100'000)};    ///< DAT-07 分钟线 10%
    AbsOrRelTolerance synthesisTolerance{Price::FromRaw(100), Ratio::FromRaw(1'000)}; ///< DAT-02 max(0.01 美元, 0.1%)
  } data{};

  // ---------------- 日志与备份（LOG-03、NFR-05、NFR-06）----------------
  struct Logging {
    std::chrono::milliseconds journalBatchFlushInterval{200}; ///< LOG-03 200 毫秒（不可运行中改）
    int journalBatchFlushCount{100};                       ///< LOG-03 100 条（不可运行中改）
    int backupRetentionDays{30};                           ///< NFR-05 30 天
    int logRetentionDays{90};                              ///< NFR-06 90 天
  } logging{};

  // 交易日切换时刻 = 美东 04:00（§4.6，不可运行中改）：固定为 eastern::kTradingDayBoundary，不设字段。
};

/// @brief 默认配置（= TradingConfig{}）。@req ARC-07②（默认值）
TradingConfig DefaultTradingConfig();

}  // namespace ts
