# TD-CFG-01 —— 配置样本

- 编号 / 版本：TD-CFG-01 v1（Agent3 3 个示例 + Agent4 2026-11-29 补全 15 个；文件只增不改）
- 来源：手工编写（§6.3）
- 用途：CON-04.AC1（错配样本不发起连接）、ARC-07.AC3（旧版本自动迁移且值不变）、ACC-03.AC1、RSK-06.AC1；
  P1a：ACC-04（密文）、ACC-08（篡改校验）、NFR-05②
- 格式：见 `src/core/domain/config/ConfigCodec.h` 文件头；完整键表 = `ts::ConfigFields()`（键名、类型、默认值、运行中可改、出处）。
  缺省的键取 §4.6 默认值。**账户号一律用虚构值**（Paper `DU0000001` 起、Live `U0000001` 起），不得出现真实账户号（TST-07）。

## 文件命名与期望结果

| 文件 | 场景 | 期望 |
|---|---|---|
| `paper-ok.tscfg` | Paper + DU 账户 + 端口 7497 | ParseConfig 成功；CheckPreConnect 成功 |
| `paper-account-live-prefix.tscfg` | Paper 模式但账户号不以 DU 开头 | CheckPreConnect → MODE_ACCOUNT_PREFIX_MISMATCH，不发起连接 |
| `live-port-paper-default.tscfg` | Live 模式 + Paper 默认端口 7497 | CheckPreConnect → MODE_PORT_MISMATCH |
| `live-account-du-prefix.tscfg` | Live 模式 + DU 账户 | MODE_ACCOUNT_PREFIX_MISMATCH |
| `paper-nondefault-port.tscfg` | Paper + 端口 7500（非默认） | 端口不校验，CheckPreConnect 成功（RT-12） |
| `gateway-live-4001-paper.tscfg` | Paper + Gateway Live 端口 4001 | MODE_PORT_MISMATCH |
| `gateway-paper-4002-ok.tscfg` | Paper + Gateway Paper 端口 4002 | CheckPreConnect 成功 |
| `live-ok.tscfg` | Live + U0000001 + 7496 | CheckPreConnect 成功；Live 确认后 4 位 = 0001 |
| `replay-no-account.tscfg` | Replay、账户号为空、端口 7496 | ParseConfig 成功；启动顺序跳过 CON-04（Q-21） |
| `minimal-paper.tscfg` | 只有 schema_version 与 mode | 其余取默认值（Q-02 算例） |
| `forbidden-leverage.tscfg` | 含 `leverage.enabled = true` | ParseConfig → CONFIG_FORBIDDEN_KEY（RSK-06.AC1） |
| `forbidden-leverage-false.tscfg` | 含 `leverage.enabled = false` | 同样 CONFIG_FORBIDDEN_KEY（Q-23） |
| `forbidden-leverage-flat.tscfg` | 含 `leverage_max = 0` | 同样 CONFIG_FORBIDDEN_KEY（Q-23） |
| `forbidden-credential-1.tscfg` | 含 `connection.` + 登录口令类键 | ParseConfig → CONFIG_FORBIDDEN_KEY（ACC-03）。文件名避开 ACC-03 关键字（static_checks keywords 扫描测试源码中的路径字符串） |
| `forbidden-credential-2.tscfg` | 含 `flex.token_` + 密钥类键 | 同上 |
| `unknown-key.tscfg` | 拼错的键 | CONFIG_UNKNOWN_KEY |
| `schema-v99.tscfg` | schema 99（高于当前） | CONFIG_SCHEMA_UNSUPPORTED |
| `acc03-forbidden-words.v1.txt` | ACC-03 四个关键字 | ACC-03.AC1 测试从此读取，测试源码不书写关键字 |
| `acc03-forbidden-keys.v1.txt` | IsForbiddenSecretKey 样本键（forbidden / allowed） | 同上 |
| `schema-v0.tscfg` | 旧版本（schema 0） | MigrateConfigText → 当前版本，且各值与 `schema-v0.expected-v1.tscfg` 相同（ARC-07.AC3） |
| （P1a）`tampered.tscfg` | 签名后被手工修改 | ACC-08：自动交易无法开启 |

## schema 0（合成旧版本，仅用于验证迁移框架）

当前 schema 为 1（`kCurrentConfigSchemaVersion`），此前不存在真实的旧版本。为满足 ARC-07.AC3，Agent3 定义 schema 0 = "扁平键名"版本
（待 Agent1 确认，见 p0-worklist 待澄清 Q-28）。迁移映射：

| schema 0 键 | schema 1 键 |
|---|---|
| `account` | `connection.account_id` |
| `port` | `connection.port` |
| `client_id` | `connection.client_id` |
| `deviation_threshold_pp` | `rebalance.weight_deviation_pp` |
| `pnl_threshold_pct` | `rebalance.class_pnl_pct` |
| `min_trade_usd` | `rebalance.min_trade_floor` |
其余 schema 1 键在 schema 0 中不存在，迁移后取默认值。
