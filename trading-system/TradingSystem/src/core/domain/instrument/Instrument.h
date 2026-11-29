#pragma once
/// @file Instrument.h
/// @brief 合约主数据（ARC-07①）与内存目录 InstrumentCatalog。
///
/// 规则（ARC-07①）：主键 = IBKR conId；保存证券类型、交易所、主交易所、最小价位、交易时段、代码变更；
/// 指数须 secType=IND、exchange 按合约明细（不得为空或 SMART，VIX = CBOE，06 Q-31）。同名代码、不同交易所的两个合约不得混淆（ARC-07.AC2）。

#include <compare>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "domain/common/Result.h"
#include "domain/numeric/FixedPoint.h"
#include "domain/time/Time.h"

namespace ts {

/// @brief 标的标识 = IBKR conId（ARC-07①）。
struct InstrumentId {
  std::int64_t conId{0};
  friend constexpr auto operator<=>(const InstrumentId&, const InstrumentId&) noexcept = default;
  friend constexpr bool operator==(const InstrumentId&, const InstrumentId&) noexcept = default;
};

/// @brief IBKR secType 的子集（首版只做美股与指数，AS-02）。
enum class SecType {
  Stock,  ///< "STK"（ETF 在 IBKR 中也是 STK）
  Index,  ///< "IND"（VIX、SPX 等，只用于行情与指标，不可下单）
};

/// @brief 代码变更记录（如 FB → META）。
struct SymbolChange {
  CivilDate effectiveEtDate{};
  std::string oldSymbol;
  std::string newSymbol;
};

/// @brief 一个合约的主数据。
struct Instrument {
  InstrumentId id{};
  std::string symbol;           ///< 当前代码
  SecType secType{SecType::Stock};
  std::string exchange;         ///< 下单 / 订阅用交易所（如 "SMART"、"CBOE"）
  std::string primaryExchange;  ///< 主交易所（如 "NASDAQ"、"ARCA"）；指数可空
  std::string currency{"USD"};  ///< 首版只做美元（AS-02）
  Price minTick{Price::FromRaw(100)};  ///< 最小价位（默认 0.01；< 1 美元的价格为 0.0001 由 STR-07⑥ 在使用处判断）
  std::string tradingHoursRaw;  ///< 合约明细中的交易时段原文（核对见 CompareWithContractHours）
  std::vector<SymbolChange> symbolHistory;
};

/// @brief 合约主数据校验。
/// @return 失败：InvalidArgument —— conId ≤ 0、symbol 为空、指数 secType 不是 IND、指数缺 exchange、币种非 USD。
///         06 Q-31：指数须 secType = IND，exchange 按合约明细且不得为空或 SMART，VIX 须为 CBOE；
///         被误标为 STK、挂在 CBOE 上的已知 CBOE 指数代码（VIX、SPX）同样拒绝（同名股票挂在其他交易所不受影响）。
/// @req ARC-07①, DAT-11.AC2（P1b 复用）
Status ValidateInstrument(const Instrument& instrument);

/// @brief 合约主数据的内存目录（纯逻辑，TradingInfra 的 SQLite 仓库在其上做持久化；Fake 也直接复用）。
/// @req ARC-07①, ARC-07.AC2
class InstrumentCatalog {
 public:
  /// @brief 新增或更新（按 conId）。@return 失败：ValidateInstrument 的错误
  Status Upsert(const Instrument& instrument);

  /// @brief 按 conId 查找。@return 失败：NotFound
  [[nodiscard]] Result<Instrument> Get(InstrumentId id) const;

  /// @brief 按代码查找，必须指定 secType 与主交易所（指数用 exchange）。
  /// @return 失败：NotFound；Ambiguous（同一组条件匹配到多个 conId）
  /// @req ARC-07.AC2
  [[nodiscard]] Result<Instrument> FindBySymbol(std::string_view symbol, SecType secType,
                                                std::string_view primaryOrIndexExchange) const;

  /// @brief 按代码列出全部候选（不同交易所 / 类型），供界面让孟军选择。
  [[nodiscard]] std::vector<Instrument> ListBySymbol(std::string_view symbol) const;

  [[nodiscard]] std::size_t Size() const noexcept;

 private:
  std::vector<Instrument> items_;
};

}  // namespace ts
