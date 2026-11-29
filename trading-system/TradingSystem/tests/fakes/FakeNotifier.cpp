#include "FakeNotifier.h"

#include "domain/common/Stub.h"

namespace ts::fakes {

// P0 空实现
FakeNotifier::FakeNotifier(FaultRegistry* faults) : faults_(faults) {}
Status FakeNotifier::Notify(const Notification& /*notification*/) { TS_NOT_IMPLEMENTED(); }
const std::vector<Notification>& FakeNotifier::Sent() const noexcept { return sent_; }
std::size_t FakeNotifier::Count(NotificationKind /*kind*/) const noexcept { return 0; }
void FakeNotifier::Clear() noexcept { sent_.clear(); }

}  // namespace ts::fakes
