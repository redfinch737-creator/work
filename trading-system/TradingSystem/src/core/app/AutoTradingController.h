#pragma once
/// @file AutoTradingController.h
/// @brief 自动交易总开关与"暂停原因"集合（P0 只需要 ARC-05.AC2 的暂停；CON-01、AUT-06 在 P1a/P3b 扩展）。
///
/// 规则：
/// - ARC-05：计算溢出 → 自动交易暂停（ARC-05.AC2、EX-NM-01）。
/// - 暂停原因可同时存在多个；只有全部原因解除后才能重新开启（CalculationError 只能由孟军处理"计算错误"事件后手动 ClearPause，不自动解除、不持久化，06 Q-32）。
/// - 非正常退出后的重启一律先保持关闭（ARC-08④、CON-01③，P3b 验收）。

#include <cstdint>
#include <set>
#include <string>

#include "domain/common/Result.h"

namespace ts::app {

enum class PauseReason : std::uint8_t {
  CalculationError,       ///< ARC-05.AC2
  AbnormalExitRestart,    ///< ARC-08④ / CON-01③
  ReconciliationPending,  ///< CON-05b（P3a）
  Disconnected,           ///< CON-03（P1a）
  KillSwitchReadOnly,     ///< RSK-09（P3a）
  ClockDrift,             ///< RSK-13⑤（P3a）
  IntegrityCheckFailed,   ///< ACC-08 / RSK-13③
};

std::string_view ToString(PauseReason r) noexcept;

class AutoTradingController {
 public:
  /// @param enabledAtStart 启动时的配置值（CON-01：Paper 开 / Live 关）
  explicit AutoTradingController(bool enabledAtStart);

  /// @brief 自动交易当前是否实际生效 = 开关开 且 无任何暂停原因。
  [[nodiscard]] bool IsActive() const noexcept;
  [[nodiscard]] bool SwitchOn() const noexcept;
  [[nodiscard]] const std::set<PauseReason>& PauseReasons() const noexcept;

  /// @brief 增加暂停原因（幂等）。@req ARC-05.AC2
  void Pause(PauseReason reason, std::string detail);
  /// @brief 解除暂停原因。@return 失败：NotFound（该原因不存在）
  Status ClearPause(PauseReason reason);

  /// @brief 孟军手动开 / 关总开关。开启时若仍有暂停原因，开关记为开但 IsActive() 仍为 false。
  void SetSwitch(bool on) noexcept;

 private:
  bool switchOn_;
  std::set<PauseReason> reasons_;
  std::string lastDetail_;
};

}  // namespace ts::app
