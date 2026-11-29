#include "app/AutoTradingController.h"

#include <utility>

namespace ts::app {

std::string_view ToString(PauseReason r) noexcept {
  switch (r) {
    case PauseReason::CalculationError: return "CalculationError";
    case PauseReason::AbnormalExitRestart: return "AbnormalExitRestart";
    case PauseReason::ReconciliationPending: return "ReconciliationPending";
    case PauseReason::Disconnected: return "Disconnected";
    case PauseReason::KillSwitchReadOnly: return "KillSwitchReadOnly";
    case PauseReason::ClockDrift: return "ClockDrift";
    case PauseReason::IntegrityCheckFailed: return "IntegrityCheckFailed";
  }
  return "?";
}

AutoTradingController::AutoTradingController(bool enabledAtStart) : switchOn_(enabledAtStart) {}

bool AutoTradingController::IsActive() const noexcept { return switchOn_ && reasons_.empty(); }
bool AutoTradingController::SwitchOn() const noexcept { return switchOn_; }
const std::set<PauseReason>& AutoTradingController::PauseReasons() const noexcept { return reasons_; }

void AutoTradingController::Pause(PauseReason reason, std::string detail) {
  reasons_.insert(reason);  // 幂等
  lastDetail_ = std::move(detail);
}

Status AutoTradingController::ClearPause(PauseReason reason) {
  // 06 Q-32：CalculationError 只能由孟军处理"计算错误"事件后手动解除；本类不自动解除任何原因
  if (reasons_.erase(reason) == 0) return MakeError(ErrorCode::NotFound, "pause reason not present: " + std::string(ToString(reason)));
  return OkStatus();
}

void AutoTradingController::SetSwitch(bool on) noexcept { switchOn_ = on; }

}  // namespace ts::app
