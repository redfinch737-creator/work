#include "domain/broker/IbErrorCodes.h"

#include <array>
#include <cctype>

namespace ts {

namespace {

using C = IbErrorCategory;
using A = IbErrorAction;

// ARC-07④ 错误码表（规格书出现的全部码 + 06 Q-20 / IR-04 补充的码）。每个码一行、只出现一次（ARC-07.AC1）。
constexpr std::array kTable = {
    IbErrorInfo{100, C::Pacing, A::ThrottleBackoff, "Max rate of messages per second exceeded", "OMS-05"},
    IbErrorInfo{162, C::Pacing, A::ThrottleBackoff, "Historical market data service error (pacing when message says so)", "DAT-06"},
    IbErrorInfo{326, C::Connection, A::RetrySameClientIdAfter30s, "Client id already in use", "CON-02"},
    IbErrorInfo{354, C::MarketData, A::MarkNoSubscription, "Requested market data is not subscribed", "CON-07"},
    IbErrorInfo{502, C::Connection, A::SocketDisconnectedReconnectLater, "Couldn't connect to TWS", "CON-02"},
    IbErrorInfo{504, C::Connection, A::SocketDisconnectedReconnectLater, "Not connected", "CON-02"},
    IbErrorInfo{1100, C::Connection, A::BrokerLinkLostWait, "Connectivity between IB and TWS lost", "CON-02"},
    IbErrorInfo{1101, C::Connection, A::RestoredResubscribeAndReconcile, "Connectivity restored, data lost", "CON-02"},
    IbErrorInfo{1102, C::Connection, A::RestoredReconcile, "Connectivity restored, data maintained", "CON-02"},
    IbErrorInfo{1300, C::Connection, A::ReconnectNewPortAndAlert, "TWS socket port has been reset", "CON-02"},
    IbErrorInfo{2104, C::InfoOnly, A::LogOnly, "Market data farm connection is OK", "ARC-07④"},
    IbErrorInfo{2106, C::InfoOnly, A::LogOnly, "HMDS data farm connection is OK", "ARC-07④"},
    IbErrorInfo{2110, C::Connection, A::BrokerLinkLostWait, "Connectivity between TWS and server is broken", "CON-02"},
    IbErrorInfo{2158, C::InfoOnly, A::LogOnly, "Sec-def data farm connection is OK", "ARC-07④"},
    IbErrorInfo{10197, C::MarketData, A::MarkCompetingSession, "No market data during competing live session", "CON-07"},
    IbErrorInfo{201, C::OrderReject, A::OrderInactiveAndAlert, "Order rejected", "§4.4#18 / 06 Q-20"},
    IbErrorInfo{203, C::OrderReject, A::OrderInactiveAndAlert, "Security not available for this account", "§4.4#18 / 06 Q-20"},
    IbErrorInfo{110, C::OrderReject, A::OrderInactiveAndAlert, "Price does not conform to the minimum price variation", "§4.4#18 / 06 Q-20"},
    IbErrorInfo{161, C::CancelReject, A::UseLatestBrokerStatusLogOnly, "Cancel attempted when order is not in a cancellable state", "§4.4#15 / 06 Q-20"},
    IbErrorInfo{10148, C::CancelReject, A::UseLatestBrokerStatusLogOnly, "Order cannot be cancelled", "§4.4#15 / 06 Q-20"},
    IbErrorInfo{10147, C::CancelReject, A::UseLatestBrokerStatusLogOnly, "Order to cancel not found (to be verified by contract test)", "§4.4#15 / 06 Q-20"},
    IbErrorInfo{202, C::InfoOnly, A::LogOnly, "Order cancelled (state follows orderStatus)", "§4.4 / 06 Q-20"},
    IbErrorInfo{399, C::OrderWarning, A::WarnFlagAndAlert, "Order message / warning", "§4.4#19 / 06 Q-20"},
    IbErrorInfo{2102, C::OrderWarning, A::WarnFlagAndAlert, "Unable to modify this order as it is still being processed", "§4.4#19 / 06 Q-20"},
    IbErrorInfo{2109, C::OrderWarning, A::WarnFlagAndAlert, "Outside regular trading hours attribute ignored", "§4.4#19 / 06 Q-20"},
    IbErrorInfo{2137, C::OrderWarning, A::WarnFlagAndAlert, "Cross side warning", "§4.4#19 / 06 Q-20"},
};

bool ContainsPacingIgnoreCase(std::string_view message) noexcept {
  constexpr std::string_view kWord = "pacing";
  for (std::size_t i = 0; i + kWord.size() <= message.size(); ++i) {
    bool match = true;
    for (std::size_t k = 0; k < kWord.size() && match; ++k) {
      match = std::tolower(static_cast<unsigned char>(message[i + k])) == kWord[k];
    }
    if (match) return true;
  }
  return false;
}

}  // namespace

IbErrorInfo ClassifyIbError(int code, std::string_view message) {
  for (const auto& e : kTable) {
    if (e.code != code) continue;
    if (code == 162 && !ContainsPacingIgnoreCase(message)) {
      return IbErrorInfo{162, C::MarketData, A::HistoricalDataError, "Historical market data service error", "DAT-03/DAT-04"};
    }
    return e;
  }
  return IbErrorInfo{code, C::Unknown, A::LogAndAlert, "Unlisted IBKR error code", "06 Q-20"};
}

std::span<const IbErrorInfo> KnownIbErrors() noexcept { return kTable; }

}  // namespace ts
