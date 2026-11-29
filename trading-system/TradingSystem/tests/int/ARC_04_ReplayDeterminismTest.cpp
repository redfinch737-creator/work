/// @file ARC_04_ReplayDeterminismTest.cpp
/// @brief ARC-04.AC1 / NFR-04.AC1（集成）：同一输入事件序列经回放引擎运行两次，规范化账本导出的 SHA-256 相同；
///        同时间戳不同类别的事件在脚本中换序，结果仍相同（ARC-04.AC2 的集成验证，EX-AD-12）。

#include <gtest/gtest.h>

#include <map>
#include <string>

#include "FakeClock.h"
#include "TestHelpers.h"
#include "Trace.h"
#include "app/ReplayEngine.h"
#include "domain/common/Sha256.h"
#include "domain/ledger/Ledger.h"

using namespace ts;
using namespace ts::testing;

namespace {

BusinessEvent Ev(TimestampUtc t, EventCategory c, std::string name, std::map<std::string, std::string> fields) {
  BusinessEvent e;
  e.time = t;
  e.category = c;
  e.name = std::move(name);
  e.fields = std::move(fields);
  return e;
}

std::int64_t I(const BusinessEvent& e, const char* k) { return DecimalToRaw(e.fields.at(k), 0).value_or(-1); }
std::int64_t R4(const BusinessEvent& e, const char* k) { return DecimalToRaw(e.fields.at(k), 4).value_or(-1); }

/// 测试用的业务处理者：把事件记进一个最小账本（只为验证"同输入 → 同输出"，不是 OMS 实现）。
class LedgerBuildingHandler final : public app::IBusinessEventHandler {
 public:
  Status Handle(const BusinessEvent& e) override {
    if (e.name == "user:place") {
      OrderRecord o;
      o.orderId = I(e, "orderId");
      o.instrument = Con(I(e, "conId"));
      o.side = e.fields.at("side") == "BUY" ? Side::Buy : Side::Sell;
      o.source = OrderSource::Manual;
      o.totalQty = SharesRaw(R4(e, "qty"));
      o.status = OrderStatus::PendingSubmit;
      ledger.orders.push_back(o);
    } else if (e.name == "orderStatus") {
      for (auto& o : ledger.orders) {
        if (o.orderId == I(e, "orderId")) o.status = e.fields.at("status") == "Filled" ? OrderStatus::Filled : OrderStatus::Submitted;
      }
    } else if (e.name == "execDetails") {
      const OrderId id = I(e, "orderId");
      int seq = 1;
      for (const auto& f : ledger.fills) seq += f.orderId == id ? 1 : 0;
      LedgerFill f;
      f.orderId = id;
      f.fillSeq = seq;
      f.execId = e.fields.at("execId");
      f.time = e.time;
      f.instrument = Con(I(e, "conId"));
      f.qty = SharesRaw(R4(e, "shares"));
      f.price = PxRaw(R4(e, "price"));
      ledger.fills.push_back(f);
      for (auto& o : ledger.orders) {
        if (o.orderId == id) o.filledQty = SharesRaw(o.filledQty.raw() + f.qty.raw());
      }
      ledger.cash.accountCash = UsdRaw(ledger.cash.accountCash.raw() - f.qty.raw() * f.price.raw() / 10'000);
    } else if (e.name == "bar_close_1m" || e.name == "tick" || e.name == "timer:eval") {
      ++observed;
    }
    return OkStatus();
  }
  Ledger ledger;
  int observed{0};
};

std::vector<BusinessEvent> Script(bool swapSameTimestamp) {
  const auto t = Utc(2026, 3, 9, 15, 0);
  std::vector<BusinessEvent> v = {
      Ev(t, EventCategory::UserAction, "user:place", {{"orderId", "1001"}, {"conId", "900000101"}, {"side", "BUY"}, {"qty", "10"}}),
      Ev(t + Seconds(1), EventCategory::BrokerReport, "orderStatus", {{"orderId", "1001"}, {"status", "Submitted"}}),
      Ev(t + Seconds(2), EventCategory::MarketData, "tick", {{"conId", "900000101"}, {"last", "400.05"}}),
      Ev(t + Seconds(2), EventCategory::BrokerReport, "execDetails",
         {{"orderId", "1001"}, {"execId", "E-1"}, {"conId", "900000101"}, {"shares", "4"}, {"price", "400.00"}}),
      Ev(t + Seconds(2), EventCategory::Timer, "timer:eval", {}),
      Ev(t + Seconds(3), EventCategory::BrokerReport, "execDetails",
         {{"orderId", "1001"}, {"execId", "E-2"}, {"conId", "900000101"}, {"shares", "6"}, {"price", "400.05"}}),
      Ev(t + Seconds(3), EventCategory::BrokerReport, "orderStatus", {{"orderId", "1001"}, {"status", "Filled"}}),
      Ev(t + Minutes(1), EventCategory::BarClose, "bar_close_1m", {}),
  };
  if (swapSameTimestamp) std::swap(v[2], v[4]);  // 同一时刻的 tick 与 timer 在脚本中换位
  return v;
}

std::string RunOnce(bool swap, Ledger* out = nullptr) {
  fakes::FakeClock clock(Utc(2026, 3, 9, 14, 59));
  BusinessEventQueue queue;
  app::ReplayEngine engine(clock, queue);
  LedgerBuildingHandler h;
  h.ledger.cash.accountCash = Usd(10'000);
  const Status s = engine.Run(app::ReplayScript{Script(swap)}, h);
  EXPECT_TRUE(s.ok()) << (s.ok() ? "" : s.error().message);
  const auto text = ExportCanonicalLedger(h.ledger);
  EXPECT_TRUE(text.ok()) << (text.ok() ? "" : text.error().message);
  if (out != nullptr) *out = h.ledger;
  return text.ok() ? Sha256Hex(text.value()) : std::string("<export failed>");
}

}  // namespace

TEST(Int_ARC_04, T01_SameEventSequenceTwiceGivesSameLedgerSha256) {
  Trace({.req = "ARC-04,NFR-04", .ac = "ARC-04.AC1,NFR-04.AC1", .type = 'I'});
  const std::string h1 = RunOnce(false);
  const std::string h2 = RunOnce(false);
  EXPECT_EQ(h1.size(), 64u) << "Sha256Hex 必须返回 64 个十六进制字符";
  EXPECT_EQ(h1, h2);
}

TEST(Int_ARC_04, T02_ShuffledSameTimestampCategoriesGiveSameSha256) {
  Trace({.req = "ARC-04,NFR-04", .ac = "ARC-04.AC1,ARC-04.AC2", .ex = "EX-AD-12", .type = 'I'});
  Ledger ledger;
  const std::string h1 = RunOnce(false, &ledger);
  const std::string h2 = RunOnce(true);
  EXPECT_EQ(h1.size(), 64u);
  EXPECT_EQ(h1, h2);
  ASSERT_EQ(ledger.fills.size(), 2u);
  EXPECT_EQ(ledger.fills[0].execId, "E-1");
  ASSERT_EQ(ledger.orders.size(), 1u);
  EXPECT_EQ(ledger.orders[0].status, OrderStatus::Filled);
  EXPECT_EQ(ledger.orders[0].filledQty, Shares(10));
  EXPECT_EQ(ledger.cash.accountCash, UsdRaw(100'000'000 - 16'000'000 - 24'003'000));  // 10,000 − 1,600 − 2,400.30
}

TEST(Int_ARC_04, T03_DifferentInputGivesDifferentSha256) {
  // 反例：SHA 对内容敏感（防止"导出为空 / 常量"时 T01 假通过）
  Trace({.req = "ARC-04,NFR-04", .ac = "ARC-04.AC1,NFR-04.AC1", .type = 'I'});
  Ledger a, b;
  (void)RunOnce(false, &a);
  ASSERT_EQ(a.fills.size(), 2u);
  b = a;
  b.fills[1].price = PxRaw(b.fills[1].price.raw() + 1);
  const auto ea = ExportCanonicalLedger(a);
  const auto eb = ExportCanonicalLedger(b);
  ASSERT_TRUE(ea.ok() && eb.ok());
  EXPECT_NE(Sha256Hex(ea.value()), Sha256Hex(eb.value()));
}
