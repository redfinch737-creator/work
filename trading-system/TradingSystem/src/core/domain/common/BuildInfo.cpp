#include "domain/common/BuildInfo.h"

#ifndef TS_ORDER_ENTRY_ENABLED
#error "TS_ORDER_ENTRY_ENABLED must be defined by the build (CON-08)"
#endif
#ifndef TS_PROJECT_VERSION
#define TS_PROJECT_VERSION "0.0.0"
#endif

namespace ts {

std::string_view SpecVersion() noexcept { return "1.2.3"; }
std::string_view ProjectVersion() noexcept { return TS_PROJECT_VERSION; }
bool OrderEntryCompiledIn() noexcept { return TS_ORDER_ENTRY_ENABLED != 0; }

}  // namespace ts
