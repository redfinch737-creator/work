/// @file ARC_08_StartupFaultTest.cpp
/// @brief 故障注入层（Fault_，阶段末运行，TST-02①、TST-09①）：启动顺序在存储故障下"失败即停止"、不发起券商连接（ARC-08、CON-04 的安全侧）。

#include <gtest/gtest.h>

#include "FakeBroker.h"
#include "FakeClock.h"
#include "FakeMiscPorts.h"
#include "FakeNotifier.h"
#include "FakeStorage.h"
#include "FaultRegistry.h"
#include "TestHelpers.h"
#include "Trace.h"
#include "app/StartupSequence.h"

using namespace ts;
using namespace ts::testing;

namespace {

TradingConfig PaperConfig() {
  TradingConfig c;
  c.mode = RunMode::Paper;
  c.connection.mode = RunMode::Paper;
  c.connection.accountId = "DU0000001";
  return c;
}

}  // namespace

TEST(Fault_ARC_08, T01_StorageWriteFailureAbortsStartupWithoutConnect) {
  Trace({.req = "ARC-08,TST-09", .ac = "ARC-08.AC3,TST-09.AC1", .type = 'F'});
  fakes::FaultRegistry faults;
  fakes::FakeClock clock(Utc(2026, 3, 9, 12, 0));
  fakes::FakeSingleInstanceLock lock;
  fakes::FakeStorage storage(&faults);
  fakes::FakeNotifier notifier;
  fakes::FakeAppEventSink events;
  fakes::FakeBroker broker(clock, &faults);
  faults.Enable(fakes::fault::kStorageWriteFail);
  app::StartupSequence startup(lock, storage, notifier, events, clock);
  const auto r = startup.Run(PaperConfig(), std::nullopt);
  ASSERT_FALSE(r.ok());
  EXPECT_EQ(r.error().code, ErrorCode::IoError);
  EXPECT_EQ(faults.HitCount(fakes::fault::kStorageWriteFail), 1);
  EXPECT_EQ(broker.CountRequests(fakes::BrokerRequestKind::Connect), 0u);
}

TEST(Fault_ARC_08, T02_CleanShutdownMarkerWriteFailureIsReported) {
  // 正常退出标记写失败 → MarkCleanShutdown 返回 IoError；下次启动仍会识别为非正常退出（ARC-08④ 的保守方向）
  Trace({.req = "ARC-08,TST-09", .ac = "ARC-08.AC3,TST-09.AC1", .type = 'F'});
  fakes::FaultRegistry faults;
  fakes::FakeClock clock(Utc(2026, 3, 9, 12, 0));
  fakes::FakeSingleInstanceLock lock;
  fakes::FakeStorage storage(&faults);
  fakes::FakeNotifier notifier;
  fakes::FakeAppEventSink events;
  app::StartupSequence startup(lock, storage, notifier, events, clock);
  ASSERT_TRUE(startup.Run(PaperConfig(), std::nullopt).ok());
  faults.Enable(fakes::fault::kStorageWriteFail);
  EXPECT_EQ(startup.MarkCleanShutdown().code(), ErrorCode::IoError);
  app::StartupSequence next(lock, storage, notifier, events, clock);
  lock.Release();
  const auto r = next.Run(PaperConfig(), std::nullopt);
  ASSERT_TRUE(r.ok()) << r.error().message;
  EXPECT_TRUE(r.value().abnormalExitDetected);
}
