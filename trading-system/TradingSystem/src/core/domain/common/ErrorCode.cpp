#include "domain/common/ErrorCode.h"

namespace ts {

std::string_view ToString(ErrorCode code) noexcept {
  switch (code) {
    case ErrorCode::NotImplemented: return "NOT_IMPLEMENTED";
    case ErrorCode::InvalidArgument: return "INVALID_ARGUMENT";
    case ErrorCode::OutOfRange: return "OUT_OF_RANGE";
    case ErrorCode::NotFound: return "NOT_FOUND";
    case ErrorCode::AlreadyExists: return "ALREADY_EXISTS";
    case ErrorCode::ParseError: return "PARSE_ERROR";
    case ErrorCode::IoError: return "IO_ERROR";
    case ErrorCode::PreconditionFailed: return "PRECONDITION_FAILED";
    case ErrorCode::Overflow: return "OVERFLOW";
    case ErrorCode::DivisionByZero: return "DIVISION_BY_ZERO";
    case ErrorCode::Ambiguous: return "AMBIGUOUS";
    case ErrorCode::CalendarOutOfRange: return "CALENDAR_OUT_OF_RANGE";
    case ErrorCode::NotATradingDay: return "NOT_A_TRADING_DAY";
    case ErrorCode::NonexistentLocalTime: return "NONEXISTENT_LOCAL_TIME";
    case ErrorCode::AmbiguousLocalTime: return "AMBIGUOUS_LOCAL_TIME";
    case ErrorCode::ConfigSchemaUnsupported: return "CONFIG_SCHEMA_UNSUPPORTED";
    case ErrorCode::ConfigUnknownKey: return "CONFIG_UNKNOWN_KEY";
    case ErrorCode::ConfigForbiddenKey: return "CONFIG_FORBIDDEN_KEY";
    case ErrorCode::ConfigInvalidValue: return "CONFIG_INVALID_VALUE";
    case ErrorCode::TargetSumNot100: return "TARGET_SUM_NOT_100";
    case ErrorCode::TargetComponentOutOfRange: return "TARGET_COMPONENT_OUT_OF_RANGE";
    case ErrorCode::WeightsSumNot100: return "WEIGHTS_SUM_NOT_100";
    case ErrorCode::WeightComponentOutOfRange: return "WEIGHT_COMPONENT_OUT_OF_RANGE";
    case ErrorCode::CashMemberMisplaced: return "CASH_MEMBER_MISPLACED";
    case ErrorCode::EmptyPortfolio: return "EMPTY_PORTFOLIO";
    case ErrorCode::NetLiqDeviation: return "NET_LIQ_DEVIATION";
    case ErrorCode::StalePrice: return "STALE_PRICE";
    case ErrorCode::MarketClosed: return "MARKET_CLOSED";
    case ErrorCode::IntradayLayerDisabled: return "INTRADAY_LAYER_DISABLED";
    case ErrorCode::InsufficientShares: return "INSUFFICIENT_SHARES";
    case ErrorCode::LayerLocked: return "LAYER_LOCKED";
    case ErrorCode::ModeAccountPrefixMismatch: return "MODE_ACCOUNT_PREFIX_MISMATCH";
    case ErrorCode::ModePortMismatch: return "MODE_PORT_MISMATCH";
    case ErrorCode::ManagedAccountMismatch: return "MANAGED_ACCOUNT_MISMATCH";
    case ErrorCode::LiveConfirmationRequired: return "LIVE_CONFIRMATION_REQUIRED";
    case ErrorCode::LiveConfirmationMismatch: return "LIVE_CONFIRMATION_MISMATCH";
    case ErrorCode::AccountNotVerified: return "ACCOUNT_NOT_VERIFIED";
    case ErrorCode::InstanceAlreadyRunning: return "INSTANCE_ALREADY_RUNNING";
    case ErrorCode::NotConnected: return "NOT_CONNECTED";
    case ErrorCode::OrderDisabled: return "ORDER_DISABLED";
    case ErrorCode::OrderStateUnknown: return "ORDER_STATE_UNKNOWN";
    case ErrorCode::FrozenSymbol: return "FROZEN_SYMBOL";
    case ErrorCode::IllegalOrderInput: return "ILLEGAL_ORDER_INPUT";
    case ErrorCode::OrderIdNotReady: return "ORDER_ID_NOT_READY";
    case ErrorCode::CalculationAborted: return "CALCULATION_ABORTED";
  }
  return "UNKNOWN_ERROR_CODE";
}

}  // namespace ts
