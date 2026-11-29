#include "app/AutoTradingController.h"

#include "domain/common/Stub.h"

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

// ---- P0 空实现 ----
AutoTradingController::AutoTradingController(bool enabledAtStart) : switchOn_(enabledAtStart) {}
bool AutoTradingController::IsActive() const noexcept { return false; }
bool AutoTradingController::SwitchOn() const noexcept { return switchOn_; }
const std::set<PauseReason>& AutoTradingController::PauseReasons() const noexcept { return reasons_; }
void AutoTradingController::Pause(PauseReason /*reason*/, std::string /*detail*/) {}
Status AutoTradingController::ClearPause(PauseReason /*reason*/) { TS_NOT_IMPLEMENTED(); }
void AutoTradingController::SetSwitch(bool /*on*/) noexcept {}

}  // namespace ts::app
