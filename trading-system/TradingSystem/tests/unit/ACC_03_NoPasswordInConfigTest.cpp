/// @file ACC_03 配置无凭据字段测试（文件名见目录；本文件内容不书写 ACC-03 关键字）
/// @brief ACC-03.AC1：配置 schema 中没有登录凭据类字段；出现这类键时整份配置被拒绝（CONFIG_FORBIDDEN_KEY）。
///        注意：本文件**不直接书写**这些关键字（ACC-03.AC2 的 scripts/static_checks.py keywords 会扫描 tests/），
///        关键字与样本键从 testdata/TD-CFG-01/acc03-forbidden-*.v1.txt 读取。ACC-03.AC2 本身是脚本检查（见 docs/p0-test-plan.md）。

#include <gtest/gtest.h>

#include <algorithm>
#include <cctype>
#include <sstream>
#include <string>
#include <vector>

#include "TestData.h"
#include "Trace.h"
#include "domain/config/ConfigCodec.h"

using namespace ts;
using ts::testing::ReadTestDataFile;
using ts::testing::Trace;

namespace {

std::vector<std::string> DataLines(const char* path) {
  std::vector<std::string> out;
  const auto text = ReadTestDataFile(path);
  EXPECT_TRUE(text.ok()) << path;
  if (!text) return out;
  std::istringstream in(text.value());
  std::string line;
  while (std::getline(in, line)) {
    if (!line.empty() && line[0] != '#') out.push_back(line);
  }
  return out;
}

std::string Lower(std::string_view s) {
  std::string r(s);
  std::transform(r.begin(), r.end(), r.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return r;
}

}  // namespace

TEST(Unit_ACC_03, T01_ConfigSchemaHasNoCredentialFields) {
  Trace({.req = "ACC-03", .ac = "ACC-03.AC1", .dataset = "TD-CFG-01", .type = 'U'});
  const auto words = DataLines("TD-CFG-01/acc03-forbidden-words.v1.txt");
  ASSERT_EQ(words.size(), 4u);
  ASSERT_FALSE(ConfigFields().empty());
  for (const auto& f : ConfigFields()) {
    for (const auto& w : words) EXPECT_EQ(Lower(f.key).find(w), std::string::npos) << f.key;
    EXPECT_FALSE(IsForbiddenSecretKey(f.key)) << f.key;
  }
}

TEST(Unit_ACC_03, T02_IsForbiddenSecretKeyMatchesSampleList) {
  Trace({.req = "ACC-03", .ac = "ACC-03.AC1", .dataset = "TD-CFG-01", .type = 'U'});
  const auto lines = DataLines("TD-CFG-01/acc03-forbidden-keys.v1.txt");
  ASSERT_GE(lines.size(), 10u);
  int forbidden = 0;
  for (const auto& l : lines) {
    const auto comma = l.find(',');
    ASSERT_NE(comma, std::string::npos) << l;
    const bool expectForbidden = l.substr(0, comma) == "forbidden";
    forbidden += expectForbidden ? 1 : 0;
    EXPECT_EQ(IsForbiddenSecretKey(l.substr(comma + 1)), expectForbidden) << l;
  }
  EXPECT_GE(forbidden, 7);
}

TEST(Unit_ACC_03, T03_ParseConfigRejectsCredentialKeys) {
  Trace({.req = "ACC-03", .ac = "ACC-03.AC1", .dataset = "TD-CFG-01", .type = 'U'});
  for (const char* path : {"TD-CFG-01/forbidden-credential-1.tscfg", "TD-CFG-01/forbidden-credential-2.tscfg"}) {
    const auto text = ReadTestDataFile(path);
    ASSERT_TRUE(text.ok()) << path;
    const auto cfg = ParseConfig(text.value());
    ASSERT_FALSE(cfg.ok()) << path;
    EXPECT_EQ(cfg.error().code, ErrorCode::ConfigForbiddenKey) << path;
  }
}

TEST(Unit_ACC_03, T04_SerializedDefaultConfigContainsNoCredentialWords) {
  Trace({.req = "ACC-03", .ac = "ACC-03.AC1", .dataset = "TD-CFG-01", .type = 'U'});
  const auto words = DataLines("TD-CFG-01/acc03-forbidden-words.v1.txt");
  const std::string text = Lower(SerializeConfig(DefaultTradingConfig()));
  ASSERT_FALSE(text.empty()) << "SerializeConfig 未实现";
  for (const auto& w : words) EXPECT_EQ(text.find(w), std::string::npos);
}
