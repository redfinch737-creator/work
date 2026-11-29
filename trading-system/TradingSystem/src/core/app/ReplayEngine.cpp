#include "app/ReplayEngine.h"

#include "domain/common/Stub.h"

namespace ts::app {

ReplayEngine::ReplayEngine(ISettableClock& clock, BusinessEventQueue& queue) : clock_(clock), queue_(queue) {}
Status ReplayEngine::Run(const ReplayScript& /*script*/, IBusinessEventHandler& /*handler*/) { TS_NOT_IMPLEMENTED(); }
const std::vector<ProcessedEventRecord>& ReplayEngine::Processed() const noexcept { return processed_; }

}  // namespace ts::app
