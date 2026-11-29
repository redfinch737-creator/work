#pragma once
/// @file FaultRegistry.h
/// @brief 故障注入点注册表（TST-09①）：在 Fake 实现与存储层统一注册，用名称开关。
///
/// 用法：
/// @code
///   FaultRegistry faults;
///   faults.Enable(fault::kBrokerDisconnectAfterPlace);          // 下一次 PlaceOrder 后断线
///   faults.Enable(fault::kStorageWriteFail, {.remainingHits = 3}); // 接下来 3 次写入失败
///   FakeBroker broker(clock, &faults);
/// @endcode
/// Fake 在注入点调用 Hit(name)：返回 true 表示本次应注入故障（并消耗一次 remainingHits）。
/// 真实存储层（TradingInfra，P1a 起）在测试构建中复用同一套名称（P3a 的 LOG-03 20 个注入点）。

#include <chrono>
#include <map>
#include <optional>
#include <string>
#include <string_view>

namespace ts::fakes {

/// @brief 已登记的注入点名称（新增时追加到这里，并写进 docs/p0-worklist.md 的 TST-09 一节）。
namespace fault {
inline constexpr std::string_view kBrokerDisconnectAfterPlace = "broker.disconnect_after_place";  ///< EX-CN-01（P3a）
inline constexpr std::string_view kBrokerDropAck = "broker.drop_ack";                            ///< PendingSubmit 后无回报（EX-OD-05）
inline constexpr std::string_view kBrokerDropCancelAck = "broker.drop_cancel_ack";               ///< PendingCancel 后无回报
inline constexpr std::string_view kBrokerDuplicateExec = "broker.duplicate_exec";                ///< 重复 execDetails（EX-OD-03）
inline constexpr std::string_view kBrokerReorderNext = "broker.reorder_next";                    ///< 交换接下来两条回调
inline constexpr std::string_view kBrokerInjectError = "broker.inject_error";                    ///< 在下一条回调前插入错误码（errorCode）
inline constexpr std::string_view kBrokerDelayNext = "broker.delay_next";                        ///< 下一条回调延迟 delay
inline constexpr std::string_view kStorageWriteFail = "storage.write_fail";                      ///< RSK-13②（P3a）
inline constexpr std::string_view kStorageLocked = "storage.locked";                             ///< EX-ST-02（P3a）
inline constexpr std::string_view kStorageIntegrityFail = "storage.integrity_fail";              ///< EX-ST-04（P3a）
inline constexpr std::string_view kJournalWriteFail = "journal.write_fail";                      ///< EX-ST-01（P3a）
inline constexpr std::string_view kNotifierFail = "notifier.fail";
}  // namespace fault

struct FaultSpec {
  int remainingHits{1};              ///< 还要注入几次；< 0 表示一直注入
  int errorCode{0};                  ///< kBrokerInjectError 使用
  std::chrono::milliseconds delay{0};///< kBrokerDelayNext 使用
};

class FaultRegistry {
 public:
  void Enable(std::string_view name, FaultSpec spec = {});
  void Disable(std::string_view name);
  void Clear();
  [[nodiscard]] bool IsEnabled(std::string_view name) const;
  [[nodiscard]] std::optional<FaultSpec> Spec(std::string_view name) const;
  /// @brief 注入点调用：已启用且剩余次数 > 0（或 < 0）时返回 true 并计数。
  bool Hit(std::string_view name);
  /// @brief 某注入点实际注入的次数（测试断言用）。
  [[nodiscard]] int HitCount(std::string_view name) const;

 private:
  std::map<std::string, FaultSpec, std::less<>> enabled_;
  std::map<std::string, int, std::less<>> hits_;
};

}  // namespace ts::fakes
