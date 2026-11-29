#include "TdIbScript.h"

#include <algorithm>
#include <charconv>

namespace ts::fakes {

namespace {

Error LineError(ErrorCode code, int line, const std::string& what) {
  return MakeError(code, "TD-IB line " + std::to_string(line) + ": " + what);
}

}  // namespace

Result<TdIbScript> ParseTdIbScript(std::string_view jsonl, std::string_view metaJson) {
  TdIbScript script;
  // ---- 说明文件 ----
  const nlohmann::json meta = nlohmann::json::parse(metaJson, nullptr, /*allow_exceptions=*/false);
  if (meta.is_discarded() || !meta.is_object()) return MakeError(ErrorCode::ParseError, "TD-IB meta: not a JSON object");
  for (const char* key : {"id", "title", "source"}) {
    if (!meta.contains(key) || !meta.at(key).is_string()) {
      return MakeError(ErrorCode::InvalidArgument, std::string("TD-IB meta: missing string field ") + key);
    }
  }
  script.meta.id = meta.at("id").get<std::string>();
  script.meta.title = meta.at("title").get<std::string>();
  script.meta.source = meta.at("source").get<std::string>();
  script.meta.expectedFinalState = meta.contains("expected_final_state") ? meta.at("expected_final_state") : nlohmann::json::object();

  // ---- 序列文件 ----
  const auto& known = KnownTdIbCallbacks();
  int lineNo = 0;
  std::size_t pos = 0;
  while (pos < jsonl.size()) {
    std::size_t eol = jsonl.find('\n', pos);
    if (eol == std::string_view::npos) eol = jsonl.size();
    std::string_view line = jsonl.substr(pos, eol - pos);
    pos = eol + 1;
    ++lineNo;
    if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
    if (line.find_first_not_of(" \t") == std::string_view::npos) continue;
    const nlohmann::json j = nlohmann::json::parse(line, nullptr, /*allow_exceptions=*/false);
    if (j.is_discarded() || !j.is_object()) return LineError(ErrorCode::ParseError, lineNo, "not a JSON object");
    if (!j.contains("t_ms") || !j.at("t_ms").is_number_integer()) return LineError(ErrorCode::InvalidArgument, lineNo, "missing integer t_ms");
    if (!j.contains("cb") || !j.at("cb").is_string()) return LineError(ErrorCode::InvalidArgument, lineNo, "missing cb");
    if (!j.contains("f") || !j.at("f").is_object()) return LineError(ErrorCode::InvalidArgument, lineNo, "missing object f");
    TdIbStep step;
    step.tMs = j.at("t_ms").get<std::int64_t>();
    step.callback = j.at("cb").get<std::string>();
    step.fields = j.at("f");
    step.lineNumber = lineNo;
    if (std::find(known.begin(), known.end(), step.callback) == known.end()) {
      return LineError(ErrorCode::InvalidArgument, lineNo, "unknown callback " + step.callback);
    }
    if (step.tMs < 0) return LineError(ErrorCode::InvalidArgument, lineNo, "negative t_ms");
    if (j.contains("after")) {
      if (!j.at("after").is_string()) return LineError(ErrorCode::InvalidArgument, lineNo, "after must be a string");
      const std::string after = j.at("after").get<std::string>();
      const auto hash = after.find('#');
      std::string name = after;
      int index = 1;
      if (hash != std::string::npos) {
        name = after.substr(0, hash);
        const char* b = after.data() + hash + 1;
        const char* e = after.data() + after.size();
        const auto res = std::from_chars(b, e, index);
        if (res.ec != std::errc{} || res.ptr != e || index < 1) return LineError(ErrorCode::InvalidArgument, lineNo, "bad after index");
      }
      static const std::vector<std::string_view> kRequests = {"connect",       "placeOrder",    "modifyOrder",    "cancelOrder",
                                                              "reqOpenOrders", "reqExecutions", "reqPositions", "reqCurrentTime"};
      if (std::find(kRequests.begin(), kRequests.end(), name) == kRequests.end()) {
        return LineError(ErrorCode::InvalidArgument, lineNo, "unknown request in after: " + name);
      }
      step.afterRequest = name;
      step.afterRequestIndex = index;
    }
    script.steps.push_back(std::move(step));
  }
  return script;
}

const std::vector<std::string_view>& KnownTdIbCallbacks() {
  static const std::vector<std::string_view> kNames = {
      "connectAck", "connectionClosed", "nextValidId", "managedAccounts", "orderStatus", "openOrder", "openOrderEnd",
      "execDetails", "execDetailsEnd", "commissionReport", "position", "positionEnd", "error", "currentTime",
      "marketDataType", "tickPrice"};
  return kNames;
}

}  // namespace ts::fakes
