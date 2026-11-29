#pragma once
/// @file ConfigCodec.h
/// @brief 配置文件的 schema 元数据、解析、序列化与版本迁移（ARC-07②、ACC-03、RSK-06、NFR-05）。
///
/// **配置文件格式**（规格书未规定，Agent3 选定，06 Q-02）：UTF-8 文本，每行 `key = value`，'#' 开头为注释；
/// 第一条有效行必须是 `schema_version = N`。键名用小写点分（如 `rebalance.weight_deviation_pp`）。值的书写：
/// - 金额 / 价格：十进制美元文本（"200"、"0.01"）；
/// - 比例与百分比：键名以 `_pct` 或 `_pp` 结尾的，值写**百分数**（"5" = 5% 或 5 个百分点；"0.2" = 0.2%）；其他比例（PlainRatio，如 ATR 倍数 "3"、置信度 "0.6"）写小数；
/// - 速率：键名以 `_per_second` 结尾，值为整数；
/// - 时长：键名以 `_sec` / `_min` / `_ms` 结尾，值为整数；
/// - 布尔：true / false；枚举：小写英文（mode = paper / live / replay）；时刻：HH:MM。
/// 完整键表 = ConfigFields()（含默认值文本、单位、是否运行中可改、出处）。TD-CFG-01 样本按此格式编写。
///
/// 规则：
/// - ARC-07②：schema 版本号、自动迁移、默认值、标明哪些项可在运行中修改。缺省的键取默认值（§4.6）。
/// - ACC-03：schema 中**无** password / pwd / passwd / secret 字段（ACC-03.AC1）；出现这类键一律 ConfigForbiddenKey。
/// - RSK-06：出现以 leverage 开头的键一律 ConfigForbiddenKey（RSK-06.AC1）。
/// - 未知键：ConfigUnknownKey（防止拼错键被静默忽略）。
/// - 配置完整性校验（ACC-08，DPAPI 签名）在 P1a 的 IConfigStore 真实实现中完成，不在本模块。

#include <span>
#include <string>
#include <string_view>

#include "domain/common/Result.h"
#include "domain/config/TradingConfig.h"

namespace ts {

/// @brief 配置值的类型。
enum class ConfigValueType : std::uint8_t {
  Bool, Int, MoneyValue, PriceValue, PercentRatio, PlainRatio, DurationSec, DurationMin, DurationMs, TimeOfDayEt, Enum, Text,
};

/// @brief 一个配置项的元数据。
struct ConfigFieldInfo {
  std::string_view key;            ///< 如 "rebalance.weight_deviation_pp"
  ConfigValueType type{ConfigValueType::Text};
  std::string_view defaultText;    ///< 按文件格式书写的默认值（与 TradingConfig{} 一致，§4.6）
  bool runtimeModifiable{true};    ///< §4.6 "运行中可改"
  std::string_view specRef;        ///< 出处，如 "PF-06①"
  std::string_view description;
};

/// @brief 全部配置项（顺序固定，SerializeConfig 按此顺序输出）。
/// @req ARC-07②, ACC-03.AC1（测试遍历键名，断言无密码类字段）, RSK-06.AC1（无 leverage 字段）
std::span<const ConfigFieldInfo> ConfigFields() noexcept;

/// @brief 判断键名是否属于 ACC-03 禁止的密码类字段（包含 password / pwd / passwd / secret，不区分大小写）。
/// @req ACC-03.AC1
bool IsForbiddenSecretKey(std::string_view key) noexcept;

/// @brief 解析**当前版本**的配置文本。
/// @return 失败：ParseError（行格式错误，message 含行号）、ConfigSchemaUnsupported（版本 ≠ 当前，应先调用 MigrateConfigText）、
///         ConfigUnknownKey、ConfigForbiddenKey（ACC-03 / RSK-06）、ConfigInvalidValue。
/// @req ARC-07②, ACC-03, RSK-06.AC1, CON-04.AC1（读取 TD-CFG-01 样本）
Result<TradingConfig> ParseConfig(std::string_view text);

/// @brief 序列化为当前版本的配置文本（全部键，按 ConfigFields 顺序，LF 换行）。ParseConfig(SerializeConfig(c)) == c。
std::string SerializeConfig(const TradingConfig& config);

/// @brief 把任意已知旧版本的配置文本迁移为当前版本文本（逐版本迁移，值不变）。已是当前版本则原样返回。
/// @return 失败：ConfigSchemaUnsupported（版本未知或高于当前）、ParseError
/// @req ARC-07②, ARC-07.AC3（TD-CFG-01 旧版本样本迁移后值不变）, NFR-05②（P1b 复用）
Result<std::string> MigrateConfigText(std::string_view text);

/// @brief 读取配置文本中的 schema_version（不解析其余内容）。@return 失败：ParseError
Result<int> ReadSchemaVersion(std::string_view text);

/// @brief 检查一项修改能否在运行中生效（§4.6 "运行中可改"）。@return 失败：ConfigUnknownKey；
///        PreconditionFailed（该项不可运行中改，需重启）
Status CheckRuntimeModifiable(std::string_view key);

}  // namespace ts
