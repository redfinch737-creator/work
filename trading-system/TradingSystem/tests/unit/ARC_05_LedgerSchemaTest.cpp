/// @file ARC_05_LedgerSchemaTest.cpp
/// @brief ARC-05.AC3：账本表结构中无 double 字段；列清单与 Ledger.h 文件头定义的规范化导出列一致（NFR-04）。

#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "Trace.h"
#include "domain/ledger/Ledger.h"

using namespace ts;
using ts::testing::Trace;

namespace {

std::vector<std::string> ColumnsOf(std::string_view section) {
  std::vector<std::string> cols;
  for (const auto& c : LedgerColumns()) {
    if (c.section == section) cols.emplace_back(c.column);
  }
  return cols;
}

LedgerColumnType TypeOf(std::string_view section, std::string_view column) {
  for (const auto& c : LedgerColumns()) {
    if (c.section == section && c.column == column) return c.type;
  }
  ADD_FAILURE() << "missing column " << section << "." << column;
  return LedgerColumnType::Double;
}

}  // namespace

TEST(Unit_ARC_05, T22_LedgerColumnsContainNoDouble) {
  Trace({.req = "ARC-05", .ac = "ARC-05.AC3", .type = 'U'});
  ASSERT_FALSE(LedgerColumns().empty()) << "LedgerColumns() 必须列出全部账本列";
  for (const auto& c : LedgerColumns()) {
    EXPECT_NE(c.type, LedgerColumnType::Double) << c.section << "." << c.column;
  }
}

TEST(Unit_ARC_05, T23_LedgerColumnsMatchCanonicalExportDefinition) {
  Trace({.req = "ARC-05,NFR-04", .ac = "ARC-05.AC3,NFR-04.AC1", .type = 'U'});
  EXPECT_EQ(ColumnsOf("orders"), (std::vector<std::string>{"order_id", "source", "instrument", "side", "total_qty", "filled_qty",
                                                          "status", "warning", "pending_verification"}));
  EXPECT_EQ(ColumnsOf("fills"), (std::vector<std::string>{"order_id", "fill_seq", "exec_id", "time_utc", "instrument", "side",
                                                         "qty", "price", "commission", "layer"}));
  EXPECT_EQ(ColumnsOf("positions"),
            (std::vector<std::string>{"instrument", "class", "core", "swing", "intraday", "intraday_quota", "swing_cash",
                                      "intraday_cash", "intraday_unsettled_cash", "stop_anchor", "swing_entry"}));  // 06 IR-03
  EXPECT_EQ(ColumnsOf("cash"), (std::vector<std::string>{"account_cash", "pending_buy_reservation", "borrowed"}));
}

TEST(Unit_ARC_05, T24_LedgerMonetaryColumnsUseFixedPointTypes) {
  Trace({.req = "ARC-05", .ac = "ARC-05.AC3", .type = 'U'});
  EXPECT_EQ(TypeOf("orders", "order_id"), LedgerColumnType::Int64);
  EXPECT_EQ(TypeOf("orders", "total_qty"), LedgerColumnType::FixedQuantity);
  EXPECT_EQ(TypeOf("orders", "filled_qty"), LedgerColumnType::FixedQuantity);
  EXPECT_EQ(TypeOf("orders", "warning"), LedgerColumnType::Bool);
  EXPECT_EQ(TypeOf("fills", "time_utc"), LedgerColumnType::TimestampMs);
  EXPECT_EQ(TypeOf("fills", "qty"), LedgerColumnType::FixedQuantity);
  EXPECT_EQ(TypeOf("fills", "price"), LedgerColumnType::FixedPrice);
  EXPECT_EQ(TypeOf("fills", "commission"), LedgerColumnType::FixedMoney);
  EXPECT_EQ(TypeOf("positions", "core"), LedgerColumnType::FixedQuantity);
  EXPECT_EQ(TypeOf("positions", "swing_cash"), LedgerColumnType::FixedMoney);
  EXPECT_EQ(TypeOf("positions", "intraday_unsettled_cash"), LedgerColumnType::FixedMoney);  // 06 IR-03
  EXPECT_EQ(TypeOf("positions", "stop_anchor"), LedgerColumnType::FixedPrice);
  EXPECT_EQ(TypeOf("cash", "account_cash"), LedgerColumnType::FixedMoney);
  EXPECT_EQ(TypeOf("cash", "borrowed"), LedgerColumnType::FixedMoney);
}
