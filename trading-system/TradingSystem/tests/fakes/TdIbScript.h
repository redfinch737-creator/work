#pragma once
/// @file TdIbScript.h
/// @brief TD-IB 回报序列文件的解析（TST-08②③）。格式详见 testdata/TD-IB/README.md。
///
/// 摘要：
/// - 序列文件 `TD-IB-nn-<名称>.jsonl`：每行一个 JSON 对象 {"t_ms": 相对时间, "cb": 回调名, "f": {字段}}，
///   可选 "after": "<请求名>#<第几次>"（如 "placeOrder#1"）——此时 t_ms 相对于该请求被调用的时刻；否则相对于脚本启动时刻。
/// - 说明文件 `TD-IB-nn-<名称>.meta.json`：来源（"manual" 或 "paper-recorded:YYYY-MM-DD"）、说明、期望的系统最终状态。
/// - 回调名使用 TWS EWrapper 名称：connectAck、connectionClosed、nextValidId、managedAccounts、orderStatus、openOrder、
///   openOrderEnd、execDetails、execDetailsEnd、commissionReport、position、positionEnd、error、currentTime、
///   marketDataType、tickPrice。
/// - 数值字段：价格 / 金额 / 股数写**十进制字符串**（如 "300.25"），避免 JSON double 精度问题；账户号用 DU0000000 等占位（TST-07）。

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "domain/common/Result.h"

namespace ts::fakes {

struct TdIbStep {
  std::int64_t tMs{0};
  std::optional<std::string> afterRequest;  ///< 如 "placeOrder"
  int afterRequestIndex{1};                 ///< "#n"，从 1 开始
  std::string callback;
  nlohmann::json fields;
  int lineNumber{0};
};

struct TdIbMeta {
  std::string id;                ///< "TD-IB-01"
  std::string title;
  std::string source;            ///< "manual" / "paper-recorded:2026-12-01"
  nlohmann::json expectedFinalState;  ///< 期望的系统最终状态（TST-08③）
};

struct TdIbScript {
  TdIbMeta meta;
  std::vector<TdIbStep> steps;   ///< 文件顺序
};

/// @brief 解析序列文件与说明文件。@return 失败：ParseError（message 含行号）、InvalidArgument（未知回调名、缺字段）
Result<TdIbScript> ParseTdIbScript(std::string_view jsonl, std::string_view metaJson);

/// @brief 已知回调名列表。
const std::vector<std::string_view>& KnownTdIbCallbacks();

}  // namespace ts::fakes
