#include "app/StartupSequence.h"

namespace ts::app {

StartupSequence::StartupSequence(ISingleInstanceLock& lock, IStorage& storage, INotifier& notifier, IAppEventSink& events,
                                 IClock& clock)
    : lock_(lock), storage_(storage), notifier_(notifier), events_(events), clock_(clock) {}

Result<StartupOutcome> StartupSequence::Run(const TradingConfig& config, std::optional<std::string_view> liveLast4) {
  // 1. 单实例（ARC-08①、EX-AD-01）
  if (!lock_.TryAcquire()) {
    (void)notifier_.Notify(Notification{NotificationKind::InstanceAlreadyRunning, "程序已在运行", "已有一个实例在运行，本实例退出"});
    AppEvent ev;
    ev.kind = AppEventKind::InstanceAlreadyRunning;
    ev.time = clock_.NowUtc();
    ev.summary = "ARC-08①: another instance is running";
    events_.Publish(ev);
    return MakeError(ErrorCode::InstanceAlreadyRunning, "ARC-08①: another instance is running");
  }
  // 之后任何一步失败：释放锁、不发起连接（失败即停止）
  const auto fail = [this](Error e) -> Result<StartupOutcome> {
    lock_.Release();
    return e;
  };
  // 2. 非正常退出识别（ARC-08④）：上次的标记仍是 "running" → 非正常退出；然后写入 "running"
  const auto marker = storage_.GetMeta(kShutdownMarkerKey);
  if (!marker) return fail(marker.error());
  const bool abnormal = marker.value() == std::optional<std::string>("running");
  if (auto s = storage_.PutMeta(kShutdownMarkerKey, "running"); !s) return fail(s.error());
  if (abnormal) {
    AppEvent ev;
    ev.kind = AppEventKind::AbnormalExitDetected;
    ev.time = clock_.NowUtc();
    ev.summary = "上次未正常退出（ARC-08④）：自动交易启动时保持关闭（CON-01③）";
    events_.Publish(ev);
    (void)notifier_.Notify(Notification{NotificationKind::AbnormalExitDetected, "上次未正常退出", "自动交易保持关闭，请先核对"});
  }
  // 3/4. CON-04① 与 Live 确认。06 C-04：一律按 config.mode 分支，检查用的连接配置副本的 mode = config.mode。
  //      06 Q-21：Replay 跳过 CON-04 与 Live 确认（Replay 不连接真实券商）
  if (config.mode != RunMode::Replay) {
    AccountConnectionConfig conn = config.connection;
    conn.mode = config.mode;
    if (auto s = CheckPreConnect(conn); !s) {
      AppEvent ev;
      ev.kind = AppEventKind::AccountModeMismatch;
      ev.time = clock_.NowUtc();
      ev.summary = s.error().message;
      events_.Publish(ev);
      (void)notifier_.Notify(Notification{NotificationKind::AccountModeMismatch, "账户与模式不符", "配置的模式与账户 / 端口不一致，未发起连接"});
      return fail(s.error());
    }
    // 06 Q-22：不计次数、不锁定；失败只返回错误（界面允许重新输入）
    if (auto s = VerifyLiveConfirmation(conn, liveLast4); !s) return fail(s.error());
  }
  // 5. CON-01：启动后是否允许自动交易 = 配置值（Paper 开 / Live 关；Replay 按 Paper 处理）且非 abnormalExit
  StartupOutcome out;
  out.abnormalExitDetected = abnormal;
  out.mode = config.mode;
  const bool configured = config.mode == RunMode::Live ? config.autoTradingOnStartLive : config.autoTradingOnStartPaper;
  out.autoTradingAllowedAtStart = configured && !abnormal;
  return out;
}

Status StartupSequence::MarkCleanShutdown() {
  if (auto s = storage_.PutMeta(kShutdownMarkerKey, "clean"); !s) return s;  // 写失败：下次启动仍识别为非正常退出（保守）
  lock_.Release();
  return OkStatus();
}

}  // namespace ts::app
