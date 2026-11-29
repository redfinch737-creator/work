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

bool EventOrderLess(const BusinessEvent& a, const BusinessEvent& b) noexcept {
  // ARC-04：(时间戳, 类别优先级, 入队序号) 字典序
  if (a.time != b.time) return a.time < b.time;
  if (a.category != b.category) return a.category < b.category;
  return a.sequence < b.sequence;
}

std::uint64_t BusinessEventQueue::Post(BusinessEvent event) {
  std::lock_guard<std::mutex> lock(mutex_);
  event.sequence = nextSequence_++;
  const std::uint64_t seq = event.sequence;
  heap_.push(std::move(event));
  return seq;
}

std::optional<BusinessEvent> BusinessEventQueue::PopDue(TimestampUtc upTo) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (heap_.empty() || heap_.top().time > upTo) return std::nullopt;
  BusinessEvent e = heap_.top();
  heap_.pop();
  return e;
}

std::optional<BusinessEvent> BusinessEventQueue::PopNext() {
  std::lock_guard<std::mutex> lock(mutex_);
  if (heap_.empty()) return std::nullopt;
  BusinessEvent e = heap_.top();
  heap_.pop();
  return e;
}

std::size_t BusinessEventQueue::Size() const {
  std::lock_guard<std::mutex> lock(mutex_);
  return heap_.size();
}

}  // namespace ts
