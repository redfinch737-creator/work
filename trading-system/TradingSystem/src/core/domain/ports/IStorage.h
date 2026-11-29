#pragma once
/// @file IStorage.h
/// @brief 持久化接口（ARC-02、DAT-08、AS-05 预留 NAS）。
///
/// P0 只定义 P0 需要的部分：元数据键值（正常退出标记、订单号高水位）、Target 版本、账本快照。
/// 行情库、日志重放等在 P1a/P1b 扩展（只追加新方法，不改已有签名）。
/// 真实实现：TradingInfra SQLite（P1a/P1b，存储线程 ARC-04④）；MySQL（P5+，DAT-09）；Fake：tests/fakes/FakeStorage.h（含故障注入，TST-09）。

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "domain/common/Result.h"
#include "domain/ledger/Ledger.h"
#include "domain/portfolio/Target.h"

namespace ts {

/// @brief 元数据键：正常退出标记（ARC-08④）。值 "running" = 运行中；"clean" = 已正常退出。
inline constexpr std::string_view kShutdownMarkerKey = "app.shutdown_marker";

class IStorage {
 public:
  virtual ~IStorage() = default;

  /// @brief 写元数据。@return 失败：IoError
  virtual Status PutMeta(std::string_view key, std::string_view value) = 0;
  /// @brief 读元数据。@return 不存在返回 std::nullopt；失败：IoError
  virtual Result<std::optional<std::string>> GetMeta(std::string_view key) = 0;

  /// @brief 保存一个 Target 版本（PF-03）。@return 失败：IoError、AlreadyExists（同版本号已存在）
  virtual Status SaveTargetVersion(const TargetVersion& version) = 0;
  /// @brief 读取全部 Target 版本（按版本号升序）。@return 失败：IoError
  virtual Result<std::vector<TargetVersion>> LoadTargetVersions() = 0;

  /// @brief 保存账本快照（P0 回放与测试使用；P3a 起改为增量写）。@return 失败：IoError
  virtual Status SaveLedger(const Ledger& ledger) = 0;
  /// @brief 读取账本快照。@return 无快照返回空账本；失败：IoError
  virtual Result<Ledger> LoadLedger() = 0;

  /// @brief 启动时数据库完整性检查（RSK-13③，P3a）。@return 失败：IoError
  virtual Status CheckIntegrity() = 0;
};

}  // namespace ts
