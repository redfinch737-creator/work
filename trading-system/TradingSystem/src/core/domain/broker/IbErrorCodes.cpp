#include "domain/broker/IbErrorCodes.h"

namespace ts {

// P0 空实现：一律按表外错误码处理；KnownIbErrors 为空。实现阶段按 ARC-07④ 与文件头列出的错误码填表。
IbErrorInfo ClassifyIbError(int code, std::string_view /*message*/) {
  return IbErrorInfo{code, IbErrorCategory::Unknown, IbErrorAction::LogAndAlert, "", ""};
}
std::span<const IbErrorInfo> KnownIbErrors() noexcept { return {}; }

}  // namespace ts
