#pragma once
/// @file FakeNotifier.h
/// @brief Fake 通知器（ARC-02、EVT-07）：记录每条通知，供测试断言"产生 1 条提醒"（ARC-03.AC3）等。

#include <cstddef>
#include <vector>

#include "FaultRegistry.h"
#include "domain/ports/INotifier.h"

namespace ts::fakes {

class FakeNotifier final : public INotifier {
 public:
  explicit FakeNotifier(FaultRegistry* faults = nullptr);
  Status Notify(const Notification& notification) override;

  [[nodiscard]] const std::vector<Notification>& Sent() const noexcept;
  [[nodiscard]] std::size_t Count(NotificationKind kind) const noexcept;
  void Clear() noexcept;

 private:
  FaultRegistry* faults_;
  std::vector<Notification> sent_;
};

}  // namespace ts::fakes
