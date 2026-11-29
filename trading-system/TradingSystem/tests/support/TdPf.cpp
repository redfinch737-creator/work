#include "TdPf.h"

#include <algorithm>
#include <array>
#include <utility>

#include "TestData.h"
#include "TestHelpers.h"

namespace ts::testing {

namespace {

using nlohmann::json;

constexpr std::array<std::pair<PlanReason, std::string_view>, 7> kReasons{{
    {PlanReason::CORE_INSUFFICIENT, "CORE_INSUFFICIENT"},
    {PlanReason::LAYER_OVERWEIGHT, "LAYER_OVERWEIGHT"},
    {PlanReason::INTEGER_SHARES, "INTEGER_SHARES"},
    {PlanReason::CASH_INSUFFICIENT, "CASH_INSUFFICIENT"},
    {PlanReason::BELOW_MIN_TRADE, "BELOW_MIN_TRADE"},
    {PlanReason::STALE_PRICE, "STALE_PRICE"},
    {PlanReason::FROZEN_SYMBOL, "FROZEN_SYMBOL"},
}};

std::string ReasonName(PlanReason r) {
  for (const auto& [e, n] : kReasons) {
    if (e == r) return std::string(n);
  }
  return "?";
}

Error Bad(const std::string& where) { return MakeError(ErrorCode::ParseError, "TD-PF: " + where); }

bool Dec(const json& j, int digits, std::int64_t& raw) {
  if (!j.is_string()) return false;
  const auto v = DecimalToRaw(j.get<std::string>(), digits);
  if (!v) return false;
  raw = *v;
  return true;
}

bool MoneyOf(const json& obj, const char* key, Money& out) {
  std::int64_t raw = 0;
  if (!obj.contains(key) || !Dec(obj.at(key), 4, raw)) return false;
  out = Money::FromRaw(raw);
  return true;
}

bool QtyOf(const json& obj, const char* key, Quantity& out) {
  std::int64_t raw = 0;
  if (!obj.contains(key) || !Dec(obj.at(key), 4, raw)) return false;
  out = Quantity::FromRaw(raw);
  return true;
}

std::optional<Price> OptPrice(const json& obj, const char* key) {
  if (!obj.contains(key) || obj.at(key).is_null()) return std::nullopt;
  std::int64_t raw = 0;
  if (!Dec(obj.at(key), 4, raw)) return std::nullopt;
  return Price::FromRaw(raw);
}

std::optional<AssetClass> ClassOf(const std::string& s) {
  if (s == "A") return AssetClass::A;
  if (s == "B") return AssetClass::B;
  if (s == "C") return AssetClass::C;
  return std::nullopt;
}

std::optional<ClassMember> MemberOf(const json& j) {
  if (j.is_string() && j.get<std::string>() == "CASH") return ClassMember::Cash();
  if (j.is_number_integer()) return ClassMember::Of(InstrumentId{j.get<std::int64_t>()});
  return std::nullopt;
}

std::string MemberName(const ClassMember& m) {
  return m.IsCash() ? std::string("CASH") : std::to_string(m.instrument.conId);
}

void Cmp(std::vector<std::string>& out, const std::string& where, std::int64_t expected, std::int64_t actual) {
  if (expected != actual) {
    out.push_back(where + ": expected raw " + std::to_string(expected) + ", actual raw " + std::to_string(actual));
  }
}

void CmpDec(std::vector<std::string>& out, const json& e, const char* key, int digits, const std::string& where,
            std::int64_t actualRaw) {
  if (!e.contains(key)) return;
  std::int64_t raw = 0;
  if (!Dec(e.at(key), digits, raw)) {
    out.push_back(where + "." + key + ": expected value unreadable");
    return;
  }
  Cmp(out, where + "." + key, raw, actualRaw);
}

void CmpReasons(std::vector<std::string>& out, const json& e, const std::string& where,
                const std::vector<PlanReason>& actual) {
  if (!e.contains("reasons")) return;
  std::vector<PlanReason> sorted = actual;
  std::sort(sorted.begin(), sorted.end());
  std::string exp, act;
  for (const auto& r : e.at("reasons")) exp += r.get<std::string>() + ";";
  for (const auto r : sorted) act += ReasonName(r) + ";";
  if (exp != act) out.push_back(where + ".reasons: expected [" + exp + "], actual [" + act + "]");
}

}  // namespace

std::string ErrorCodeName(ErrorCode code) {
  switch (code) {
    case ErrorCode::NetLiqDeviation: return "NET_LIQ_DEVIATION";
    case ErrorCode::InvalidArgument: return "INVALID_ARGUMENT";
    case ErrorCode::EmptyPortfolio: return "EMPTY_PORTFOLIO";
    case ErrorCode::NotImplemented: return "NOT_IMPLEMENTED";
    default: return "ERROR_" + std::to_string(static_cast<int>(code));
  }
}

Result<EffectiveTarget> EffectiveTargetFromJson(const json& j, std::int64_t targetVersion,
                                                const std::set<InstrumentId>& frozen) {
  EffectiveTarget t;
  t.targetVersion = targetVersion;
  t.frozen = frozen;
  for (const auto cls : kAllClasses) {
    const std::string key(ToString(cls));
    std::int64_t raw = 0;
    if (!j.contains("class_share") || !Dec(j.at("class_share").at(key), 6, raw)) return Bad("effective_target.class_share." + key);
    t.classShare[cls] = Ratio::FromRaw(raw);
    for (const auto& w : j.at("weights").at(key)) {
      const auto m = MemberOf(w.at("member"));
      if (!m || !Dec(w.at("weight"), 6, raw)) return Bad("effective_target.weights." + key);
      t.memberWeights[cls].push_back(MemberWeight{*m, Ratio::FromRaw(raw)});
    }
  }
  return t;
}

Result<TdPfSample> LoadTdPf(std::string_view relativePath) {
  const auto text = ReadTestDataFile(relativePath);
  if (!text) return text.error();
  TdPfSample s;
  try {
    s.json = json::parse(text.value());
  } catch (const json::exception& ex) {
    return Bad(std::string("json: ") + ex.what());
  }
  const json& j = s.json;
  try {
    s.id = j.at("id").get<std::string>();
    s.reviewedBy = j.value("reviewed_by", json()).is_string() ? j.at("reviewed_by").get<std::string>() : "";
    s.needsInterfaceChange = j.contains("needs_interface_change");
    const json& in = j.at("input");
    const auto asOf = IsoToUtc(in.at("as_of_utc").get<std::string>());
    if (!asOf) return Bad("as_of_utc");
    const bool marketOpen = in.at("market_open").get<bool>();
    PortfolioSnapshot& snap = s.input.snapshot;
    snap.asOf = *asOf;
    s.input.now = *asOf;
    if (!MoneyOf(in, "account_cash", snap.accountCash) || !MoneyOf(in, "pending_buy_reservation", snap.pendingBuyReservation) ||
        !MoneyOf(in, "borrowed", snap.borrowed)) {
      return Bad("cash fields");
    }
    Money broker;
    if (!MoneyOf(in, "broker_net_liquidation", broker)) return Bad("broker_net_liquidation");
    snap.brokerNetLiquidation = broker;

    for (const auto& p : in.at("positions")) {
      InstrumentPosition pos;
      pos.instrument = InstrumentId{p.at("con_id").get<std::int64_t>()};
      const auto cls = ClassOf(p.at("class").get<std::string>());
      if (!cls) return Bad("position class");
      pos.assetClass = *cls;
      if (!QtyOf(p, "core", pos.core) || !QtyOf(p, "swing", pos.swing) || !QtyOf(p, "intraday", pos.intraday) ||
          !QtyOf(p, "intraday_quota", pos.intradayQuota) || !MoneyOf(p, "swing_cash", pos.swingCash) ||
          !MoneyOf(p, "intraday_cash", pos.intradayCash)) {
        return Bad("position " + std::to_string(pos.instrument.conId));
      }
      if (p.contains("intraday_unsettled_cash") && !MoneyOf(p, "intraday_unsettled_cash", pos.intradayUnsettledCash)) {
        return Bad("position " + std::to_string(pos.instrument.conId) + " intraday_unsettled_cash");  // 06 IR-03，缺省 0
      }
      pos.intradayEnabledToday = pos.intradayQuota.raw() > 0;
      pos.stopAnchor = OptPrice(p, "stop_anchor");
      pos.swingEntry = OptPrice(p, "swing_entry");
      pos.brokerAvgCost = OptPrice(p, "broker_avg_cost");
      snap.positions.push_back(pos);
    }
    for (const auto& [key, q] : in.at("quotes").items()) {
      std::int64_t con = 0;
      if (!DecimalToRaw(key, 0)) return Bad("quote key");
      con = *DecimalToRaw(key, 0);
      ResolvedPrice rp;
      const bool stale = q.at("stale").get<bool>();
      std::optional<Price> price;
      if (!marketOpen) {
        price = OptPrice(q, "last_close");
        rp.basis = PriceBasis::LastClose;
        rp.marketOpen = false;
        rp.usableForTriggers = false;
        rp.usableForOrders = false;
      } else if (stale) {
        price = OptPrice(q, "last_valid");
        rp.basis = PriceBasis::LastValidStale;
        rp.stale = true;
        rp.usableForTriggers = false;
        rp.usableForOrders = false;
      } else {
        price = OptPrice(q, "last");
        rp.basis = PriceBasis::LastTrade;
      }
      if (!price) return Bad("quote price " + key);
      rp.price = *price;
      snap.prices[InstrumentId{con}] = rp;
    }

    const json& tg = in.at("target");
    s.target.version = tg.at("version").get<std::int64_t>();
    s.target.effectiveAt = *asOf;
    for (const auto cls : kAllClasses) {
      const std::string key(ToString(cls));
      s.target.abc.percent[cls] = tg.at("abc").at(key).get<int>();
      for (const auto& w : tg.at("weights").at(key)) {
        const auto m = MemberOf(w.at("member"));
        if (!m) return Bad("target weight member");
        s.target.weights[cls].push_back(IntraClassWeight{*m, w.at("percent").get<int>()});
      }
    }
    for (const auto& f : in.at("frozen")) s.frozen.insert(InstrumentId{f.get<std::int64_t>()});
    s.frozenMode = in.value("frozen_allocation", std::string("cash_placeholder")) == "redistribute_in_class"
                       ? FrozenAllocationMode::RedistributeInClass
                       : FrozenAllocationMode::CashPlaceholder;

    if (in.contains("effective_target")) {
      s.explicitEffectiveTarget = true;
      auto et = EffectiveTargetFromJson(in.at("effective_target"), s.target.version, s.frozen);
      if (!et) return et.error();
      s.input.target = std::move(et).value();
    } else {
      EffectiveTarget& et = s.input.target;
      et.targetVersion = s.target.version;
      et.frozen = s.frozen;
      for (const auto cls : kAllClasses) {
        et.classShare[cls] = Ratio::FromRaw(static_cast<std::int64_t>(s.target.abc.percent[cls]) * 10'000);
        for (const auto& w : s.target.weights[cls]) {
          et.memberWeights[cls].push_back(MemberWeight{w.member, Ratio::FromRaw(static_cast<std::int64_t>(w.percent) * 10'000)});
        }
      }
    }
    if (!MoneyOf(in.at("fees"), "per_order", s.feePerOrder) || !MoneyOf(in.at("fees"), "per_share", s.feePerShare)) {
      return Bad("fees");
    }
  } catch (const json::exception& ex) {
    return Bad(std::string("field: ") + ex.what());
  }
  return s;
}

std::string ExpectedErrorName(const TdPfSample& sample) {
  const json& r = sample.json.at("expected").at("result");
  if (r.is_object() && r.contains("error")) return r.at("error").get<std::string>();
  return "";
}

std::vector<std::string> ComparePlan(const json& e, const RebalancePlan& a) {
  std::vector<std::string> out;
  if (e.contains("is_empty") && e.at("is_empty").get<bool>() != a.IsEmpty()) out.push_back("is_empty differs");
  CmpDec(out, e, "net_liquidation", 4, "plan", a.netLiquidation.raw());
  CmpDec(out, e, "min_trade_amount", 4, "plan", a.minTradeAmount.raw());
  CmpDec(out, e, "cash_buffer", 4, "plan", a.cashBuffer.raw());
  CmpDec(out, e, "total_estimated_fee", 4, "plan", a.totalEstimatedFee.raw());
  if (e.contains("items")) {
    const auto& items = e.at("items");
    if (items.size() != a.items.size()) {
      out.push_back("items.size: expected " + std::to_string(items.size()) + ", actual " + std::to_string(a.items.size()));
    }
    for (std::size_t i = 0; i < std::min(items.size(), a.items.size()); ++i) {
      const auto& ei = items[i];
      const auto& ai = a.items[i];
      const std::string w = "items[" + std::to_string(i) + "]";
      if (ei.contains("sequence")) Cmp(out, w + ".sequence", ei.at("sequence").get<int>(), ai.sequence);
      if (ei.contains("con_id")) Cmp(out, w + ".con_id", ei.at("con_id").get<std::int64_t>(), ai.instrument.conId);
      if (ei.contains("class") && ei.at("class").get<std::string>() != ToString(ai.assetClass)) out.push_back(w + ".class differs");
      if (ei.contains("side")) {
        const bool sell = ei.at("side").get<std::string>() == "SELL";
        if (sell != (ai.side == Side::Sell)) out.push_back(w + ".side differs");
      }
      if (ei.contains("shares")) Cmp(out, w + ".shares", ei.at("shares").get<std::int64_t>(), ai.shares);
      CmpDec(out, ei, "reference_price", 4, w, ai.referencePrice.raw());
      CmpDec(out, ei, "estimated_amount", 4, w, ai.estimatedAmount.raw());
      CmpDec(out, ei, "estimated_fee", 4, w, ai.estimatedFee.raw());
    }
  }
  if (e.contains("classes")) {
    for (const auto cls : kAllClasses) {
      const std::string key(ToString(cls));
      if (!e.at("classes").contains(key)) continue;
      const auto& ec = e.at("classes").at(key);
      const auto& ac = a.classes[cls];
      const std::string w = "classes." + key;
      CmpDec(out, ec, "target_value", 4, w, ac.targetValue.raw());
      CmpDec(out, ec, "current_value", 4, w, ac.currentValue.raw());
      CmpDec(out, ec, "projected_value", 4, w, ac.projectedValue.raw());
      CmpDec(out, ec, "projected_deviation_pp", 6, w, ac.projectedDeviationPp.raw());
      CmpReasons(out, ec, w, ac.reasons);
      if (ec.contains("unreachable") && ec.at("unreachable").get<bool>() != ac.unreachable) out.push_back(w + ".unreachable differs");
    }
  }
  if (e.contains("members")) {
    const auto& ms = e.at("members");
    if (ms.size() != a.members.size()) {
      out.push_back("members.size: expected " + std::to_string(ms.size()) + ", actual " + std::to_string(a.members.size()));
    }
    for (std::size_t i = 0; i < std::min(ms.size(), a.members.size()); ++i) {
      const auto& em = ms[i];
      const auto& am = a.members[i];
      const std::string w = "members[" + std::to_string(i) + "]";
      const auto m = MemberOf(em.at("member"));
      if (!m || *m != am.member) {
        out.push_back(w + ".member: expected " + em.at("member").dump() + ", actual " + MemberName(am.member));
        continue;
      }
      if (em.contains("class") && em.at("class").get<std::string>() != ToString(am.assetClass)) out.push_back(w + ".class differs");
      CmpDec(out, em, "member_target", 4, w, am.memberTarget.raw());
      CmpDec(out, em, "non_core_value", 4, w, am.nonCoreValue.raw());
      CmpDec(out, em, "core_target_raw", 4, w, am.coreTargetRaw.raw());
      CmpDec(out, em, "core_target_final", 4, w, am.coreTargetFinal.raw());
      CmpDec(out, em, "current_core", 4, w, am.currentCore.raw());
      if (em.contains("planned_shares")) Cmp(out, w + ".planned_shares", em.at("planned_shares").get<std::int64_t>(), am.plannedShares);
      CmpReasons(out, em, w, am.reasons);
      if (em.contains("note_nonempty") && em.at("note_nonempty").get<bool>() == am.note.empty()) out.push_back(w + ".note emptiness differs");
    }
  }
  return out;
}

std::vector<std::string> CompareValuation(const json& e, const PortfolioValuation& a) {
  std::vector<std::string> out;
  for (const auto cls : kAllClasses) {
    const std::string key(ToString(cls));
    if (e.contains("class_value")) CmpDec(out, e.at("class_value"), key.c_str(), 4, "valuation.class_value", a.classValue[cls].raw());
    if (e.contains("actual")) CmpDec(out, e.at("actual"), key.c_str(), 6, "valuation.actual", a.actual[cls].raw());
  }
  CmpDec(out, e, "class_total", 4, "valuation", a.classTotal.raw());
  CmpDec(out, e, "free_cash", 4, "valuation", a.freeCash.raw());
  return out;
}

std::vector<std::string> CompareEffectiveTarget(const json& e, const EffectiveTarget& a) {
  std::vector<std::string> out;
  for (const auto cls : kAllClasses) {
    const std::string key(ToString(cls));
    CmpDec(out, e.at("class_share"), key.c_str(), 6, "effective_target.class_share", a.classShare[cls].raw());
    const auto& ew = e.at("weights").at(key);
    if (ew.size() != a.memberWeights[cls].size()) {
      out.push_back("effective_target.weights." + key + ".size differs");
      continue;
    }
    for (std::size_t i = 0; i < ew.size(); ++i) {
      const auto m = MemberOf(ew[i].at("member"));
      const std::string w = "effective_target.weights." + key + "[" + std::to_string(i) + "]";
      if (!m || *m != a.memberWeights[cls][i].member) out.push_back(w + ".member differs");
      CmpDec(out, ew[i], "weight", 6, w, a.memberWeights[cls][i].weight.raw());
    }
  }
  return out;
}

}  // namespace ts::testing
