#pragma once
/// @file StartupSequence.h
/// @brief 程序启动顺序：单实例 → 非正常退出识别 → 模式与账户连接前检查 → Live 确认（ARC-06、ARC-08①④、CON-04①③、CON-01③）。
///
/// 顺序（每一步失败即停止，后续步骤不执行；**任何一步失败都不发起券商连接**）：
/// 1. ISingleInstanceLock::TryAcquire；失败 → 通知并发布 InstanceAlreadyRunning、返回 InstanceAlreadyRunning（ARC-08①、EX-AD-01）。
/// 2. 读 IStorage 元数据 kShutdownMarkerKey：值为 "running" → 判定上次为非正常退出（ARC-08④）；
///    然后写入 "running"。非正常退出时：autoTradingAllowedAtStart = false，发布 AbnormalExitDetected（CON-01③，P3b 验收）。
/// 3. CheckPreConnect（CON-04①）；失败 → 发布 AccountModeMismatch 并通知，返回该错误。Replay 模式跳过 3、4（06 Q-21）。
///    检查用 config.connection 的副本，其 mode 设为 config.mode（06 C-04：不读 config.connection.mode）。
/// 4. VerifyLiveConfirmation（ARC-06、CON-04③）；失败 → 返回该错误（06 Q-22：不计次数）。
/// 第 2–4 步失败时释放单实例锁（本进程随即退出）。
/// 5. 成功：返回 StartupOutcome（是否允许启动后自动交易 = 配置值（Live 用 autoTradingOnStartLive，Paper / Replay 用
///    autoTradingOnStartPaper）且 非 abnormalExit）。
/// 正常退出时调用 MarkCleanShutdown 写入 "clean"（ARC-08④）。

#include <optional>
#include <string>
#include <string_view>

#include "app/AppEvents.h"
#include "domain/account/AccountMode.h"
#include "domain/common/Result.h"
#include "domain/config/TradingConfig.h"
#include "domain/ports/IClock.h"
#include "domain/ports/INotifier.h"
#include "domain/ports/ISingleInstanceLock.h"
#include "domain/ports/IStorage.h"

namespace ts::app {

struct StartupOutcome {
  bool abnormalExitDetected{false};
  bool autoTradingAllowedAtStart{false};  ///< CON-01：配置值（Paper 开 / Live 关）且非 abnormalExit
  RunMode mode{RunMode::Paper};
};

/// @req ARC-06.AC1, ARC-08.AC1, ARC-08.AC3, CON-04.AC1, CON-01③ @ex EX-AD-01
class StartupSequence {
 public:
  StartupSequence(ISingleInstanceLock& lock, IStorage& storage, INotifier& notifier, IAppEventSink& events, IClock& clock);

  /// @param config 已解析的配置
  /// @param liveLast4 Live 模式下孟军输入的账户号后 4 位
  /// @return 失败：InstanceAlreadyRunning、IoError（存储读写失败）、CON-04① 的错误、LiveConfirmationRequired/Mismatch
  Result<StartupOutcome> Run(const TradingConfig& config, std::optional<std::string_view> liveLast4);

  /// @brief 正常退出时调用：写入 "clean" 并释放单实例锁。@return 失败：IoError
  Status MarkCleanShutdown();

 private:
  ISingleInstanceLock& lock_;
  IStorage& storage_;
  INotifier& notifier_;
  IAppEventSink& events_;
  IClock& clock_;
};

}  // namespace ts::app
