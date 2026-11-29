#include "FakeNotifier.h"

#include <algorithm>

namespace ts::fakes {

FakeNotifier::FakeNotifier(FaultRegistry* faults) : faults_(faults) {}

Status FakeNotifier::Notify(const Notification& notification) {
  if (faults_ != nullptr && faults_->Hit(fault::kNotifierFail)) {
    return MakeError(ErrorCode::IoError, "FakeNotifier: injected failure");
  }
  sent_.push_back(notification);
  return OkStatus();
}

const std::vector<Notification>& FakeNotifier::Sent() const noexcept { return sent_; }

std::size_t FakeNotifier::Count(NotificationKind kind) const noexcept {
  return static_cast<std::size_t>(std::count_if(sent_.begin(), sent_.end(), [kind](const Notification& n) { return n.kind == kind; }));
}

void FakeNotifier::Clear() noexcept { sent_.clear(); }

}  // namespace ts::fakes
