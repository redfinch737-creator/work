#include "domain/instrument/Instrument.h"

#include "domain/common/Stub.h"

namespace ts {

Status ValidateInstrument(const Instrument& /*instrument*/) { TS_NOT_IMPLEMENTED(); }

Status InstrumentCatalog::Upsert(const Instrument& /*instrument*/) { TS_NOT_IMPLEMENTED(); }
Result<Instrument> InstrumentCatalog::Get(InstrumentId /*id*/) const { TS_NOT_IMPLEMENTED(); }
Result<Instrument> InstrumentCatalog::FindBySymbol(std::string_view /*symbol*/, SecType /*secType*/,
                                                   std::string_view /*primaryOrIndexExchange*/) const {
  TS_NOT_IMPLEMENTED();
}
std::vector<Instrument> InstrumentCatalog::ListBySymbol(std::string_view /*symbol*/) const { return {}; }
std::size_t InstrumentCatalog::Size() const noexcept { return items_.size(); }

}  // namespace ts
