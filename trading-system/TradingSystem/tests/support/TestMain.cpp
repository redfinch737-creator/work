/// @file TestMain.cpp
/// @brief TradingTests 的 main：初始化 GoogleTest，并注册 TST-07 数据集校验环境（启动时校验 SHA-256，不一致即失败）。
///
/// 层级运行（TST-02②，每层一条命令；CTest 已按此注册）：
///   TradingTests --gtest_filter='Unit_*'     单元（每次构建）
///   TradingTests --gtest_filter='Int_*'      集成（每次合并前）
///   TradingTests --gtest_filter='Stress_*'   压力（阶段末）
///   TradingTests --gtest_filter='Fault_*'    故障注入（阶段末）
///   TradingTests --gtest_filter='Sys_*'      系统（Paper，需要 TradingInfra；本环境不运行）
/// 追溯（§9 第 4 条）：加 --gtest_output=xml:<文件>，再运行 scripts/trace.py。

#include <gtest/gtest.h>

#include "TestData.h"

namespace {

class TestDataManifestEnvironment final : public ::testing::Environment {
 public:
  void SetUp() override {
    const auto status = ts::testing::VerifyTestDataManifest();
    ASSERT_TRUE(status.ok()) << "[TST-07] " << status.error().message;
  }
};

}  // namespace

int main(int argc, char** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  ::testing::AddGlobalTestEnvironment(new TestDataManifestEnvironment());  // gtest 接管所有权
  return RUN_ALL_TESTS();
}
