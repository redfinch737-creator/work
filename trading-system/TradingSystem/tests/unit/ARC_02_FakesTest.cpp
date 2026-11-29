/// @file ARC_02_FakesTest.cpp
/// @brief ARC-02.AC1（Fake 部分）：每个接口都有 Fake 且按头文件"行为约定"工作（13 个接口 + ISingleInstanceLock + IAppEventSink + IFeeEstimator）。
///        真实实现（TradingInfra）的测试在 P1a。ARC-02.AC2（clang 编译）为脚本检查，见 docs/p0-test-plan.md。

#include <gtest/gtest.h>

#include <vector>

#include "FakeBroker.h"
#include "FakeClock.h"
#include "FakeMarketData.h"
#include "FakeMiscPorts.h"
#include "FakeNotifier.h"
#include "FakeStorage.h"
#include "TestHelpers.h"
#include "Trace.h"

using namespace ts;
using namespace ts::testing;

#define TS_ARC02_TRACE() Trace({.req = "ARC-02", .ac = "ARC-02.AC1", .type = 'U'})

TEST(Unit_ARC_02, T01_FakeClockFiresTimersInDueOrderWithoutRealWaiting) {
  TS_ARC02_TRACE();
  const auto t0 = Utc(2026, 3, 9, 15, 0);
  fakes::FakeClock clock(t0);
  EXPECT_EQ(clock.NowUtc(), t0);
  std::vector<std::string> fired;
  const TimerId a = clock.ScheduleAt(t0 + Seconds(10), [&](TimerId, TimestampUtc due) {
    fired.push_back("a");
    EXPECT_EQ(clock.NowUtc(), due);
    clock.ScheduleAt(t0 + Seconds(15), [&](TimerId, TimestampUtc) { fired.push_back("nested"); });  // 区间内新设的同次触发
  });
  const TimerId b = clock.ScheduleAt(t0 + Seconds(5), [&](TimerId, TimestampUtc) { fired.push_back("b"); });
  const TimerId c = clock.ScheduleAt(t0 + Seconds(5), [&](TimerId, TimestampUtc) { fired.push_back("c"); });  // 同时刻按设定顺序
  const TimerId d = clock.ScheduleAt(t0 + Seconds(30), [&](TimerId, TimestampUtc) { fired.push_back("d"); });
  EXPECT_GT(a, 0u);
  EXPECT_LT(a, b);
  EXPECT_LT(b, c);
  EXPECT_TRUE(clock.Cancel(d));
  EXPECT_FALSE(clock.Cancel(d));
  ASSERT_TRUE(clock.AdvanceTo(t0 + Seconds(20)).ok());
  EXPECT_EQ(fired, (std::vector<std::string>{"b", "c", "a", "nested"}));
  EXPECT_EQ(clock.NowUtc(), t0 + Seconds(20));
  EXPECT_EQ(clock.FiredCount(), 4u);
  ASSERT_EQ(clock.FiredLog().size(), 4u);
  EXPECT_EQ(clock.FiredLog()[0], std::make_pair(b, t0 + Seconds(5)));
  EXPECT_EQ(clock.PendingTimers(), 0u);
  EXPECT_FALSE(clock.Cancel(a)) << "已触发的不能取消";
  EXPECT_EQ(clock.AdvanceTo(t0).code(), ErrorCode::InvalidArgument) << "不能倒退";
}

TEST(Unit_ARC_02, T02_FakeClockPastDueTimerFiresOnAdvanceByZero) {
  TS_ARC02_TRACE();
  const auto t0 = Utc(2026, 3, 9, 15, 0);
  fakes::FakeClock clock(t0);
  int n = 0;
  clock.ScheduleAt(t0 - Seconds(1), [&](TimerId, TimestampUtc) { ++n; });
  EXPECT_EQ(n, 0) << "不同步调用";
  ASSERT_TRUE(clock.AdvanceBy(Duration{0}).ok());
  EXPECT_EQ(n, 1);
  const auto m0 = clock.MonotonicNanos();
  ASSERT_TRUE(clock.AdvanceBy(Seconds(2)).ok());
  EXPECT_EQ(clock.MonotonicNanos() - m0, 2'000'000'000);
}

TEST(Unit_ARC_02, T03_FakeStorageMetaTargetsAndLedger) {
  TS_ARC02_TRACE();
  fakes::FakeStorage s;
  auto m = s.GetMeta("x");
  ASSERT_TRUE(m.ok());
  EXPECT_FALSE(m.value().has_value());
  ASSERT_TRUE(s.PutMeta("x", "1").ok());
  m = s.GetMeta("x");
  ASSERT_TRUE(m.ok());
  EXPECT_EQ(m.value(), std::optional<std::string>("1"));
  s.SeedMeta("seeded", "running");
  EXPECT_EQ(s.GetMeta("seeded").value(), std::optional<std::string>("running"));
  TargetVersion v2;
  v2.version = 2;
  TargetVersion v1;
  v1.version = 1;
  ASSERT_TRUE(s.SaveTargetVersion(v2).ok());
  ASSERT_TRUE(s.SaveTargetVersion(v1).ok());
  EXPECT_EQ(s.SaveTargetVersion(v1).code(), ErrorCode::AlreadyExists);
  const auto all = s.LoadTargetVersions();
  ASSERT_TRUE(all.ok());
  ASSERT_EQ(all.value().size(), 2u);
  EXPECT_EQ(all.value()[0].version, 1);
  EXPECT_EQ(all.value()[1].version, 2);
  const auto empty = s.LoadLedger();
  ASSERT_TRUE(empty.ok());
  EXPECT_TRUE(empty.value().orders.empty());
  Ledger l;
  l.cash.accountCash = Usd(123);
  ASSERT_TRUE(s.SaveLedger(l).ok());
  const auto back = s.LoadLedger();
  ASSERT_TRUE(back.ok());
  EXPECT_EQ(back.value().cash.accountCash, Usd(123));
  EXPECT_TRUE(s.CheckIntegrity().ok());
  EXPECT_GE(s.WriteCount(), 4u);
}

TEST(Unit_ARC_02, T04_FakeNotifierRecordsByKind) {
  TS_ARC02_TRACE();
  fakes::FakeNotifier n;
  ASSERT_TRUE(n.Notify({NotificationKind::CalendarMismatch, "日历", "2026-11-27"}).ok());
  ASSERT_TRUE(n.Notify({NotificationKind::NewEvent, "事件", ""}).ok());
  EXPECT_EQ(n.Sent().size(), 2u);
  EXPECT_EQ(n.Count(NotificationKind::CalendarMismatch), 1u);
  EXPECT_EQ(n.Count(NotificationKind::KillSwitch), 0u);
  n.Clear();
  EXPECT_TRUE(n.Sent().empty());
}

TEST(Unit_ARC_02, T05_FakeSingleInstanceLock) {
  TS_ARC02_TRACE();
  fakes::FakeSingleInstanceLock lock;
  EXPECT_TRUE(lock.TryAcquire());
  EXPECT_TRUE(lock.Held());
  lock.Release();
  EXPECT_FALSE(lock.Held());
  lock.SetHeldByOtherInstance(true);
  EXPECT_FALSE(lock.TryAcquire());
  EXPECT_FALSE(lock.Held());
}

TEST(Unit_ARC_02, T06_FakeAccountData) {
  TS_ARC02_TRACE();
  fakes::FakeAccountData a;
  EXPECT_EQ(a.Latest().code(), ErrorCode::NotFound);
  AccountSummary s;
  s.account = "DU0000001";
  s.netLiquidation = Usd(100'000);
  a.SetSummary(s);
  EXPECT_TRUE(a.RequestRefresh().ok());
  const auto l = a.Latest();
  ASSERT_TRUE(l.ok());
  EXPECT_EQ(l.value().netLiquidation, Usd(100'000));
}

TEST(Unit_ARC_02, T07_FakeSecretStore) {
  TS_ARC02_TRACE();
  fakes::FakeSecretStore s;
  EXPECT_EQ(s.Get("flex.token").code(), ErrorCode::NotFound);
  ASSERT_TRUE(s.Put("flex.token", "abc").ok());
  const auto g = s.Get("flex.token");
  ASSERT_TRUE(g.ok());
  EXPECT_EQ(g.value(), "abc");
  s.SimulateUndecryptable(true);
  EXPECT_EQ(s.Get("flex.token").code(), ErrorCode::PreconditionFailed);
}

TEST(Unit_ARC_02, T08_FakeJournal) {
  TS_ARC02_TRACE();
  fakes::FakeJournal j;
  const auto a = j.Append("order", "{\"id\":1}", JournalFlush::Sync);
  const auto b = j.Append("fill", "{\"id\":2}", JournalFlush::Immediate);
  ASSERT_TRUE(a.ok() && b.ok());
  EXPECT_LT(a.value(), b.value());
  ASSERT_EQ(j.Entries().size(), 2u);
  EXPECT_EQ(j.Entries()[1].recordType, "fill");
  EXPECT_EQ(j.Entries()[0].flush, JournalFlush::Sync);
  EXPECT_TRUE(j.Flush().ok());
}

TEST(Unit_ARC_02, T09_FakeFlexReportAndConfigStore) {
  TS_ARC02_TRACE();
  fakes::FakeFlexReport flex;
  EXPECT_EQ(flex.Download("q1").code(), ErrorCode::NotFound);
  flex.SetReport("q1", "<FlexQueryResponse/>");
  const auto d = flex.Download("q1");
  ASSERT_TRUE(d.ok());
  EXPECT_EQ(d.value(), "<FlexQueryResponse/>");

  fakes::FakeConfigStore cfg;
  EXPECT_EQ(cfg.Load().code(), ErrorCode::NotFound);
  cfg.SetStored(StoredConfig{"schema_version = 1\n", true});
  const auto l = cfg.Load();
  ASSERT_TRUE(l.ok());
  EXPECT_TRUE(l.value().integrityVerified);
  ASSERT_TRUE(cfg.Save("schema_version = 1\nmode = paper\n").ok());
  EXPECT_EQ(cfg.SaveCount(), 1u);
  const auto l2 = cfg.Load();
  ASSERT_TRUE(l2.ok());
  EXPECT_EQ(l2.value().text, "schema_version = 1\nmode = paper\n");
}

TEST(Unit_ARC_02, T10_FakeTradingCalendarReturnsSetSessionsOnly) {
  TS_ARC02_TRACE();
  fakes::FakeTradingCalendar cal;
  cal.SetSession(TradingSession{Day(2026, 3, 9), SessionKind::Regular, Utc(2026, 3, 9, 13, 30), Utc(2026, 3, 9, 20, 0), ""});
  cal.SetSession(TradingSession{Day(2026, 3, 10), SessionKind::Regular, Utc(2026, 3, 10, 13, 30), Utc(2026, 3, 10, 20, 0), ""});
  const auto s = cal.SessionOn(Day(2026, 3, 9));
  ASSERT_TRUE(s.ok());
  EXPECT_EQ(s.value().openUtc, Utc(2026, 3, 9, 13, 30));
  EXPECT_EQ(cal.SessionOn(Day(2026, 3, 11)).code(), ErrorCode::CalendarOutOfRange);
  const auto rth = cal.IsWithinRth(Utc(2026, 3, 9, 15, 0));
  ASSERT_TRUE(rth.ok());
  EXPECT_TRUE(rth.value());
  const auto n = cal.NextTradingSession(Day(2026, 3, 9));
  ASSERT_TRUE(n.ok());
  EXPECT_EQ(n.value().etDate, Day(2026, 3, 10));
  EXPECT_EQ(cal.FirstDate(), Day(2026, 3, 9));
  EXPECT_EQ(cal.LastDate(), Day(2026, 3, 10));
}

namespace {

class BarSink final : public IHistoricalDataListener {
 public:
  void OnBars(std::int64_t reqId, const std::vector<Bar>& b, bool finished) override {
    lastReq = reqId;
    bars.insert(bars.end(), b.begin(), b.end());
    done = done || finished;
  }
  void OnHeadTimestamp(std::int64_t, TimestampUtc) override {}
  void OnHistoricalError(std::int64_t, int code, const std::string&) override { errors.push_back(code); }
  std::int64_t lastReq{0};
  std::vector<Bar> bars;
  bool done{false};
  std::vector<int> errors;
};

class QuoteSink final : public IMarketDataListener {
 public:
  void OnQuote(SubscriptionId id, const QuoteTick& t) override { quotes.emplace_back(id, t.last); }
  void OnRealtimeBar(SubscriptionId, const RealtimeBar5s&) override {}
  void OnMarketDataType(SubscriptionId, MarketDataStatus s) override { statuses.push_back(s); }
  void OnMarketDataError(SubscriptionId, int code, const std::string&) override { errors.push_back(code); }
  std::vector<std::pair<SubscriptionId, std::optional<Price>>> quotes;
  std::vector<MarketDataStatus> statuses;
  std::vector<int> errors;
};

}  // namespace

TEST(Unit_ARC_02, T11_FakeHistoricalDataReturnsSeededBars) {
  TS_ARC02_TRACE();
  fakes::FakeClock clock(Utc(2026, 3, 9, 21, 0));
  fakes::FakeHistoricalData h(clock);
  BarSink sink;
  h.SetListener(&sink);
  Bar b;
  b.instrument = Con(900000001);
  b.size = BarSize::Minute1;
  b.start = Utc(2026, 3, 9, 13, 30);
  b.open = b.high = b.low = b.close = Px(10);
  Bar other = b;
  other.instrument = Con(900000002);
  h.SeedBars({b, other});
  HistoricalRequest req;
  req.reqId = 7;
  req.instrument = Con(900000001);
  req.size = BarSize::Minute1;
  req.endUtc = Utc(2026, 3, 9, 21, 0);
  req.duration = "1 D";
  ASSERT_TRUE(h.RequestBars(req).ok());
  ASSERT_TRUE(clock.AdvanceBy(Duration{0}).ok());
  EXPECT_EQ(sink.lastReq, 7);
  ASSERT_EQ(sink.bars.size(), 1u);
  EXPECT_EQ(sink.bars[0], b);
  EXPECT_TRUE(sink.done);
  EXPECT_EQ(h.RequestCount(), 1u);
}

TEST(Unit_ARC_02, T12_FakeMarketDataSubscriptionsAndInjection) {
  TS_ARC02_TRACE();
  fakes::FakeClock clock(Utc(2026, 3, 9, 15, 0));
  fakes::FakeMarketData md(clock);
  QuoteSink sink;
  md.SetListener(&sink);
  ASSERT_TRUE(md.SetMarketDataType(1).ok());
  EXPECT_EQ(md.MarketDataTypeRequests(), std::vector<int>{1});
  Instrument spy;
  spy.id = Con(756733);
  spy.symbol = "SPY";
  const auto id1 = md.SubscribeQuotes(spy);
  const auto id2 = md.SubscribeRealtimeBars(spy);
  ASSERT_TRUE(id1.ok() && id2.ok());
  EXPECT_NE(id1.value(), id2.value());
  EXPECT_EQ(md.ActiveSubscriptions(), 2u);
  EXPECT_EQ(md.SubscribeRequestCount(), 2u);
  QuoteTick t;
  t.instrument = spy.id;
  t.last = Px(500);
  md.InjectQuote(id1.value(), t);
  md.InjectMarketDataType(id1.value(), MarketDataStatus::Delayed);
  md.InjectError(id1.value(), 354, "no subscription");
  ASSERT_EQ(sink.quotes.size(), 1u);
  EXPECT_EQ(sink.quotes[0].second, std::optional<Price>(Px(500)));
  EXPECT_EQ(sink.statuses, std::vector<MarketDataStatus>{MarketDataStatus::Delayed});
  EXPECT_EQ(sink.errors, std::vector<int>{354});
  ASSERT_TRUE(md.Unsubscribe(id1.value()).ok());
  EXPECT_EQ(md.ActiveSubscriptions(), 1u);
}

namespace {

class HandshakeSink final : public IBrokerListener {
 public:
  void OnConnected() override { names.push_back("connectAck"); }
  void OnConnectionClosed() override { names.push_back("connectionClosed"); }
  void OnNextValidId(OrderId id) override { names.push_back("nextValidId:" + std::to_string(id)); }
  void OnManagedAccounts(const std::vector<std::string>& a) override { names.push_back("managedAccounts:" + (a.empty() ? "" : a[0])); }
  void OnOrderStatus(const BrokerOrderStatus&) override {}
  void OnOpenOrder(const BrokerOpenOrder&) override {}
  void OnOpenOrderEnd() override {}
  void OnExecution(const ExecutionReport&) override {}
  void OnExecutionsEnd(std::int64_t) override {}
  void OnCommission(const CommissionReport&) override {}
  void OnPosition(const BrokerPosition&) override {}
  void OnPositionEnd() override {}
  void OnError(const BrokerError&) override {}
  void OnCurrentTime(TimestampUtc) override {}
  std::vector<std::string> names;
};

}  // namespace

TEST(Unit_ARC_02, T13_FakeBrokerDefaultHandshake) {
  TS_ARC02_TRACE();
  fakes::FakeClock clock(Utc(2026, 3, 9, 13, 0));
  fakes::FakeBroker broker(clock);
  HandshakeSink sink;
  broker.SetListener(&sink);
  broker.SetHandshake(1001, {"DU0000001"});
  EXPECT_FALSE(broker.IsConnected());
  ASSERT_TRUE(broker.Connect(BrokerConnectParams{}).ok());
  ASSERT_TRUE(clock.AdvanceBy(Duration{0}).ok());
  EXPECT_TRUE(broker.IsConnected());
  EXPECT_EQ(sink.names, (std::vector<std::string>{"connectAck", "nextValidId:1001", "managedAccounts:DU0000001"}));
  broker.Disconnect();
  EXPECT_FALSE(broker.IsConnected());
  EXPECT_EQ(broker.CountRequests(fakes::BrokerRequestKind::Disconnect), 1u);
}

TEST(Unit_ARC_02, T14_FakeAppEventSinkAndFakeFeeEstimator) {
  TS_ARC02_TRACE();
  fakes::FakeAppEventSink sink;
  app::AppEvent e;
  e.kind = app::AppEventKind::CalendarMismatch;
  sink.Publish(e);
  e.kind = app::AppEventKind::RebalanceProposal;
  sink.Publish(e);
  EXPECT_EQ(sink.Events().size(), 2u);
  EXPECT_EQ(sink.Count(app::AppEventKind::CalendarMismatch), 1u);
  sink.Clear();
  EXPECT_TRUE(sink.Events().empty());

  const fakes::FakeFeeEstimator zero;
  EXPECT_EQ(zero.Estimate(Con(1), Side::Buy, 100, Px(50)), Usd(0));
  const fakes::FakeFeeEstimator fees(Usd(1), UsdRaw(50));  // 每单 1.00 + 每股 0.005
  EXPECT_EQ(fees.Estimate(Con(1), Side::Buy, 100, Px(50)), UsdRaw(15'000));  // 1 + 0.5 = 1.5
  EXPECT_EQ(fees.Estimate(Con(1), Side::Sell, 10, Px(50)), UsdRaw(10'500));
}
