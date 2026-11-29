#include "domain/instrument/Instrument.h"

#include <algorithm>
#include <array>

namespace ts {

namespace {

/// 06 Q-31："VIX 等指数"。用于识别"被误标为 STK 的 CBOE 指数"（{VIX, STK, CBOE} → 拒绝）；
/// 同名股票只要不挂在 CBOE 上就不受影响（ARC-07.AC2 同名不同交易所）。合约主数据有更多指数时按需追加。
constexpr std::array<std::string_view, 2> kCboeIndexSymbols = {"VIX", "SPX"};

bool IsKnownCboeIndex(std::string_view symbol) noexcept {
  return std::find(kCboeIndexSymbols.begin(), kCboeIndexSymbols.end(), symbol) != kCboeIndexSymbols.end();
}

Error Invalid(std::string what) { return MakeError(ErrorCode::InvalidArgument, "ValidateInstrument: " + what); }

}  // namespace

Status ValidateInstrument(const Instrument& instrument) {
  if (instrument.id.conId <= 0) return Invalid("conId must be > 0");
  if (instrument.symbol.empty()) return Invalid("symbol is empty");
  if (instrument.currency != "USD") return Invalid("only USD instruments are supported (AS-02)");
  if (instrument.secType == SecType::Index) {
    // 06 Q-31：指数须 secType = IND，exchange 按合约明细填写，不得为空、不得为 SMART；VIX 须为 CBOE
    if (instrument.exchange.empty() || instrument.exchange == "SMART") return Invalid("index exchange must be explicit (not empty / SMART)");
    if (instrument.symbol == "VIX" && instrument.exchange != "CBOE") return Invalid("VIX must be on CBOE");
  } else if (instrument.exchange == "CBOE" && IsKnownCboeIndex(instrument.symbol)) {
    return Invalid("index " + instrument.symbol + " must have secType IND");
  }
  return OkStatus();
}

Status InstrumentCatalog::Upsert(const Instrument& instrument) {
  if (auto s = ValidateInstrument(instrument); !s) return s;
  for (auto& item : items_) {
    if (item.id == instrument.id) {
      item = instrument;
      return OkStatus();
    }
  }
  items_.push_back(instrument);
  return OkStatus();
}

Result<Instrument> InstrumentCatalog::Get(InstrumentId id) const {
  for (const auto& item : items_) {
    if (item.id == id) return item;
  }
  return MakeError(ErrorCode::NotFound, "InstrumentCatalog: conId " + std::to_string(id.conId) + " not found");
}

Result<Instrument> InstrumentCatalog::FindBySymbol(std::string_view symbol, SecType secType,
                                                   std::string_view primaryOrIndexExchange) const {
  const Instrument* found = nullptr;
  for (const auto& item : items_) {
    const std::string_view venue = item.secType == SecType::Index ? item.exchange : item.primaryExchange;
    if (item.symbol != symbol || item.secType != secType || venue != primaryOrIndexExchange) continue;
    if (found != nullptr) return MakeError(ErrorCode::Ambiguous, "InstrumentCatalog: more than one conId for " + std::string(symbol));
    found = &item;
  }
  if (found == nullptr) return MakeError(ErrorCode::NotFound, "InstrumentCatalog: " + std::string(symbol) + " not found");
  return *found;
}

std::vector<Instrument> InstrumentCatalog::ListBySymbol(std::string_view symbol) const {
  std::vector<Instrument> out;
  for (const auto& item : items_) {
    if (item.symbol == symbol) out.push_back(item);
  }
  return out;
}

std::size_t InstrumentCatalog::Size() const noexcept { return items_.size(); }

}  // namespace ts
