/// @file NFR_04_CanonicalLedgerTest.cpp
/// @brief NFR-04.AC1 的单元部分：SHA-256 标准向量（FIPS 180-4）、规范化账本导出格式（Ledger.h 文件头定义：4 节、固定列、
///        固定排序键、定点十进制文本、UTF-8、LF、末尾一个 LF）与确定性。回放两次 SHA 相同见 tests/int/ARC_04_ReplayDeterminismTest.cpp。

#include <gtest/gtest.h>

#include <algorithm>
#include <sstream>
#include <string>
#include <vector>

#include "TestHelpers.h"
#include "Trace.h"
#include "domain/common/Sha256.h"
#include "domain/ledger/Ledger.h"

using namespace ts;
using namespace ts::testing;

namespace {

OrderRecord Order(OrderId id, std::int64_t con, Side side, std::int64_t qty, std::int64_t filled, OrderStatus st) {
  OrderRecord o;
  o.orderId = id;
  o.instrument = Con(con);
  o.side = side;
  o.source = OrderSource::Rebalance;
  o.totalQty = Shares(qty);
  o.filledQty = Shares(filled);
  o.status = st;
  return o;
}

LedgerFill Fill(OrderId id, int seq, std::string execId, TimestampUtc t, std::int64_t con, Side side, std::int64_t qtyRaw,
                std::int64_t priceRaw, std::optional<Money> commission) {
  LedgerFill f;
  f.orderId = id;
  f.fillSeq = seq;
  f.execId = std::move(execId);
  f.time = t;
  f.instrument = Con(con);
  f.side = side;
  f.qty = SharesRaw(qtyRaw);
  f.price = PxRaw(priceRaw);
  f.commission = commission;
  f.layer = Layer::Core;
  return f;
}

/// 账本样本：两张订单（输入顺序故意乱序）、三笔成交、两个持仓、现金。
Ledger SampleLedger() {
  Ledger l;
  l.orders.push_back(Order(1002, 900000102, Side::Sell, 5, 0, OrderStatus::Submitted));
  l.orders.push_back(Order(1001, 900000101, Side::Buy, 10, 10, OrderStatus::Filled));
  l.fills.push_back(Fill(1001, 2, "E2", Utc(2026, 3, 9, 15, 0, 1), 900000101, Side::Buy, 60'000, 4'005'000, std::nullopt));
  l.fills.push_back(Fill(1001, 1, "E1", Utc(2026, 3, 9, 15, 0, 0), 900000101, Side::Buy, 40'000, 4'000'000, Usd(1)));
  InstrumentPosition p2;
  p2.instrument = Con(900000102);
  p2.assetClass = AssetClass::B;
  p2.core = Shares(40);
  p2.swing = Shares(60);
  p2.swingCash = Usd(18'000);
  p2.stopAnchor = PxRaw(2'333'333);
  p2.swingEntry = Px(300);
  InstrumentPosition p1;
  p1.instrument = Con(900000101);
  p1.assetClass = AssetClass::A;
  p1.core = SharesRaw(105'432);
  p1.stopAnchor = PxRaw(4'003'000);
  l.positions = {p2, p1};
  l.cash = LedgerCash{Usd(5'000), UsdRaw(0), UsdRaw(0)};
  return l;
}

std::vector<std::string> Lines(const std::string& text) {
  std::vector<std::string> out;
  std::istringstream in(text);
  std::string line;
  while (std::getline(in, line)) out.push_back(line);
  return out;
}

std::vector<std::string> Cells(const std::string& line) {
  std::vector<std::string> out;
  std::string cell;
  std::istringstream in(line);
  while (std::getline(in, cell, ',')) out.push_back(cell);
  if (!line.empty() && line.back() == ',') out.emplace_back();
  return out;
}

}  // namespace

TEST(Unit_NFR_04, T01_Sha256MatchesFips180Vectors) {
  Trace({.req = "NFR-04,TST-07", .ac = "NFR-04.AC1,TST-07.AC1", .type = 'U'});
  EXPECT_EQ(Sha256Hex(""), "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
  EXPECT_EQ(Sha256Hex("abc"), "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
  EXPECT_EQ(Sha256Hex("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq"),
            "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
  const std::string million(1'000'000, 'a');
  EXPECT_EQ(Sha256Hex(million), "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
  const auto raw = Sha256("abc");
  EXPECT_EQ(raw[0], 0xba);
  EXPECT_EQ(raw[1], 0x78);
  EXPECT_EQ(raw[31], 0xad);
}

TEST(Unit_NFR_04, T02_ExportHasFourSectionsHeadersAndLfOnly) {
  Trace({.req = "NFR-04", .ac = "NFR-04.AC1", .type = 'U'});
  const auto text = ExportCanonicalLedger(SampleLedger());
  ASSERT_TRUE(text.ok()) << text.error().message;
  const std::string& s = text.value();
  ASSERT_FALSE(s.empty());
  EXPECT_EQ(s.back(), '\n');
  EXPECT_NE(s.substr(s.size() >= 2 ? s.size() - 2 : 0), "\n\n") << "末尾只有一个 LF";
  EXPECT_EQ(s.find('\r'), std::string::npos);
  EXPECT_NE(s.substr(0, 3), "\xEF\xBB\xBF") << "无 BOM";
  const auto lines = Lines(s);
  ASSERT_EQ(lines.size(), 15u);  // 4×(节标题 + 表头) + 2 订单 + 2 成交 + 2 持仓 + 1 现金
  EXPECT_EQ(lines[0], "#section orders");
  EXPECT_EQ(lines[1], "order_id,source,instrument,side,total_qty,filled_qty,status,warning,pending_verification");
  EXPECT_EQ(lines[4], "#section fills");
  EXPECT_EQ(lines[5], "order_id,fill_seq,exec_id,time_utc,instrument,side,qty,price,commission,layer");
  EXPECT_EQ(lines[8], "#section positions");
  EXPECT_EQ(lines[9], "instrument,class,core,swing,intraday,intraday_quota,swing_cash,intraday_cash,stop_anchor,swing_entry");
  EXPECT_EQ(lines[12], "#section cash");
  EXPECT_EQ(lines[13], "account_cash,pending_buy_reservation,borrowed");
}

TEST(Unit_NFR_04, T03_ExportRowsSortedAndFormatted) {
  Trace({.req = "NFR-04", .ac = "NFR-04.AC1", .type = 'U'});
  const auto text = ExportCanonicalLedger(SampleLedger());
  ASSERT_TRUE(text.ok()) << text.error().message;
  const auto lines = Lines(text.value());
  ASSERT_EQ(lines.size(), 15u);
  // orders：按 order_id 升序；source 列的文本形式待澄清 C-03，此处不比较
  auto o1 = Cells(lines[2]);
  auto o2 = Cells(lines[3]);
  ASSERT_EQ(o1.size(), 9u);
  ASSERT_EQ(o2.size(), 9u);
  o1[1] = o2[1] = "<source>";
  EXPECT_EQ(o1, (std::vector<std::string>{"1001", "<source>", "900000101", "BUY", "10.0000", "10.0000", "Filled", "0", "0"}));
  EXPECT_EQ(o2, (std::vector<std::string>{"1002", "<source>", "900000102", "SELL", "5.0000", "0.0000", "Submitted", "0", "0"}));
  // fills：按 (order_id, fill_seq) 升序；可空字段为空串
  EXPECT_EQ(lines[6], "1001,1,E1,2026-03-09T15:00:00.000Z,900000101,BUY,4.0000,400.0000,1.0000,Core");
  EXPECT_EQ(lines[7], "1001,2,E2,2026-03-09T15:00:01.000Z,900000101,BUY,6.0000,400.5000,,Core");
  // positions：按 conId 升序
  EXPECT_EQ(lines[10], "900000101,A,10.5432,0.0000,0.0000,0.0000,0.0000,0.0000,400.3000,");
  EXPECT_EQ(lines[11], "900000102,B,40.0000,60.0000,0.0000,0.0000,18000.0000,0.0000,233.3333,300.0000");
  EXPECT_EQ(lines[14], "5000.0000,0.0000,0.0000");
}

TEST(Unit_NFR_04, T04_ExportIsDeterministicRegardlessOfInputOrder) {
  Trace({.req = "NFR-04", .ac = "NFR-04.AC1", .type = 'U'});
  Ledger a = SampleLedger();
  Ledger b = SampleLedger();
  std::reverse(b.orders.begin(), b.orders.end());
  std::reverse(b.fills.begin(), b.fills.end());
  std::reverse(b.positions.begin(), b.positions.end());
  const auto ea = ExportCanonicalLedger(a);
  const auto ea2 = ExportCanonicalLedger(a);
  const auto eb = ExportCanonicalLedger(b);
  ASSERT_TRUE(ea.ok() && ea2.ok() && eb.ok());
  EXPECT_EQ(ea.value(), ea2.value());
  EXPECT_EQ(ea.value(), eb.value());
  EXPECT_EQ(Sha256Hex(ea.value()), Sha256Hex(eb.value()));
  EXPECT_EQ(Sha256Hex(ea.value()).size(), 64u);
}

TEST(Unit_NFR_04, T05_ExportRejectsDelimiterInTextAndFillSeqGaps) {
  Trace({.req = "NFR-04", .ac = "NFR-04.AC1", .type = 'U'});
  for (const char* bad : {"E,1", "E\n1", "E\r1"}) {
    Ledger l = SampleLedger();
    l.fills[0].execId = bad;
    const auto r = ExportCanonicalLedger(l);
    ASSERT_FALSE(r.ok());
    EXPECT_EQ(r.error().code, ErrorCode::InvalidArgument);
  }
  Ledger gap = SampleLedger();
  gap.fills[0].fillSeq = 3;  // 1001 的成交序号变成 {3, 1}：不连续
  const auto r = ExportCanonicalLedger(gap);
  ASSERT_FALSE(r.ok());
  EXPECT_EQ(r.error().code, ErrorCode::InvalidArgument);
}

TEST(Unit_NFR_04, T06_EmptyLedgerExportsHeadersAndCashRow) {
  Trace({.req = "NFR-04", .ac = "NFR-04.AC1", .type = 'U'});
  const auto r = ExportCanonicalLedger(Ledger{});
  ASSERT_TRUE(r.ok()) << r.error().message;
  EXPECT_EQ(r.value(),
            "#section orders\norder_id,source,instrument,side,total_qty,filled_qty,status,warning,pending_verification\n"
            "#section fills\norder_id,fill_seq,exec_id,time_utc,instrument,side,qty,price,commission,layer\n"
            "#section positions\ninstrument,class,core,swing,intraday,intraday_quota,swing_cash,intraday_cash,stop_anchor,swing_entry\n"
            "#section cash\naccount_cash,pending_buy_reservation,borrowed\n0.0000,0.0000,0.0000\n");
}
