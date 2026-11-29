/// @file TST_02_SupplementTest.cpp
/// @brief P0 实现阶段补充（TST-01①）：工程版本号来自 CMake project(VERSION)（日志与追溯报告用）。

#include <gtest/gtest.h>

#include "Trace.h"
#include "domain/common/BuildInfo.h"

using namespace ts::testing;

TEST(Unit_TST_02, T90_ProjectVersionIsSemver) {
  Trace({.req = "TST-02", .type = 'U'});
  const std::string v(ts::ProjectVersion());
  ASSERT_FALSE(v.empty());
  int dots = 0;
  for (const char ch : v) {
    if (ch == '.') {
      ++dots;
    } else {
      EXPECT_TRUE(ch >= '0' && ch <= '9') << v;
    }
  }
  EXPECT_EQ(dots, 2) << v;
}
