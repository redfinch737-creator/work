/// @file TST_07_TestDataManifestTest.cpp
/// @brief TST-07：数据集 SHA-256 清单覆盖全部数据文件且与内容一致；篡改可被检出；testdata 中只有占位账户号；每个数据集目录有 README。
///        只读 testdata/ 内的文件（TST-02③）。启动时的全局校验见 tests/support/TestMain.cpp。

#include <gtest/gtest.h>

#include <filesystem>
#include <map>
#include <regex>
#include <set>
#include <sstream>

#include "TestData.h"
#include "Trace.h"
#include "domain/common/Sha256.h"

using namespace ts;
using ts::testing::ReadTestDataFile;
using ts::testing::TestDataDir;
using ts::testing::Trace;
using ts::testing::VerifyManifestText;

namespace {

std::map<std::string, std::string> ManifestEntries() {
  std::map<std::string, std::string> m;
  const auto text = ReadTestDataFile("MANIFEST.sha256");
  EXPECT_TRUE(text.ok()) << "testdata/MANIFEST.sha256 缺失（运行 scripts/make_manifest.py）";
  if (!text) return m;
  std::istringstream in(text.value());
  std::string line;
  const std::regex re("^[0-9a-f]{64}  [^ ].*$");
  while (std::getline(in, line)) {
    if (line.empty() || line[0] == '#') continue;
    EXPECT_TRUE(std::regex_match(line, re)) << "清单行格式错误：" << line;
    m[line.substr(66)] = line.substr(0, 64);
  }
  return m;
}

std::set<std::string> DataFiles() {
  namespace fs = std::filesystem;
  std::set<std::string> files;
  const fs::path root = TestDataDir();
  for (const auto& e : fs::recursive_directory_iterator(root)) {
    if (!e.is_regular_file()) continue;
    const auto rel = fs::relative(e.path(), root);
    const std::string name = rel.filename().string();
    bool real = false;
    for (const auto& part : rel) real = real || part == "real";
    // REVIEW.md（复核记录）与 README 一样是说明文件、不列入清单（07 §3 D-12④：复核记录另建 REVIEW.md，样本文件不原地修改）
    if (name == "README.md" || name == "REVIEW.md" || name == "MANIFEST.sha256" || real) continue;
    files.insert(rel.generic_string());
  }
  return files;
}

}  // namespace

TEST(Unit_TST_07, T01_StartupManifestVerificationPasses) {
  Trace({.req = "TST-07", .ac = "TST-07.AC1", .type = 'I'});
  const Status s = ts::testing::VerifyTestDataManifest();
  EXPECT_TRUE(s.ok()) << (s.ok() ? "" : s.error().message);
}

TEST(Unit_TST_07, T02_ManifestListsEveryDataFile) {
  Trace({.req = "TST-07", .ac = "TST-07.AC1", .type = 'I'});
  const auto entries = ManifestEntries();
  const auto files = DataFiles();
  ASSERT_FALSE(files.empty());
  for (const auto& f : files) EXPECT_EQ(entries.count(f), 1u) << "未登记到清单：" << f;
  for (const auto& [path, hash] : entries) EXPECT_EQ(files.count(path), 1u) << "清单中的文件不存在：" << path;
}

TEST(Unit_TST_07, T03_EachManifestDigestMatchesContent) {
  Trace({.req = "TST-07", .ac = "TST-07.AC1", .type = 'I'});
  const auto entries = ManifestEntries();
  ASSERT_FALSE(entries.empty());
  for (const auto& [path, hash] : entries) {
    const auto content = ReadTestDataFile(path);
    ASSERT_TRUE(content.ok()) << path;
    EXPECT_EQ(Sha256Hex(content.value()), hash) << path;
  }
}

TEST(Unit_TST_07, T04_TamperedCopyIsDetected) {
  // 06 IR-05：用校验器的纯函数版本 VerifyManifestText 验证校验器本身——reader 对 TD-PF-01 返回内存中的篡改副本（不改 testdata）
  Trace({.req = "TST-07", .ac = "TST-07.AC1", .dataset = "TD-PF-01", .type = 'I'});
  const std::string path = "TD-PF/td-pf-01-regular.json";
  ASSERT_EQ(ManifestEntries().count(path), 1u);
  const auto manifest = ReadTestDataFile("MANIFEST.sha256");
  ASSERT_TRUE(manifest.ok());
  const auto original = [](std::string_view rel) { return ReadTestDataFile(rel); };
  const Status clean = VerifyManifestText(manifest.value(), original);
  EXPECT_TRUE(clean.ok()) << (clean.ok() ? "" : clean.error().message);
  const auto tampering = [&](std::string_view rel) -> Result<std::string> {
    auto content = ReadTestDataFile(rel);
    if (!content || rel != path) return content;
    std::string tampered = content.value();
    const auto pos = tampered.find("\"15850\"");
    if (pos == std::string::npos) return MakeError(ErrorCode::NotFound, "sample value not found");
    tampered.replace(pos, 7, "\"15851\"");
    return tampered;
  };
  const Status s = VerifyManifestText(manifest.value(), tampering);
  ASSERT_FALSE(s.ok());
  EXPECT_EQ(s.error().code, ErrorCode::InvalidArgument);
  EXPECT_NE(s.error().message.find(path), std::string::npos) << "message 须列出被篡改的路径";
}

TEST(Unit_TST_07, T05_TestDataContainsOnlyPlaceholderAccounts) {
  Trace({.req = "TST-07", .ac = "TST-07.AC1", .type = 'I'});
  const std::regex account(R"(\b(DU|DF|U)(\d{5,9})\b)");
  for (const auto& f : DataFiles()) {
    const auto content = ReadTestDataFile(f);
    ASSERT_TRUE(content.ok()) << f;
    const std::string& s = content.value();
    for (auto it = std::sregex_iterator(s.begin(), s.end(), account); it != std::sregex_iterator(); ++it) {
      EXPECT_EQ((*it)[2].str().rfind("0000", 0), 0u) << f << ": " << (*it)[0].str();
    }
  }
}

TEST(Unit_TST_07, T06_EveryDatasetDirectoryHasReadme) {
  Trace({.req = "TST-07", .ac = "TST-07.AC1", .type = 'I'});
  for (const char* dir : {"TD-CAL-01", "TD-BAR-01", "TD-PF", "TD-CFG-01", "TD-IB"}) {
    const auto readme = ReadTestDataFile(std::string(dir) + "/README.md");
    ASSERT_TRUE(readme.ok()) << dir;
    EXPECT_NE(readme.value().find("版本"), std::string::npos) << dir << "：README 须写版本";
    EXPECT_NE(readme.value().find("来源"), std::string::npos) << dir << "：README 须写来源";
  }
}
