#include "domain/events/BusinessEvent.h"

namespace ts {

std::string_view ToString(EventCategory c) noexcept {
  switch (c) {
    case EventCategory::BrokerReport: return "BrokerReport";
    case EventCategory::MarketData: return "MarketData";
    case EventCategory::BarClose: return "BarClose";
    case EventCategory::Timer: return "Timer";
    case EventCategory::UserAction: return "UserAction";
  }
  return "?";
}

// ---- P0 空实现 ----
bool EventOrderLess(const BusinessEvent& /*a*/, const BusinessEvent& /*b*/) noexcept { return false; }
std::uint64_t BusinessEventQueue::Post(BusinessEvent /*event*/) { return 0; }
std::optional<BusinessEvent> BusinessEventQueue::PopDue(TimestampUtc /*upTo*/) { return std::nullopt; }
std::optional<BusinessEvent> BusinessEventQueue::PopNext() { return std::nullopt; }
std::size_t BusinessEventQueue::Size() const {
  std::lock_guard<std::mutex> lock(mutex_);
  return heap_.size();
}

}  // namespace ts
