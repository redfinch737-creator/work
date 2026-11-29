#pragma once
/// @file IInstrumentRepository.h
/// @brief IInstrumentRepository（ARC-02、ARC-07①）。真实实现在 TradingInfra（P1a 起），Fake 在 tests/fakes/（P0）。

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "domain/common/Result.h"
#include "domain/instrument/Instrument.h"

namespace ts {

/// @brief 合约主数据仓库（ARC-07①）。查询语义与 InstrumentCatalog 一致（真实实现 = SQLite + InstrumentCatalog 缓存）。
class IInstrumentRepository {
 public:
  virtual ~IInstrumentRepository() = default;
  virtual Status Upsert(const Instrument& instrument) = 0;
  [[nodiscard]] virtual Result<Instrument> Get(InstrumentId id) const = 0;
  /// @return 失败：NotFound、Ambiguous（ARC-07.AC2）
  [[nodiscard]] virtual Result<Instrument> FindBySymbol(std::string_view symbol, SecType secType,
                                                        std::string_view primaryOrIndexExchange) const = 0;
};

}  // namespace ts
