/// @file OMS_04_SupplementTest.cpp
/// @brief P0 实现阶段补充（TST-01①）：orderRef = "PPQ-{来源码}-{本地编号}" 的格式化与解析（OMS-04，验收在 P3a），
///        来源英文名（账本 source 列，06 C-03）。

#include <gtest/gtest.h>

#include "EnumNames.h"
#include "Trace.h"
#include "domain/order/OrderTypes.h"

using namespace ts;
using namespace ts::testing;

TEST(Unit_OMS_04, T90_FormatAndParseOrderRefRoundTrip) {
  Trace({.req = "OMS-04", .type = 'U'});
  EXPECT_EQ(FormatOrderRef(OrderSource::Rebalance, 1234), "PPQ-R-1234");
  for (const auto src : {OrderSource::Auto, OrderSource::Rebalance, OrderSource::Manual, OrderSource::Protective,
                         OrderSource::IntradayObligation}) {
    const auto p = ParseOrderRef(FormatOrderRef(src, 77));
    ASSERT_TRUE(p.ok());
    EXPECT_EQ(p.value().source, src);
    EXPECT_EQ(p.value().localId, 77);
  }
}

TEST(Unit_OMS_04, T91_ParseOrderRefRejectsForeignFormats) {
  Trace({.req = "OMS-04", .type = 'U'});
  for (const char* text : {"", "PPQ-R-", "PPQ-R1234", "XYZ-R-1234", "PPQ-Z-1234", "PPQ-R-12a4", "PPQ-R-0", "PPQ-R--5",
                           "PPQ-R-99999999999999999999"}) {
    const auto p = ParseOrderRef(text);
    ASSERT_FALSE(p.ok()) << text;
    EXPECT_EQ(p.error().code, ErrorCode::ParseError) << text;
  }
}

TEST(Unit_OMS_04, T92_OrderSourceNames) {
  Trace({.req = "OMS-04,NFR-04", .type = 'U'});
  const auto names = EnumNames<OrderSource>([](OrderSource s) { return ToString(s); }, -128, 127);
  const std::map<long long, std::string> expected = {
      {'A', "Auto"}, {'F', "IntradayObligation"}, {'M', "Manual"}, {'P', "Protective"}, {'R', "Rebalance"}};
  EXPECT_EQ(names, expected);
}
