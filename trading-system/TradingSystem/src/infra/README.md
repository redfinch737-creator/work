# src/infra —— TradingInfra（静态库，ARC-01②）

**本环境（云端 Linux）无法实现，P0 只放占位说明，不写任何假的实现。** CMake 选项 `TS_BUILD_INFRA` 默认 OFF。

在孟军的 Windows 电脑上（VS 2026 + vcpkg + TWS API ≥ 10.35.01），P1a 起在此实现 TradingCore `domain/ports/` 中各接口的真实版本：

| 接口 | 真实实现（计划） | 阶段 |
|---|---|---|
| IBroker / IMarketDataFeed / IHistoricalData / IAccountData | TWS API 适配（EWrapper → BusinessEvent；double → 定点只在此边界转换，ARC-05） | P0 最小连接验证（§7.2 P0 退出标准③）/ P1a |
| IStorage | SQLite（WAL，存储线程，DAT-08） | P1a / P1b |
| IJournal | 顺序日志文件 + CRC32 + FlushFileBuffers（LOG-03） | P1a / P3a |
| ISecretStore | Windows DPAPI（当前用户范围，ACC-04） | P1a |
| IConfigStore | 配置文件 + DPAPI 签名（ACC-08） | P1a |
| IFlexReport | IBKR Flex Web Service（DAT-14） | P1a |
| INotifier | Windows 系统通知 + 声音（EVT-07） | P3b |
| ISingleInstanceLock | 命名互斥锁（ARC-08①） | P1a |
| IClock | 系统时钟 + 业务队列定时器 | P1a |
| ITradingCalendar | 读取内置日历文件，交给 TradingCore 的 DataTradingCalendar | P1a |

硬性要求：
- **CON-08**：下单 / 改单 / 撤单函数在 `TS_ORDER_ENTRY_ENABLED=OFF`（P0–P2）时编译为直接返回 `ErrorCode::OrderDisabled`；不得调用 TWS API 的 placeOrder / cancelOrder。
- **RSK-09 / RT-15**：禁止调用 `reqGlobalCancel`（`scripts/static_checks.py forbidden-calls` 检查）。
- **ARC-03**：历史请求 `formatDate=2`，`endDateTime` 显式写 `US/Eastern`。
- IBKR 官方 C++ 客户端源码原样放在 `third_party/twsapi`，作为本库的一部分编译，不改源码（ARC-01②）。
