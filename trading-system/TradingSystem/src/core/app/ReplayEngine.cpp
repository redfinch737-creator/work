#include "app/ReplayEngine.h"

namespace ts::app {

ReplayEngine::ReplayEngine(ISettableClock& clock, BusinessEventQueue& queue) : clock_(clock), queue_(queue) {}

Status ReplayEngine::Run(const ReplayScript& script, IBusinessEventHandler& handler) {
  processed_.clear();
  for (const auto& e : script.events) (void)queue_.Post(e);  // 入队序号 = 脚本顺序（ARC-04）
  while (auto e = queue_.PopNext()) {
    if (e->time < clock_.NowUtc()) {
      return MakeError(ErrorCode::InvalidArgument, "ReplayEngine: event '" + e->name + "' is earlier than the clock");
    }
    // 先把时钟推进到事件时刻（其间到期的定时器先触发），再交给处理者；时间不倒退，AdvanceTo 必然成功
    (void)clock_.AdvanceTo(e->time);
    processed_.push_back(ProcessedEventRecord{e->time, e->category, e->sequence, e->name});
    if (auto s = handler.Handle(*e); !s) return s;
  }
  return OkStatus();
}

const std::vector<ProcessedEventRecord>& ReplayEngine::Processed() const noexcept { return processed_; }

}  // namespace ts::app
