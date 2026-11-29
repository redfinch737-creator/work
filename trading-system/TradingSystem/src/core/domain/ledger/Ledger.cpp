#include "domain/ledger/Ledger.h"

#include <array>

#include "domain/common/Stub.h"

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
    LedgerColumnInfo{"positions", "stop_anchor", C::FixedPrice},
    LedgerColumnInfo{"positions", "swing_entry", C::FixedPrice},
    LedgerColumnInfo{"cash", "account_cash", C::FixedMoney},
    LedgerColumnInfo{"cash", "pending_buy_reservation", C::FixedMoney},
    LedgerColumnInfo{"cash", "borrowed", C::FixedMoney},
};
}  // namespace

std::span<const LedgerColumnInfo> LedgerColumns() noexcept { return kColumns; }

Result<std::string> ExportCanonicalLedger(const Ledger& /*ledger*/) { TS_NOT_IMPLEMENTED(); }

}  // namespace ts
