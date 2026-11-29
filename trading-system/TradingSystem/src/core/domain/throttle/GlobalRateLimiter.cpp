#include "domain/throttle/GlobalRateLimiter.h"

namespace ts {

// P0 骨架（OMS-05 在 P3a 实现）
GlobalRateLimiter::GlobalRateLimiter(RateLimiterConfig config) : config_(config) {}
std::uint64_t GlobalRateLimiter::Submit(ThrottledMessage /*message*/) { return 0; }
std::vector<ThrottledMessage> GlobalRateLimiter::Drain(TimestampUtc /*now*/) { return {}; }
void GlobalRateLimiter::SetInFlightOrders(int count) noexcept { inFlight_ = count; }
std::vector<ThrottledMessage> GlobalRateLimiter::DiscardQueued(std::optional<MessagePriority> /*onlyPriority*/) { return {}; }
std::size_t GlobalRateLimiter::QueuedCount() const noexcept { return queue_.size(); }

}  // namespace ts
