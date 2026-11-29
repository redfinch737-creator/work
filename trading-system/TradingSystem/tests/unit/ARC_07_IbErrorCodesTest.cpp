/// @file ARC_07_IbErrorCodesTest.cpp
/// @brief ARC-07.AC1：错误码表覆盖规格书出现的全部错误码，**每个码一个测试**（ARC-07④、CON-02、CON-07、OMS-05、DAT-06、
///        06-p0-clarifications Q-20 补充的拒单 / 撤单被拒 / 警告 / 仅提示码）；表外码 = Unknown / LogAndAlert。
///        Q-20 新增类别（撤单被拒、警告）与相应动作在 IbErrorCodes.h 中尚无枚举值 → 接口变更请求 IR-04；
///        这些码目前只断言"已登记（不是表外码）"，精确断言以注释形式保留。

#include <gtest/gtest.h>

#include <set>

#include "Trace.h"
#include "domain/broker/IbErrorCodes.h"

using namespace ts;
using ts::testing::Trace;

namespace {

void ExpectCode(int code, IbErrorCategory cat, IbErrorAction act, std::string_view msg = {}) {
  const auto info = ClassifyIbError(code, msg);
  EXPECT_EQ(info.code, code);
  EXPECT_EQ(info.category, cat) << code;
  EXPECT_EQ(info.action, act) << code;
  EXPECT_FALSE(info.meaning.empty()) << code << "：须写简短说明";
  EXPECT_FALSE(info.specRef.empty()) << code << "：须写规格书出处";
}

bool InKnownTable(int code) {
  for (const auto& e : KnownIbErrors()) {
    if (e.code == code) return true;
  }
  return false;
}

/// Q-20 新增、但缺少对应枚举值的码：已登记、不是表外码。
void ExpectRegisteredQ20(int code) {
  EXPECT_TRUE(InKnownTable(code)) << code << " 未登记到 KnownIbErrors（Q-20）";
  EXPECT_NE(ClassifyIbError(code).category, IbErrorCategory::Unknown) << code;
}

}  // namespace

#define TS_ARC07_TRACE() Trace({.req = "ARC-07", .ac = "ARC-07.AC1", .type = 'U'})

TEST(Unit_ARC_07, T01_Code100PacingThrottle) { TS_ARC07_TRACE(); ExpectCode(100, IbErrorCategory::Pacing, IbErrorAction::ThrottleBackoff); }
TEST(Unit_ARC_07, T02_Code162PacingViolation) {
  TS_ARC07_TRACE();
  ExpectCode(162, IbErrorCategory::Pacing, IbErrorAction::ThrottleBackoff, "Historical Market Data Service error message:Historical data request pacing violation");
  ExpectCode(162, IbErrorCategory::Pacing, IbErrorAction::ThrottleBackoff, "... PACING VIOLATION ...");  // 不区分大小写
}
TEST(Unit_ARC_07, T03_Code162NonPacingIsHistoricalDataError) {
  TS_ARC07_TRACE();
  const auto info = ClassifyIbError(162, "Historical Market Data Service error message:API historical data query cancelled");
  EXPECT_EQ(info.action, IbErrorAction::HistoricalDataError);
  EXPECT_NE(info.category, IbErrorCategory::Unknown);
}
TEST(Unit_ARC_07, T04_Code326ClientIdInUse) { TS_ARC07_TRACE(); ExpectCode(326, IbErrorCategory::Connection, IbErrorAction::RetrySameClientIdAfter30s); }
TEST(Unit_ARC_07, T05_Code354NoSubscription) { TS_ARC07_TRACE(); ExpectCode(354, IbErrorCategory::MarketData, IbErrorAction::MarkNoSubscription); }
TEST(Unit_ARC_07, T06_Code502SocketNotConnected) { TS_ARC07_TRACE(); ExpectCode(502, IbErrorCategory::Connection, IbErrorAction::SocketDisconnectedReconnectLater); }
TEST(Unit_ARC_07, T07_Code504NotConnected) { TS_ARC07_TRACE(); ExpectCode(504, IbErrorCategory::Connection, IbErrorAction::SocketDisconnectedReconnectLater); }
TEST(Unit_ARC_07, T08_Code1100BrokerLinkLost) { TS_ARC07_TRACE(); ExpectCode(1100, IbErrorCategory::Connection, IbErrorAction::BrokerLinkLostWait); }
TEST(Unit_ARC_07, T09_Code1101RestoredDataLost) { TS_ARC07_TRACE(); ExpectCode(1101, IbErrorCategory::Connection, IbErrorAction::RestoredResubscribeAndReconcile); }
TEST(Unit_ARC_07, T10_Code1102RestoredDataKept) { TS_ARC07_TRACE(); ExpectCode(1102, IbErrorCategory::Connection, IbErrorAction::RestoredReconcile); }
TEST(Unit_ARC_07, T11_Code1300PortChanged) { TS_ARC07_TRACE(); ExpectCode(1300, IbErrorCategory::Connection, IbErrorAction::ReconnectNewPortAndAlert); }
TEST(Unit_ARC_07, T12_Code2104InfoOnly) { TS_ARC07_TRACE(); ExpectCode(2104, IbErrorCategory::InfoOnly, IbErrorAction::LogOnly); }
TEST(Unit_ARC_07, T13_Code2106InfoOnly) { TS_ARC07_TRACE(); ExpectCode(2106, IbErrorCategory::InfoOnly, IbErrorAction::LogOnly); }
TEST(Unit_ARC_07, T14_Code2110BrokerLinkLost) { TS_ARC07_TRACE(); ExpectCode(2110, IbErrorCategory::Connection, IbErrorAction::BrokerLinkLostWait); }
TEST(Unit_ARC_07, T15_Code2158InfoOnly) { TS_ARC07_TRACE(); ExpectCode(2158, IbErrorCategory::InfoOnly, IbErrorAction::LogOnly); }
TEST(Unit_ARC_07, T16_Code10197CompetingSession) { TS_ARC07_TRACE(); ExpectCode(10197, IbErrorCategory::MarketData, IbErrorAction::MarkCompetingSession); }
TEST(Unit_ARC_07, T17_Code202OrderCancelledInfoOnly) { TS_ARC07_TRACE(); ExpectCode(202, IbErrorCategory::InfoOnly, IbErrorAction::LogOnly); }

// ---- Q-20 拒单（§4.4 第 18 行）：类别已有 OrderReject；"订单 → Inactive、告警"的动作枚举缺失（IR-04）
TEST(Unit_ARC_07, T18_Code201OrderRejected) {
  TS_ARC07_TRACE();
  EXPECT_EQ(ClassifyIbError(201).category, IbErrorCategory::OrderReject);
  ExpectRegisteredQ20(201);
  // IR-04 落实后：EXPECT_EQ(ClassifyIbError(201).action, IbErrorAction::OrderInactiveAndAlert);
}
TEST(Unit_ARC_07, T19_Code203SecurityNotAvailable) {
  TS_ARC07_TRACE();
  EXPECT_EQ(ClassifyIbError(203).category, IbErrorCategory::OrderReject);
  ExpectRegisteredQ20(203);
  // IR-04：EXPECT_EQ(ClassifyIbError(203).action, IbErrorAction::OrderInactiveAndAlert);
}
TEST(Unit_ARC_07, T20_Code110PriceNotOnTick) {
  TS_ARC07_TRACE();
  EXPECT_EQ(ClassifyIbError(110).category, IbErrorCategory::OrderReject);
  ExpectRegisteredQ20(110);
  // IR-04：EXPECT_EQ(ClassifyIbError(110).action, IbErrorAction::OrderInactiveAndAlert);
}
// ---- Q-20 撤单被拒（§4.4 第 15 行）
TEST(Unit_ARC_07, T21_Code161CancelRejectedNotCancellable) {
  TS_ARC07_TRACE();
  ExpectRegisteredQ20(161);
  // IR-04：EXPECT_EQ(ClassifyIbError(161).category, IbErrorCategory::CancelReject);
  //        EXPECT_EQ(ClassifyIbError(161).action, IbErrorAction::UseLatestBrokerStatusLogOnly);
}
TEST(Unit_ARC_07, T22_Code10148CancelRejected) {
  TS_ARC07_TRACE();
  ExpectRegisteredQ20(10148);
  // IR-04：category CancelReject / action UseLatestBrokerStatusLogOnly
}
TEST(Unit_ARC_07, T23_Code10147CancelTargetNotFound) {
  TS_ARC07_TRACE();
  ExpectRegisteredQ20(10147);  // Q-20：待契约测试核实
  // IR-04：category CancelReject / action UseLatestBrokerStatusLogOnly
}
// ---- Q-20 警告（§4.4 第 19 行）
TEST(Unit_ARC_07, T24_Code399OrderWarning) {
  TS_ARC07_TRACE();
  ExpectRegisteredQ20(399);
  // IR-04：EXPECT_EQ(ClassifyIbError(399).category, IbErrorCategory::OrderWarning);
  //        EXPECT_EQ(ClassifyIbError(399).action, IbErrorAction::WarnFlagAndAlert);
}
TEST(Unit_ARC_07, T25_Code2102ModifyStillProcessingWarning) { TS_ARC07_TRACE(); ExpectRegisteredQ20(2102); }
TEST(Unit_ARC_07, T26_Code2109OutsideRthIgnoredWarning) { TS_ARC07_TRACE(); ExpectRegisteredQ20(2109); }
TEST(Unit_ARC_07, T27_Code2137CrossSideWarning) { TS_ARC07_TRACE(); ExpectRegisteredQ20(2137); }

TEST(Unit_ARC_07, T28_UnlistedCodeIsUnknownLogAndAlert) {
  TS_ARC07_TRACE();
  const auto info = ClassifyIbError(12345, "whatever");
  EXPECT_EQ(info.code, 12345);
  EXPECT_EQ(info.category, IbErrorCategory::Unknown);
  EXPECT_EQ(info.action, IbErrorAction::LogAndAlert);
  EXPECT_FALSE(InKnownTable(12345));
}

TEST(Unit_ARC_07, T29_KnownTableCoversEverySpecCodeExactlyOnce) {
  TS_ARC07_TRACE();
  const std::set<int> required = {100, 162, 326, 354, 502, 504, 1100, 1101, 1102, 1300, 2104, 2106, 2110, 2158, 10197,
                                  201, 203, 110, 161, 10148, 10147, 202, 399, 2102, 2109, 2137};
  std::multiset<int> seen;
  for (const auto& e : KnownIbErrors()) seen.insert(e.code);
  for (int c : required) EXPECT_EQ(seen.count(c), 1u) << "错误码 " << c;
  for (const auto& e : KnownIbErrors()) {
    const auto again = ClassifyIbError(e.code, e.code == 162 ? "pacing violation" : "");
    EXPECT_EQ(again.category, e.category) << e.code;
    EXPECT_NE(e.category, IbErrorCategory::Unknown) << e.code;
  }
}
