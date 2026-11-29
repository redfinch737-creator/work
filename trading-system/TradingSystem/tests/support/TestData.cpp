#include "TestData.h"

#include <fstream>
#include <iostream>
#include <sstream>

#include "domain/common/Sha256.h"

#ifndef TS_TESTDATA_DIR
#error "TS_TESTDATA_DIR must be defined by tests/CMakeLists.txt"
#endif

namespace ts::testing {

namespace fs = std::filesystem;

fs::path TestDataDir() { return fs::path(TS_TESTDATA_DIR); }

Result<std::string> ReadTestDataFile(std::string_view relativePath) {
  const fs::path rel(relativePath);
  if (rel.empty() || rel.is_absolute()) {
    return MakeError(ErrorCode::InvalidArgument, "test data path must be relative to testdata/");
  }
  const fs::path root = fs::weakly_canonical(TestDataDir());
  const fs::path full = fs::weakly_canonical(root / rel);
  const auto rootStr = root.generic_string();
  const auto fullStr = full.generic_string();
  if (fullStr.size() <= rootStr.size() || fullStr.compare(0, rootStr.size(), rootStr) != 0 || fullStr[rootStr.size()] != '/') {
    return MakeError(ErrorCode::InvalidArgument, "path escapes testdata/ (TST-02③): " + std::string(relativePath));
  }
  std::ifstream in(full, std::ios::binary);
  if (!in) return MakeError(ErrorCode::NotFound, "test data not found: " + fullStr);
  std::ostringstream ss;
  ss << in.rdbuf();
  if (!in.good() && !in.eof()) return MakeError(ErrorCode::IoError, "read failed: " + fullStr);
  return ss.str();
}

Status VerifyManifestText(std::string_view manifest, const std::function<Result<std::string>(std::string_view)>& readFile) {
  std::string mismatches;
  int lineNo = 0;
  std::size_t pos = 0;
  const auto isHex = [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); };
  while (pos < manifest.size()) {
    std::size_t eol = manifest.find('\n', pos);
    if (eol == std::string_view::npos) eol = manifest.size();
    std::string_view line = manifest.substr(pos, eol - pos);
    pos = eol + 1;
    ++lineNo;
    if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
    if (line.empty() || line[0] == '#') continue;
    if (line.size() <= 66 || line.substr(64, 2) != "  ") return MakeError(ErrorCode::ParseError, "MANIFEST line " + std::to_string(lineNo));
    const std::string_view expected = line.substr(0, 64);
    for (const char c : expected) {
      if (!isHex(c)) return MakeError(ErrorCode::ParseError, "MANIFEST line " + std::to_string(lineNo) + ": digest is not lowercase hex");
    }
    const std::string_view rel = line.substr(66);
    const auto content = readFile(rel);
    if (!content) {
      mismatches += std::string(rel) + " (" + content.error().message + "); ";
      continue;
    }
    if (Sha256Hex(content.value()) != expected) mismatches += std::string(rel) + "; ";
  }
  if (!mismatches.empty()) return MakeError(ErrorCode::InvalidArgument, "SHA-256 mismatch: " + mismatches);
  return OkStatus();
}

Status VerifyTestDataManifest() {
  const fs::path manifest = TestDataDir() / "MANIFEST.sha256";
  if (!fs::exists(manifest)) {
    std::cerr << "[TST-07] testdata/MANIFEST.sha256 not found; dataset checksum verification skipped.\n";
    return OkStatus();
  }
  std::ifstream in(manifest, std::ios::binary);
  std::ostringstream ss;
  ss << in.rdbuf();
  return VerifyManifestText(ss.str(), [](std::string_view rel) { return ReadTestDataFile(rel); });
}

}  // namespace ts::testing
