#include "app/AppEvents.h"

namespace ts::app {

std::string_view ToString(AppEventKind k) noexcept {
  switch (k) {
    case AppEventKind::CalculationError: return "CalculationError";
    case AppEventKind::RebalanceProposal: return "RebalanceProposal";
    case AppEventKind::TriggerSuppressedLog: return "TriggerSuppressedLog";
    case AppEventKind::EmptyPlanBaselineReset: return "EmptyPlanBaselineReset";
    case AppEventKind::NetLiqDeviationAlert: return "NetLiqDeviationAlert";
    case AppEventKind::ClassUnreachable: return "ClassUnreachable";
    case AppEventKind::CalendarMismatch: return "CalendarMismatch";
    case AppEventKind::AccountModeMismatch: return "AccountModeMismatch";
    case AppEventKind::InstanceAlreadyRunning: return "InstanceAlreadyRunning";
    case AppEventKind::AbnormalExitDetected: return "AbnormalExitDetected";
  }
  return "?";
}

}  // namespace ts::app
