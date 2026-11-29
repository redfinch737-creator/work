#include "domain/throttle/GlobalRateLimiter.h"

namespace ts {

// OMS-05 推迟到 P3a（ARC-07⑤ 在 P0 只要求接口）：以下为骨架，Submit / Drain / DiscardQueued 不做任何事。
GlobalRateLimiter::GlobalRateLimiter(RateLimiterConfig config) : config_(config) {}
std::uint64_t GlobalRateLimiter::Submit(ThrottledMessage /*message*/) { return 0; }
std::vector<ThrottledMessage> GlobalRateLimiter::Drain(TimestampUtc /*now*/) { return {}; }
void GlobalRateLimiter::SetInFlightOrders(int count) noexcept { inFlight_ = count; }
std::vector<ThrottledMessage> GlobalRateLimiter::DiscardQueued(std::optional<MessagePriority> /*onlyPriority*/) { return {}; }
std::size_t GlobalRateLimiter::QueuedCount() const noexcept { return queue_.size(); }

}  // namespace ts
