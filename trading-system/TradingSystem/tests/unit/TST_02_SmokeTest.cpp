/// @file TST_02_SmokeTest.cpp
/// @brief 冒烟测试：证明 GoogleTest 能运行、TradingTests 能链接 TradingCore、测试数据目录可访问（TST-02 框架）。
///        这是工具类测试（§9 第 5 条"工具类除外"），不对应业务验收点。

#include <gtest/gtest.h>

#include "TestData.h"
#include "Trace.h"
#include "domain/common/BuildInfo.h"
#include "domain/common/Result.h"

TEST(Unit_TST_02, T01_GoogleTestHarnessRunsAndLinksTradingCore) {
  ts::testing::Trace({.req = "TST-02", .type = 'U'});
  EXPECT_EQ(ts::SpecVersion(), "1.2.4");  // 06 C-07；规格书 v1.2.4（07 §5，与 Agent3 A3-02 同时合并）

  const ts::Result<int> ok = 42;
  ASSERT_TRUE(ok.ok());
  EXPECT_EQ(ok.value(), 42);

  const ts::Result<int> failed = ts::MakeError(ts::ErrorCode::NotImplemented, "smoke");
  ASSERT_FALSE(failed.ok());
  EXPECT_EQ(failed.error().code, ts::ErrorCode::NotImplemented);
  EXPECT_EQ(ts::ToString(failed.error().code), "NOT_IMPLEMENTED");
}

TEST(Unit_TST_02, T02_TestDataDirectoryIsReadableAndSandboxed) {
  ts::testing::Trace({.req = "TST-02", .type = 'U'});
  const auto readme = ts::testing::ReadTestDataFile("README.md");
  ASSERT_TRUE(readme.ok()) << readme.error().message;
  EXPECT_FALSE(readme.value().empty());

  const auto escape = ts::testing::ReadTestDataFile("../CMakeLists.txt");  // TST-02③：不得逃出 testdata/
  ASSERT_FALSE(escape.ok());
  EXPECT_EQ(escape.error().code, ts::ErrorCode::InvalidArgument);
}
