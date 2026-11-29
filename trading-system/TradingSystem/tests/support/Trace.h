#pragma once
/// @file Trace.h
/// @brief 追溯标注（§9 第 2、3、4 条）：把需求编号、验收点、EX 场景、数据集、测试类型写进 GoogleTest XML 的 <property>，
///        由 scripts/trace.py 生成追溯表。
///
/// 命名规则（§9 第 2 条 + TST-02 层级前缀，提议形式见 p0-worklist 待澄清 Q-01）：
///   TEST(Unit_PF_10, T03_RoundingSellCeilNotExceedCore)  ⇔  测试编号 T-PF-10-03，层级 Unit
///   套件名 = <层级前缀>_<需求编号（短横线换成下划线）>；层级前缀 ∈ {Unit, Int, Sys, Stress, Fault}
///   测试名 = T<两位序号>_<驼峰描述>
/// 用法（在测试体第一行）：
/// @code
///   TEST(Unit_PF_10, T02_CoreTargetNegativeRedistributed) {
///     ts::testing::Trace({.req = "PF-10", .ac = "PF-10.AC2", .ex = "EX-PF-06", .dataset = "TD-PF-07", .type = 'U'});
///     ...
///   }
/// @endcode
/// 一个测试覆盖多条需求时 req / ac / ex 用逗号分隔（§9 第 2 条 RecordProperty("req", "PF-10,RSK-04")）。

#include <gtest/gtest.h>

#include <string>

namespace ts::testing {

struct TraceInfo {
  const char* req = "";      ///< 需求编号，如 "PF-10" 或 "PF-10,RSK-04"
  const char* ac = "";       ///< 验收点，如 "PF-10.AC2"
  const char* ex = "";       ///< EX 场景，如 "EX-PF-06"
  const char* dataset = "";  ///< 测试数据集，如 "TD-PF-07"
  const char* rule = "";     ///< §4 规则，如 "§4.4#13" 或 "§4.3#2"
  char type = 'U';           ///< U / I / S / P / F / M（§9 第 3 条）
};

inline void Trace(const TraceInfo& info) {
  ::testing::Test::RecordProperty("req", info.req);
  if (*info.ac) ::testing::Test::RecordProperty("ac", info.ac);
  if (*info.ex) ::testing::Test::RecordProperty("ex", info.ex);
  if (*info.dataset) ::testing::Test::RecordProperty("dataset", info.dataset);
  if (*info.rule) ::testing::Test::RecordProperty("rule", info.rule);
  ::testing::Test::RecordProperty("type", std::string(1, info.type));
}

}  // namespace ts::testing
