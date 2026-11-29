#pragma once
/// @file TdPf.h
/// @brief TD-PF 样本（testdata/TD-PF/*.json）的读取与逐字段比较（PF-10.AC1"完全相等"，比较规则见 06-p0-clarifications Q-27）。
///
/// 读取规则（与 testdata/TD-PF/README.md 一致）：
/// - 输入直接构造 PlannerInput（PortfolioSnapshot + EffectiveTarget），**不**调用被测的 ValuePortfolio / ComputeEffectiveTarget /
///   ResolveCurrentPrice：价格按 quotes 直接构造 ResolvedPrice（开市且未过期 → last；过期 → last_valid、两个 usable = false；
///   休市 → last_close、两个 usable = false）；有效目标若 JSON 给出 input.effective_target 则用它，否则 = Target 整数 / 100。
/// - 比较：金额 / 价格 / 股数比较 raw（10⁻⁴），比例比较 raw（10⁻⁶）；items / members 顺序参与比较；
///   reasons 按 PlanReason 声明顺序比较；expected 中缺失的字段不比较。

#include <set>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "domain/common/Result.h"
#include "domain/portfolio/Target.h"
#include "domain/portfolio/Valuation.h"
#include "domain/rebalance/EffectiveTarget.h"
#include "domain/rebalance/RebalancePlan.h"
#include "domain/rebalance/RebalancePlanner.h"

namespace ts::testing {

struct TdPfSample {
  std::string id;
  std::string reviewedBy;            ///< "Agent4"；第二人复核前 second_review 为空
  nlohmann::json json;               ///< 原文
  PlannerInput input;
  TargetVersion target;              ///< 整数 Target 与类内权重（ComputeEffectiveTarget 的输入）
  std::set<InstrumentId> frozen;
  FrozenAllocationMode frozenMode{FrozenAllocationMode::CashPlaceholder};
  bool explicitEffectiveTarget{false};
  Money feePerOrder{};
  Money feePerShare{};
  bool needsInterfaceChange{false};  ///< JSON 含 needs_interface_change（如 TD-PF-13 → IR-03）
};

/// @brief 读取一个样本（相对 testdata/ 的路径）。@return 失败：ParseError（JSON 或字段格式错误，message 说明位置）
Result<TdPfSample> LoadTdPf(std::string_view relativePath);

/// @brief 期望的错误码名（expected.result = {"error": "..."}）；成功样本返回空串。
std::string ExpectedErrorName(const TdPfSample& sample);

/// @brief ErrorCode → 名称（测试自带映射，只覆盖 TD-PF 用到的码）。
std::string ErrorCodeName(ErrorCode code);

/// @brief 逐字段比较计划，返回不一致项（空 = 完全相等）。
std::vector<std::string> ComparePlan(const nlohmann::json& expectedPlan, const RebalancePlan& actual);

/// @brief 逐字段比较估值（expected.valuation），返回不一致项。
std::vector<std::string> CompareValuation(const nlohmann::json& expectedValuation, const PortfolioValuation& actual);

/// @brief 比较有效目标（input.effective_target 格式），返回不一致项。
std::vector<std::string> CompareEffectiveTarget(const nlohmann::json& expected, const EffectiveTarget& actual);

/// @brief 把一个 EffectiveTarget JSON（input.effective_target 格式）转换为结构。@return 失败：ParseError
Result<EffectiveTarget> EffectiveTargetFromJson(const nlohmann::json& j, std::int64_t targetVersion,
                                                const std::set<InstrumentId>& frozen);

}  // namespace ts::testing
