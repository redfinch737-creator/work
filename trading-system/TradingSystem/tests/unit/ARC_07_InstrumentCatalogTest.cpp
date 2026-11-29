/// @file ARC_07_InstrumentCatalogTest.cpp
/// @brief ARC-07.AC2：同名代码、不同交易所的两个合约不会混淆；ARC-07① 指数校验（需复核：06-p0-clarifications Q-31 需求变更）。

#include <gtest/gtest.h>

#include "FakeMiscPorts.h"
#include "TestHelpers.h"
#include "Trace.h"
#include "domain/instrument/Instrument.h"

using namespace ts;
using namespace ts::testing;

namespace {

Instrument Stk(std::int64_t con, std::string sym, std::string primary) {
  Instrument i;
  i.id = Con(con);
  i.symbol = std::move(sym);
  i.secType = SecType::Stock;
  i.exchange = "SMART";
  i.primaryExchange = std::move(primary);
  return i;
}

Instrument Ind(std::int64_t con, std::string sym, std::string exchange, SecType t = SecType::Index) {
  Instrument i;
  i.id = Con(con);
  i.symbol = std::move(sym);
  i.secType = t;
  i.exchange = std::move(exchange);
  return i;
}

}  // namespace

TEST(Unit_ARC_07, T30_SameSymbolDifferentExchangesNotConfused) {
  Trace({.req = "ARC-07", .ac = "ARC-07.AC2", .type = 'U'});
  InstrumentCatalog cat;
  ASSERT_TRUE(cat.Upsert(Stk(900000501, "ABC", "NASDAQ")).ok());
  ASSERT_TRUE(cat.Upsert(Stk(900000502, "ABC", "NYSE")).ok());
  EXPECT_EQ(cat.Size(), 2u);
  auto a = cat.FindBySymbol("ABC", SecType::Stock, "NASDAQ");
  ASSERT_TRUE(a.ok()) << a.error().message;
  EXPECT_EQ(a.value().id, Con(900000501));
  auto b = cat.FindBySymbol("ABC", SecType::Stock, "NYSE");
  ASSERT_TRUE(b.ok()) << b.error().message;
  EXPECT_EQ(b.value().id, Con(900000502));
  EXPECT_EQ(cat.ListBySymbol("ABC").size(), 2u);
  const auto g = cat.Get(Con(900000502));
  ASSERT_TRUE(g.ok());
  EXPECT_EQ(g.value().primaryExchange, "NYSE");
}

TEST(Unit_ARC_07, T31_AmbiguousAndNotFoundLookups) {
  Trace({.req = "ARC-07", .ac = "ARC-07.AC2", .type = 'U'});
  InstrumentCatalog cat;
  ASSERT_TRUE(cat.Upsert(Stk(900000501, "ABC", "NASDAQ")).ok());
  ASSERT_TRUE(cat.Upsert(Stk(900000503, "ABC", "NASDAQ")).ok());  // 同条件两个 conId
  auto r = cat.FindBySymbol("ABC", SecType::Stock, "NASDAQ");
  ASSERT_FALSE(r.ok());
  EXPECT_EQ(r.error().code, ErrorCode::Ambiguous);
  r = cat.FindBySymbol("XYZ", SecType::Stock, "NASDAQ");
  ASSERT_FALSE(r.ok());
  EXPECT_EQ(r.error().code, ErrorCode::NotFound);
  r = cat.FindBySymbol("ABC", SecType::Index, "NASDAQ");
  ASSERT_FALSE(r.ok());
  EXPECT_EQ(r.error().code, ErrorCode::NotFound);
  const auto g = cat.Get(Con(1));
  ASSERT_FALSE(g.ok());
  EXPECT_EQ(g.error().code, ErrorCode::NotFound);
}

TEST(Unit_ARC_07, T32_UpsertSameConIdUpdatesInPlace) {
  Trace({.req = "ARC-07", .ac = "ARC-07.AC2", .type = 'U'});
  InstrumentCatalog cat;
  ASSERT_TRUE(cat.Upsert(Stk(900000501, "FB", "NASDAQ")).ok());
  auto renamed = Stk(900000501, "META", "NASDAQ");
  renamed.symbolHistory.push_back(SymbolChange{Day(2022, 6, 9), "FB", "META"});
  ASSERT_TRUE(cat.Upsert(renamed).ok());
  EXPECT_EQ(cat.Size(), 1u);
  const auto g = cat.Get(Con(900000501));
  ASSERT_TRUE(g.ok());
  EXPECT_EQ(g.value().symbol, "META");
  ASSERT_EQ(g.value().symbolHistory.size(), 1u);
}

TEST(Unit_ARC_07, T33_ValidateInstrumentBasicFields) {
  Trace({.req = "ARC-07", .ac = "ARC-07.AC2", .type = 'U'});
  EXPECT_TRUE(ValidateInstrument(Stk(1, "SPY", "ARCA")).ok());
  auto bad = Stk(0, "SPY", "ARCA");
  EXPECT_EQ(ValidateInstrument(bad).code(), ErrorCode::InvalidArgument);
  bad = Stk(1, "", "ARCA");
  EXPECT_EQ(ValidateInstrument(bad).code(), ErrorCode::InvalidArgument);
  bad = Stk(1, "SPY", "ARCA");
  bad.currency = "EUR";
  EXPECT_EQ(ValidateInstrument(bad).code(), ErrorCode::InvalidArgument);
  InstrumentCatalog cat;
  EXPECT_EQ(cat.Upsert(Stk(-5, "SPY", "ARCA")).code(), ErrorCode::InvalidArgument);
  EXPECT_EQ(cat.Size(), 0u);
}

TEST(Unit_ARC_07, T34_IndexRulesPerQ31) {
  // 需复核（Q-31 需求变更）：{VIX, IND, CBOE} 通过；{NDX, IND, NASDAQ} 通过；{VIX, IND, SMART}、{SPX, IND, ""}、{VIX, STK, CBOE}、{VIX, IND, NASDAQ} 拒绝
  Trace({.req = "ARC-07", .ac = "ARC-07.AC2", .type = 'U'});
  EXPECT_TRUE(ValidateInstrument(Ind(13455763, "VIX", "CBOE")).ok());
  EXPECT_TRUE(ValidateInstrument(Ind(416904, "SPX", "CBOE")).ok());
  EXPECT_TRUE(ValidateInstrument(Ind(416843, "NDX", "NASDAQ")).ok());
  EXPECT_EQ(ValidateInstrument(Ind(13455763, "VIX", "SMART")).code(), ErrorCode::InvalidArgument);
  EXPECT_EQ(ValidateInstrument(Ind(416904, "SPX", "")).code(), ErrorCode::InvalidArgument);
  EXPECT_EQ(ValidateInstrument(Ind(13455763, "VIX", "CBOE", SecType::Stock)).code(), ErrorCode::InvalidArgument);
  EXPECT_EQ(ValidateInstrument(Ind(13455763, "VIX", "NASDAQ")).code(), ErrorCode::InvalidArgument);
}

TEST(Unit_ARC_07, T35_IndexLookupUsesExchange) {
  Trace({.req = "ARC-07", .ac = "ARC-07.AC2", .type = 'U'});
  InstrumentCatalog cat;
  ASSERT_TRUE(cat.Upsert(Ind(13455763, "VIX", "CBOE")).ok());
  ASSERT_TRUE(cat.Upsert(Stk(900000599, "VIX", "NYSE")).ok());  // 假想的同名股票
  auto i = cat.FindBySymbol("VIX", SecType::Index, "CBOE");
  ASSERT_TRUE(i.ok()) << i.error().message;
  EXPECT_EQ(i.value().id, Con(13455763));
  auto s = cat.FindBySymbol("VIX", SecType::Stock, "NYSE");
  ASSERT_TRUE(s.ok()) << s.error().message;
  EXPECT_EQ(s.value().id, Con(900000599));
}

TEST(Unit_ARC_07, T36_FakeInstrumentRepositoryHasCatalogSemantics) {
  Trace({.req = "ARC-07,ARC-02", .ac = "ARC-07.AC2,ARC-02.AC1", .type = 'U'});
  fakes::FakeInstrumentRepository repo;
  ASSERT_TRUE(repo.Upsert(Stk(900000501, "ABC", "NASDAQ")).ok());
  ASSERT_TRUE(repo.Upsert(Stk(900000502, "ABC", "NYSE")).ok());
  const auto a = repo.FindBySymbol("ABC", SecType::Stock, "NYSE");
  ASSERT_TRUE(a.ok());
  EXPECT_EQ(a.value().id, Con(900000502));
  const auto g = repo.Get(Con(900000501));
  ASSERT_TRUE(g.ok());
  EXPECT_EQ(g.value().primaryExchange, "NASDAQ");
}
