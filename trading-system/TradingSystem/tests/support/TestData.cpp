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

Status VerifyTestDataManifest() {
  const fs::path manifest = TestDataDir() / "MANIFEST.sha256";
  if (!fs::exists(manifest)) {
    std::cerr << "[TST-07] testdata/MANIFEST.sha256 not found; dataset checksum verification skipped (P0: pending Agent4).\n";
    return OkStatus();
  }
  std::ifstream in(manifest);
  std::string line;
  std::string mismatches;
  int lineNo = 0;
  while (std::getline(in, line)) {
    ++lineNo;
    if (line.empty() || line[0] == '#') continue;
    const auto sep = line.find("  ");
    if (sep != 64) return MakeError(ErrorCode::ParseError, "MANIFEST line " + std::to_string(lineNo));
    const std::string expected = line.substr(0, 64);
    const std::string rel = line.substr(66);
    auto content = ReadTestDataFile(rel);
    if (!content) {
      mismatches += rel + " (" + content.error().message + "); ";
      continue;
    }
    if (Sha256Hex(content.value()) != expected) mismatches += rel + "; ";
  }
  if (!mismatches.empty()) return MakeError(ErrorCode::InvalidArgument, "SHA-256 mismatch: " + mismatches);
  return OkStatus();
}

}  // namespace ts::testing
