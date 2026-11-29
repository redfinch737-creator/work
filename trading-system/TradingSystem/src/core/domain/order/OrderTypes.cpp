#include "domain/order/OrderTypes.h"

#include <array>
#include <algorithm>
#include <charconv>
#include <string>

namespace ts {

std::string_view ToString(OrderSource s) noexcept {
  switch (s) {
    case OrderSource::Auto: return "Auto";
    case OrderSource::Rebalance: return "Rebalance";
    case OrderSource::Manual: return "Manual";
    case OrderSource::Protective: return "Protective";
    case OrderSource::IntradayObligation: return "IntradayObligation";
  }
  return "?";
}

std::string FormatOrderRef(OrderSource source, OrderId localId) {
  return std::string("PPQ-") + static_cast<char>(source) + "-" + std::to_string(localId);
}

Result<ParsedOrderRef> ParseOrderRef(std::string_view orderRef) {
  constexpr std::array kSources = {OrderSource::Auto, OrderSource::Rebalance, OrderSource::Manual, OrderSource::Protective,
                                   OrderSource::IntradayObligation};
  const auto bad = [&] { return MakeError(ErrorCode::ParseError, "not a PPQ orderRef: " + std::string(orderRef)); };
  if (orderRef.size() < 7 || orderRef.substr(0, 4) != "PPQ-" || orderRef[5] != '-') return bad();
  const auto* src = std::find_if(kSources.begin(), kSources.end(), [&](OrderSource s) { return static_cast<char>(s) == orderRef[4]; });
  if (src == kSources.end()) return bad();
  OrderId id = 0;
  const std::string_view digits = orderRef.substr(6);
  const auto res = std::from_chars(digits.data(), digits.data() + digits.size(), id);
  if (res.ec != std::errc{} || res.ptr != digits.data() + digits.size() || id <= 0) return bad();
  return ParsedOrderRef{*src, id};
}

}  // namespace ts
