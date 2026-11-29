/// @file TST_09_FaultRegistryTest.cpp
/// @brief TST-09①：故障注入点在 Fake 实现与存储层统一注册、用名称开关；各 Fake 在注入点按约定失败。
///        TST-09② 系统测试报告格式见 docs/p0-worklist.md §7（Agent5 使用，非自动化测试）。

#include <gtest/gtest.h>

#include <regex>
#include <set>
#include <string>

#include "FakeMiscPorts.h"
#include "FakeNotifier.h"
#include "FakeStorage.h"
#include "FaultRegistry.h"
#include "Trace.h"

using namespace ts;
using namespace ts::fakes;
using ts::testing::Trace;

TEST(Unit_TST_09, T01_EnableDisableClearByName) {
  Trace({.req = "TST-09", .ac = "TST-09.AC1", .type = 'I'});
  FaultRegistry r;
  EXPECT_FALSE(r.IsEnabled(fault::kStorageWriteFail));
  r.Enable(fault::kStorageWriteFail, FaultSpec{.remainingHits = 3});
  EXPECT_TRUE(r.IsEnabled(fault::kStorageWriteFail));
  ASSERT_TRUE(r.Spec(fault::kStorageWriteFail).has_value());
  EXPECT_EQ(r.Spec(fault::kStorageWriteFail)->remainingHits, 3);
  r.Enable(fault::kBrokerInjectError, FaultSpec{.remainingHits = 1, .errorCode = 1100});
  EXPECT_EQ(r.Spec(fault::kBrokerInjectError)->errorCode, 1100);
  r.Disable(fault::kStorageWriteFail);
  EXPECT_FALSE(r.IsEnabled(fault::kStorageWriteFail));
  EXPECT_TRUE(r.IsEnabled(fault::kBrokerInjectError));
  r.Clear();
  EXPECT_FALSE(r.IsEnabled(fault::kBrokerInjectError));
  EXPECT_FALSE(r.Spec(fault::kBrokerInjectError).has_value());
}

TEST(Unit_TST_09, T02_HitConsumesRemainingHits) {
  Trace({.req = "TST-09", .ac = "TST-09.AC1", .type = 'I'});
  FaultRegistry r;
  r.Enable(fault::kStorageWriteFail, FaultSpec{.remainingHits = 2});
  EXPECT_TRUE(r.Hit(fault::kStorageWriteFail));
  EXPECT_TRUE(r.Hit(fault::kStorageWriteFail));
  EXPECT_FALSE(r.Hit(fault::kStorageWriteFail));
  EXPECT_EQ(r.HitCount(fault::kStorageWriteFail), 2);
}

TEST(Unit_TST_09, T03_NegativeRemainingHitsMeansAlways) {
  Trace({.req = "TST-09", .ac = "TST-09.AC1", .type = 'I'});
  FaultRegistry r;
  r.Enable(fault::kNotifierFail, FaultSpec{.remainingHits = -1});
  for (int i = 0; i < 5; ++i) EXPECT_TRUE(r.Hit(fault::kNotifierFail));
  EXPECT_EQ(r.HitCount(fault::kNotifierFail), 5);
}

TEST(Unit_TST_09, T04_DisabledPointNeverHits) {
  Trace({.req = "TST-09", .ac = "TST-09.AC1", .type = 'I'});
  FaultRegistry r;
  EXPECT_FALSE(r.Hit(fault::kBrokerDropAck));
  EXPECT_FALSE(r.Hit("no.such_point"));
  EXPECT_EQ(r.HitCount(fault::kBrokerDropAck), 0);
}

TEST(Unit_TST_09, T05_RegisteredNamesAreUniqueAndDotted) {
  Trace({.req = "TST-09", .ac = "TST-09.AC1", .type = 'I'});
  const std::string_view names[] = {fault::kBrokerDisconnectAfterPlace, fault::kBrokerDropAck,   fault::kBrokerDropCancelAck,
                                    fault::kBrokerDuplicateExec,       fault::kBrokerReorderNext, fault::kBrokerInjectError,
                                    fault::kBrokerDelayNext,           fault::kStorageWriteFail, fault::kStorageLocked,
                                    fault::kStorageIntegrityFail,      fault::kJournalWriteFail, fault::kNotifierFail};
  std::set<std::string_view> unique(std::begin(names), std::end(names));
  EXPECT_EQ(unique.size(), std::size(names));
  const std::regex re("^[a-z]+\\.[a-z_]+$");
  for (const auto n : names) EXPECT_TRUE(std::regex_match(std::string(n), re)) << n;
  EXPECT_EQ(fault::kBrokerDisconnectAfterPlace, "broker.disconnect_after_place");  // TST-09 原文示例
}

TEST(Unit_TST_09, T06_StorageWriteFailureLeavesContentUnchanged) {
  Trace({.req = "TST-09,ARC-02", .ac = "TST-09.AC1", .type = 'I'});
  FaultRegistry r;
  FakeStorage storage(&r);
  ASSERT_TRUE(storage.PutMeta("k", "v1").ok());
  r.Enable(fault::kStorageWriteFail);
  const Status s = storage.PutMeta("k", "v2");
  ASSERT_FALSE(s.ok());
  EXPECT_EQ(s.error().code, ErrorCode::IoError);
  const auto v = storage.GetMeta("k");
  ASSERT_TRUE(v.ok());
  EXPECT_EQ(v.value(), std::optional<std::string>("v1"));
  EXPECT_TRUE(storage.PutMeta("k", "v3").ok()) << "remainingHits 默认 1：只失败一次";
}

TEST(Unit_TST_09, T07_StorageIntegrityAndLockFaults) {
  Trace({.req = "TST-09,ARC-02", .ac = "TST-09.AC1", .type = 'I'});
  FaultRegistry r;
  FakeStorage storage(&r);
  EXPECT_TRUE(storage.CheckIntegrity().ok());
  r.Enable(fault::kStorageIntegrityFail);
  EXPECT_EQ(storage.CheckIntegrity().code(), ErrorCode::IoError);
  r.Enable(fault::kStorageLocked);
  EXPECT_EQ(storage.PutMeta("k", "v").code(), ErrorCode::IoError);
}

TEST(Unit_TST_09, T08_NotifierAndJournalFaults) {
  Trace({.req = "TST-09,ARC-02", .ac = "TST-09.AC1", .type = 'I'});
  FaultRegistry r;
  FakeNotifier notifier(&r);
  FakeJournal journal(&r);
  r.Enable(fault::kNotifierFail);
  EXPECT_EQ(notifier.Notify(Notification{NotificationKind::NewEvent, "t", "b"}).code(), ErrorCode::IoError);
  EXPECT_TRUE(notifier.Sent().empty());
  r.Enable(fault::kJournalWriteFail);
  EXPECT_EQ(journal.Append("order", "{}", JournalFlush::Sync).code(), ErrorCode::IoError);
  EXPECT_TRUE(journal.Entries().empty());
}
