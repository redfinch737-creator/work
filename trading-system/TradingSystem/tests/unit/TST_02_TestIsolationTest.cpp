/// @file TST_02_TestIsolationTest.cpp
/// @brief TST-02③：单元与集成测试只能读测试数据目录内的文件（ReadTestDataFile 沙箱）；TST-02①：层级前缀（Unit_/Int_/Fault_）。
///        TST-02② 每层一条运行命令（ctest -L unit/int/fault/stress/sys）与运行时间属于脚本 / CI 检查，结果见 docs/p0-test-plan.md。

#include <gtest/gtest.h>

#include "TestData.h"
#include "Trace.h"

using ts::ErrorCode;
using ts::testing::ReadTestDataFile;
using ts::testing::TestDataDir;
using ts::testing::Trace;

TEST(Unit_TST_02, T03_TestDataSandboxRejectsEscapesAndAbsolutePaths) {
  Trace({.req = "TST-02", .ac = "TST-02.AC1", .type = 'I'});
  EXPECT_EQ(ReadTestDataFile((TestDataDir() / "README.md").string()).code(), ErrorCode::InvalidArgument) << "绝对路径";
  EXPECT_EQ(ReadTestDataFile("TD-PF/../../CMakeLists.txt").code(), ErrorCode::InvalidArgument);
  EXPECT_EQ(ReadTestDataFile("").code(), ErrorCode::InvalidArgument);
  EXPECT_EQ(ReadTestDataFile("TD-PF/no-such-file.json").code(), ErrorCode::NotFound);
  EXPECT_TRUE(ReadTestDataFile("TD-PF/../TD-PF/td-pf-01-regular.json").ok()) << "规范化后仍在 testdata 内的路径允许";
}

TEST(Unit_TST_02, T04_SuiteNamesCarryLayerPrefix) {
  Trace({.req = "TST-02", .ac = "TST-02.AC1", .type = 'I'});
  const auto* unit = ::testing::UnitTest::GetInstance();
  int checked = 0;
  for (int i = 0; i < unit->total_test_suite_count(); ++i) {
    const std::string name = unit->GetTestSuite(i)->name();
    const bool ok = name.rfind("Unit_", 0) == 0 || name.rfind("Int_", 0) == 0 || name.rfind("Fault_", 0) == 0 ||
                    name.rfind("Stress_", 0) == 0 || name.rfind("Sys_", 0) == 0;
    EXPECT_TRUE(ok) << "套件名须以层级前缀开头（§9 第 2 条）：" << name;
    ++checked;
  }
  EXPECT_GT(checked, 20);
}
