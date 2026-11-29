/// @file ARC_07_ConfigMigrationTest.cpp
/// @brief ARC-07.AC3：旧版本配置样本（TD-CFG-01/schema-v0，合成 schema 0，06-p0-clarifications Q-28）自动迁移到当前版本且值不变。

#include <gtest/gtest.h>

#include "TestData.h"
#include "TestHelpers.h"
#include "Trace.h"
#include "domain/config/ConfigCodec.h"

using namespace ts;
using namespace ts::testing;

namespace {

std::string Read(const char* file) {
  const auto t = ReadTestDataFile(std::string("TD-CFG-01/") + file);
  EXPECT_TRUE(t.ok()) << file;
  return t.ok() ? t.value() : std::string();
}

}  // namespace

TEST(Unit_ARC_07, T37_SchemaV0MigratesToV1WithSameValues) {
  Trace({.req = "ARC-07", .ac = "ARC-07.AC3", .dataset = "TD-CFG-01", .type = 'U'});
  const auto migrated = MigrateConfigText(Read("schema-v0.tscfg"));
  ASSERT_TRUE(migrated.ok()) << migrated.error().message;
  const auto version = ReadSchemaVersion(migrated.value());
  ASSERT_TRUE(version.ok());
  EXPECT_EQ(version.value(), kCurrentConfigSchemaVersion);
  const auto got = ParseConfig(migrated.value());
  ASSERT_TRUE(got.ok()) << got.error().message;
  const auto want = ParseConfig(Read("schema-v0.expected-v1.tscfg"));
  ASSERT_TRUE(want.ok()) << want.error().message;
  EXPECT_EQ(SerializeConfig(got.value()), SerializeConfig(want.value()));
  EXPECT_FALSE(SerializeConfig(got.value()).empty());
}

TEST(Unit_ARC_07, T38_SchemaV0MappedValuesAreExact) {
  // README 映射表：account → connection.account_id、port、client_id、deviation_threshold_pp、pnl_threshold_pct、min_trade_usd
  Trace({.req = "ARC-07", .ac = "ARC-07.AC3", .dataset = "TD-CFG-01", .type = 'U'});
  const auto migrated = MigrateConfigText(Read("schema-v0.tscfg"));
  ASSERT_TRUE(migrated.ok()) << migrated.error().message;
  const auto c = ParseConfig(migrated.value());
  ASSERT_TRUE(c.ok()) << c.error().message;
  EXPECT_EQ(c.value().schemaVersion, 1);
  EXPECT_EQ(c.value().mode, RunMode::Paper);
  EXPECT_EQ(c.value().connection.accountId, "DU0000002");
  EXPECT_EQ(c.value().connection.port, 4002);
  EXPECT_EQ(c.value().connection.clientId, 7);
  EXPECT_EQ(c.value().rebalance.weightDeviationPp, Pp(6));
  EXPECT_EQ(c.value().rebalance.classPnLPct, Pp(12));
  EXPECT_EQ(c.value().rebalance.minTrade.floor, Usd(250));
  // schema 0 中不存在的键取默认值（§4.6）
  EXPECT_EQ(c.value().rebalance.minTrade.pctOfNav, RatioRaw(2'000));
  EXPECT_EQ(c.value().rebalance.cashBuffer.floor, Usd(500));
  EXPECT_EQ(c.value().risk.stopLossPct, Pp(5));
  EXPECT_TRUE(c.value().risk.intradayLayerLocked);
}

TEST(Unit_ARC_07, T39_ReadSchemaVersion) {
  Trace({.req = "ARC-07", .ac = "ARC-07.AC3", .dataset = "TD-CFG-01", .type = 'U'});
  auto v = ReadSchemaVersion(Read("schema-v0.tscfg"));
  ASSERT_TRUE(v.ok());
  EXPECT_EQ(v.value(), 0);
  v = ReadSchemaVersion(Read("paper-ok.tscfg"));
  ASSERT_TRUE(v.ok());
  EXPECT_EQ(v.value(), 1);
  v = ReadSchemaVersion(Read("schema-v99.tscfg"));
  ASSERT_TRUE(v.ok());
  EXPECT_EQ(v.value(), 99);
  v = ReadSchemaVersion("mode = paper\n");
  ASSERT_FALSE(v.ok());
  EXPECT_EQ(v.error().code, ErrorCode::ParseError);
}

TEST(Unit_ARC_07, T40_CurrentVersionTextIsReturnedUnchanged) {
  Trace({.req = "ARC-07", .ac = "ARC-07.AC3", .dataset = "TD-CFG-01", .type = 'U'});
  const std::string text = Read("paper-ok.tscfg");
  const auto m = MigrateConfigText(text);
  ASSERT_TRUE(m.ok()) << m.error().message;
  EXPECT_EQ(m.value(), text);
}

TEST(Unit_ARC_07, T41_UnknownOrNewerSchemaIsUnsupported) {
  Trace({.req = "ARC-07", .ac = "ARC-07.AC3", .dataset = "TD-CFG-01", .type = 'U'});
  const auto m = MigrateConfigText(Read("schema-v99.tscfg"));
  ASSERT_FALSE(m.ok());
  EXPECT_EQ(m.error().code, ErrorCode::ConfigSchemaUnsupported);
  const auto p = ParseConfig(Read("schema-v99.tscfg"));
  ASSERT_FALSE(p.ok());
  EXPECT_EQ(p.error().code, ErrorCode::ConfigSchemaUnsupported);
  const auto old = ParseConfig(Read("schema-v0.tscfg"));  // 旧版本必须先迁移
  ASSERT_FALSE(old.ok());
  EXPECT_EQ(old.error().code, ErrorCode::ConfigSchemaUnsupported);
}
