#include "domain/ledger/Ledger.h"

#include <array>

#include <algorithm>
#include <map>

namespace ts {

namespace {
using C = LedgerColumnType;
// 规范化账本导出的列定义（NFR-04、ARC-05.AC3）。属于格式定义（接口），不是业务逻辑。
constexpr std::array kColumns = {
    LedgerColumnInfo{"orders", "order_id", C::Int64},
    LedgerColumnInfo{"orders", "source", C::Text},
    LedgerColumnInfo{"orders", "instrument", C::Int64},
    LedgerColumnInfo{"orders", "side", C::Text},
    LedgerColumnInfo{"orders", "total_qty", C::FixedQuantity},
    LedgerColumnInfo{"orders", "filled_qty", C::FixedQuantity},
    LedgerColumnInfo{"orders", "status", C::Text},
    LedgerColumnInfo{"orders", "warning", C::Bool},
    LedgerColumnInfo{"orders", "pending_verification", C::Bool},
    LedgerColumnInfo{"fills", "order_id", C::Int64},
    LedgerColumnInfo{"fills", "fill_seq", C::Int64},
    LedgerColumnInfo{"fills", "exec_id", C::Text},
    LedgerColumnInfo{"fills", "time_utc", C::TimestampMs},
    LedgerColumnInfo{"fills", "instrument", C::Int64},
    LedgerColumnInfo{"fills", "side", C::Text},
    LedgerColumnInfo{"fills", "qty", C::FixedQuantity},
    LedgerColumnInfo{"fills", "price", C::FixedPrice},
    LedgerColumnInfo{"fills", "commission", C::FixedMoney},
    LedgerColumnInfo{"fills", "layer", C::Text},
    LedgerColumnInfo{"positions", "instrument", C::Int64},
    LedgerColumnInfo{"positions", "class", C::Text},
    LedgerColumnInfo{"positions", "core", C::FixedQuantity},
    LedgerColumnInfo{"positions", "swing", C::FixedQuantity},
    LedgerColumnInfo{"positions", "intraday", C::FixedQuantity},
    LedgerColumnInfo{"positions", "intraday_quota", C::FixedQuantity},
    LedgerColumnInfo{"positions", "swing_cash", C::FixedMoney},
    LedgerColumnInfo{"positions", "intraday_cash", C::FixedMoney},
    LedgerColumnInfo{"positions", "intraday_unsettled_cash", C::FixedMoney},  // 06 IR-03
    LedgerColumnInfo{"positions", "stop_anchor", C::FixedPrice},
    LedgerColumnInfo{"positions", "swing_entry", C::FixedPrice},
    LedgerColumnInfo{"cash", "account_cash", C::FixedMoney},
    LedgerColumnInfo{"cash", "pending_buy_reservation", C::FixedMoney},
    LedgerColumnInfo{"cash", "borrowed", C::FixedMoney},
};
}  // namespace

std::span<const LedgerColumnInfo> LedgerColumns() noexcept { return kColumns; }

namespace {

std::string Header(std::string_view section) {
  std::string line;
  for (const auto& c : kColumns) {
    if (c.section != section) continue;
    if (!line.empty()) line += ',';
    line += c.column;
  }
  return "#section " + std::string(section) + "\n" + line + "\n";
}

std::string Bool01(bool b) { return b ? "1" : "0"; }

template <class F>
std::string Opt(const std::optional<F>& v) {
  return v ? v->ToString() : std::string();
}

}  // namespace

Result<std::string> ExportCanonicalLedger(const Ledger& ledger) {
  // 文本字段不得含 ',' 与换行（格式定义见文件头）
  for (const auto& f : ledger.fills) {
    if (f.execId.find_first_of(",\r\n") != std::string::npos) {
      return MakeError(ErrorCode::InvalidArgument, "ExportCanonicalLedger: exec_id contains ',' or a line break");
    }
  }
  std::vector<const OrderRecord*> orders;
  for (const auto& o : ledger.orders) orders.push_back(&o);
  std::sort(orders.begin(), orders.end(), [](const OrderRecord* a, const OrderRecord* b) { return a->orderId < b->orderId; });
  std::vector<const LedgerFill*> fills;
  for (const auto& f : ledger.fills) fills.push_back(&f);
  std::sort(fills.begin(), fills.end(), [](const LedgerFill* a, const LedgerFill* b) {
    return a->orderId != b->orderId ? a->orderId < b->orderId : a->fillSeq < b->fillSeq;
  });
  // fill_seq = 该订单内按记账顺序从 1 编号，必须连续
  std::map<OrderId, int> expectedSeq;
  for (const auto* f : fills) {
    const int expected = ++expectedSeq[f->orderId];
    if (f->fillSeq != expected) {
      return MakeError(ErrorCode::InvalidArgument, "ExportCanonicalLedger: fill_seq of order " + std::to_string(f->orderId) + " is not 1..n");
    }
  }
  std::vector<const InstrumentPosition*> positions;
  for (const auto& p : ledger.positions) positions.push_back(&p);
  std::sort(positions.begin(), positions.end(),
            [](const InstrumentPosition* a, const InstrumentPosition* b) { return a->instrument < b->instrument; });

  std::string out = Header("orders");
  for (const auto* o : orders) {
    out += std::to_string(o->orderId) + "," + std::string(ToString(o->source)) + "," + std::to_string(o->instrument.conId) + "," +
           std::string(ToString(o->side)) + "," + o->totalQty.ToString() + "," + o->filledQty.ToString() + "," +
           std::string(ToString(o->status)) + "," + Bool01(o->warning) + "," + Bool01(o->pendingVerification) + "\n";
  }
  out += Header("fills");
  for (const auto* f : fills) {
    out += std::to_string(f->orderId) + "," + std::to_string(f->fillSeq) + "," + f->execId + "," + ToIso8601(f->time) + "," +
           std::to_string(f->instrument.conId) + "," + std::string(ToString(f->side)) + "," + f->qty.ToString() + "," +
           f->price.ToString() + "," + Opt(f->commission) + "," + std::string(ToString(f->layer)) + "\n";
  }
  out += Header("positions");
  for (const auto* p : positions) {
    out += std::to_string(p->instrument.conId) + "," + std::string(ToString(p->assetClass)) + "," + p->core.ToString() + "," +
           p->swing.ToString() + "," + p->intraday.ToString() + "," + p->intradayQuota.ToString() + "," + p->swingCash.ToString() + "," +
           p->intradayCash.ToString() + "," + p->intradayUnsettledCash.ToString() + "," + Opt(p->stopAnchor) + "," + Opt(p->swingEntry) +
           "\n";
  }
  out += Header("cash");
  out += ledger.cash.accountCash.ToString() + "," + ledger.cash.pendingBuyReservation.ToString() + "," + ledger.cash.borrowed.ToString() + "\n";
  return out;
}

}  // namespace ts
