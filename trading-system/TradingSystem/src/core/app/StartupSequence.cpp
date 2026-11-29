#include "app/StartupSequence.h"

#include "domain/common/Stub.h"

namespace ts::app {

StartupSequence::StartupSequence(ISingleInstanceLock& lock, IStorage& storage, INotifier& notifier, IAppEventSink& events,
                                 IClock& clock)
    : lock_(lock), storage_(storage), notifier_(notifier), events_(events), clock_(clock) {}

Result<StartupOutcome> StartupSequence::Run(const TradingConfig& /*config*/, std::optional<std::string_view> /*liveLast4*/) {
  TS_NOT_IMPLEMENTED();
}
Status StartupSequence::MarkCleanShutdown() { TS_NOT_IMPLEMENTED(); }

}  // namespace ts::app
