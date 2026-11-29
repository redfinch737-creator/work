# 最小连接程序 ib_connect_smoke（P0 退出标准③，D-08）

> 作者：Agent3，2026-11-29（P0 修复轮，任务 A3-05）。依据：`07-p0-fix-round-decisions.md` §4.1、规格书 v1.2.4 §7.2 P0 退出标准③与 §8 第 3–6 项、验收报告 §10.3。
> 类别：实现说明。与验收报告 §10.3 一致；两者不重复的部分（构建命令、参数、日志格式、退出码）以本文为准。
>
> **状态：TWS 部分（`IbConnectSmoke.cpp`）本环境未编译、未运行（云端 Linux 无 TWS API 源码、无 IB Gateway）。**
> 与 TWS 无关的部分（`SmokeChecklist.*`）已在 Linux 默认构建中以 `-Werror` 编译（gcc 13.3、clang 18.1），并由自检程序用模拟回调序列验证（§7）。
> 真实运行（W3）由孟军在 Windows 上按 §3–§6 执行，结果交回 Agent5。

---

## 1. 文件

| 文件 | 内容 | 构建 |
|---|---|---|
| `src/infra/tools/ib_connect_smoke/SmokeChecklist.h/.cpp` | 只用 C++ 标准库 + TradingCore：参数解析、CON-04①（`ts::CheckPreConnect`）与 Live 后 4 位确认（`ts::VerifyLiveConfirmation`）、CON-04②（`ts::CheckManagedAccounts`）、回调顺序检查（`SmokeSession`）、错误码白名单 {2104, 2106, 2158}、账户号脱敏（`ts::MaskAccountId`，只留后 4 位）、退出码 | **默认构建**（Linux / Windows），工程告警选项（`-Werror` / `/WX`） |
| `src/infra/tools/ib_connect_smoke/SmokeChecklistSelfCheck.cpp` | 自检程序：用模拟回调序列走一遍正常流程与全部失败分支（53 项断言） | 默认构建；`ctest -L tool` |
| `src/infra/tools/ib_connect_smoke/IbConnectSmoke.cpp` | TWS 驱动：`EClientSocket` + `EReaderOSSignal` + `EReader`；EWrapper 用官方 `DefaultEWrapper`，只重写 `connectAck`、`managedAccounts`、`nextValidId`、`accountSummary`、`accountSummaryEnd`、`position`、`positionEnd`、`error`、`connectionClosed`；把回调转给 `SmokeSession`，执行它返回的动作，写日志 | 仅 `TS_BUILD_IB_SMOKE=ON` 且给出 `TS_TWSAPI_DIR` |
| `src/infra/tools/ib_connect_smoke/CMakeLists.txt` | 上述目标；`TwsApiClient`（TWS 官方源码原样编译，不套用本工程告警选项） | — |
| 顶层 `CMakeLists.txt` | 选项 `TS_BUILD_IB_SMOKE`（默认 OFF）、缓存变量 `TS_TWSAPI_DIR`；`TS_BUILD_INFRA` 不变（仍为 OFF / 未实现） | — |
| `scripts/static_checks.py forbidden-calls` | 扫描本目录：不得出现 `placeOrder`、`cancelOrder`、`reqGlobalCancel`、`exerciseOptions`、`reqAutoOpenOrders`、`reqOpenOrders`、`reqAllOpenOrders`、`reqCompletedOrders`、`reqExecutions`、`reqMktData`、`reqHistoricalData`、`reqIds`，不得 include `Order.h` / `OrderState.h` / `OrderCancel.h`；目录不存在也算失败 | `python3 scripts/static_checks.py forbidden-calls` |

只读（CON-08）：程序只调用 `eConnect`、`reqAccountSummary`、`cancelAccountSummary`、`reqPositions`、`cancelPositions`、`eDisconnect`。另外请在 Gateway 中勾选 **Read-Only API**（§8 第 6 项），双重保险。

---

## 2. 流程与退出码

```
CON-04①（连接前；Live 还要 --confirm-last4）
  → eConnect(host, port, clientId)
  → 等待 managedAccounts 与 nextValidId（两者顺序不限；超时默认 30 秒）
  → CON-04②：managedAccounts 必须包含 --account 且前缀与模式一致
       不符 → 立即 eDisconnect，日志写 "requestsBeforeDisconnect=0"，退出码 4
  → reqAccountSummary(9001, "All", "NetLiquidation,TotalCashValue,AvailableFunds") → accountSummaryEnd
  → reqPositions → positionEnd
  → cancelAccountSummary(9001)、cancelPositions → eDisconnect → 退出码 0
```

每个等待阶段（握手、账户摘要、持仓）各自计时，超过 `--timeout` 秒 → 取消已建立的订阅、断开、退出码 5。

| 退出码 | 含义 |
|---|---|
| 0 | 成功：读完账户摘要与持仓并主动断开，期间只出现 2104 / 2106 / 2158 |
| 2 | 参数错误；CON-04① 拒绝（例如 Paper 配了非 DU 账户、Paper 配了 4001 / 7496 端口）；Live 未给或给错后 4 位；日志文件打不开。**未发起连接** |
| 3 | 连接失败：`eConnect` 失败（握手期间的 502 等归入此类）、连接被对方关闭、回调顺序异常（例如未请求就收到 positionEnd、reqId 不对） |
| 4 | CON-04② 不符 |
| 5 | 超时 |
| 6 | 出现白名单（2104 / 2106 / 2158）以外的错误码（例如 326 clientId 被占用、1100 连接中断、2107 / 2108 数据农场未连上）。程序收到后立即取消订阅、断开 |

`--help` 退出码 0。

---

## 3. 准备 TWS API（§8 第 3、4 项）

1. 从 IBKR 官网下载 **TWS API ≥ 10.35.01 Stable**（Windows 安装包，含 C++ 客户端源码与 Intel 十进制库）。
2. 把安装 / 解压后的整个 API 目录**原样**复制到 `TradingSystem/third_party/twsapi/`（不改任何文件，ARC-01②）。复制后应存在
   `third_party/twsapi/source/cppclient/client/EClientSocket.h`。
3. 在 `third_party/twsapi/README.md` 的末尾记录：版本号（根目录 `API_VersionNum.txt` 中的 `API_Version=`）、下载日期、安装包的 SHA-256：
   ```powershell
   Get-FileHash .\TWS_API_Install_xxxx.msi -Algorithm SHA256
   ```
4. **Intel 十进制库**（TWS API 的 `Decimal` 类型依赖它）：
   - 安装包里若带有编译好的 `libbid.lib`（常见位置 `source/cppclient/client/lib/`），CMake 会自动查找；找不到时用 `-DTS_TWSAPI_BID_LIB=<完整路径>` 指定；
   - 若没有现成的库，用安装包中 Intel RDFP Math Library 的源码按其说明编译出 x64 Release 静态库，再用上面的参数指定。
5. **Protobuf**（10.35 起使用）：
   - vcpkg 清单中的 `protobuf` 版本必须与 TWS API 生成 `*.pb.cc` 时所用的 `protoc` 版本一致（看 `*.pb.h` 文件头的 `PROTOBUF_VERSION` 检查）；
   - 不一致时，用与 vcpkg 中 protobuf **同版本**的 `protoc` 从 TWS API 自带的 `.proto` 重新生成 `*.pb.h/*.pb.cc`，放到 `third_party/twsapi` 之外的目录（例如 `build/twsapi-proto/`），
     并用 `-DTS_TWSAPI_PROTOBUF_DIR=<该目录>` 指定；
   - 若 client 目录下同时有多份 `*.pb.cc`（例如分平台），也用 `TS_TWSAPI_PROTOBUF_DIR` 指定 Windows 那一份。

---

## 4. 构建（Windows，VS 2026 / v145）

```powershell
cd TradingSystem
cmake --preset windows-msvc -B build\ib-smoke `
      -DTS_BUILD_IB_SMOKE=ON -DTS_TWSAPI_DIR="$PWD\third_party\twsapi" `
      -DTS_USE_VCPKG_DEPS=ON -DCMAKE_TOOLCHAIN_FILE="$env:VCPKG_ROOT\scripts\buildsystems\vcpkg.cmake"
#   可选：-DTS_TWSAPI_BID_LIB=...  -DTS_TWSAPI_PROTOBUF_DIR=...  -DTS_TWSAPI_VERSION=10.35.01
cmake --build build\ib-smoke --config Release --target ib_connect_smoke SmokeChecklistSelfCheck
build\ib-smoke\src\infra\tools\ib_connect_smoke\Release\SmokeChecklistSelfCheck.exe   # 期望最后一行 "53 checks, 0 failed"
```

- 配置阶段应打印 `ib_connect_smoke: TWS API 10.xx.yy at ...`。版本低于 10.35.01 时请先换版本。
- TWS 头文件以 SYSTEM 方式加入包含路径，它们自身的告警不应影响本工程的 `/WX`。若 `IbConnectSmoke.cpp` 仍因 TWS 头文件的告警编译失败，
  可临时加 `-DTS_WARNINGS_AS_ERRORS=OFF` 先完成 W3，并把告警原文交回 Agent3。

### 4.1 已知需核对的接口（本环境无法核对 TWS 源码）

`IbConnectSmoke.cpp` 中每个回调都标了 `override`，签名与所用 TWS API 版本不一致时会在**编译期**报错（不会静默失效）。按报错把签名改成 `EWrapper.h` 中的样子即可，逻辑不用动：

| 位置 | 本程序按此编写 | 说明 |
|---|---|---|
| `error` | `void error(int id, time_t errorTime, int errorCode, const std::string& errorString, const std::string& advancedOrderRejectJson)` | TWS API 10.33 起带 `errorTime`；更早的版本没有这个参数 |
| `position` | `void position(const std::string& account, const Contract& contract, Decimal position, double avgCost)` | `Decimal` 用 `DecimalFunctions::decimalToString` 转成文本写日志 |
| `nextValidId` | `void nextValidId(OrderId orderId)` | |
| `EClientSocket::eConnect` | `eConnect(host, port, clientId, false)` | |
| 客户端版本 | 由 CMake 读 `API_VersionNum.txt` 写入宏 `TS_TWSAPI_VERSION` | 读不到时 CMake 会警告，用 `-DTS_TWSAPI_VERSION=` 指定 |

---

## 5. 运行

先按验收报告 §10.3 第 1、2 步准备 IB Gateway（Stable、Paper 账户 DU 开头、启用 socket、只允许 127.0.0.1、**Read-Only API**、Master API client ID = 7）。

```powershell
cd build\ib-smoke\src\infra\tools\ib_connect_smoke\Release
.\ib_connect_smoke.exe --mode paper --account DU<你的账户号> --port 4002 --client-id 7 --log smoke-paper.log
echo $LASTEXITCODE     # 期望 0
```

| 参数 | 说明 | 默认 |
|---|---|---|
| `--mode paper\|live` | 必填；`replay` 不连接券商，拒绝 | — |
| `--account` | 必填；Paper 须 DU 开头（CON-04①） | — |
| `--port` | IB Gateway Paper **4002** / TWS Paper **7497**（Live：Gateway 4001 / TWS 7496）。默认端口与模式不配时 CON-04① 拒绝 | paper 4002、live 4001 |
| `--host` | 只连本机 | 127.0.0.1 |
| `--client-id` | ARC-08② | 7 |
| `--timeout` | 每个等待阶段的超时（1–600 秒） | 30 |
| `--log` | 日志文件（同时打印到屏幕） | `ib_connect_smoke.log` |
| `--confirm-last4` | 仅 Live：账户号后 4 位（ARC-06） | — |

P0 的 W3 只要求 Paper。**不要**用 Live 跑本程序，除非 Agent1 另有安排。

### 5.1 期望日志（示意；每行以 UTC 时间戳开头，账户号只留后 4 位）

```
2026-12-01T15:00:00.000Z START ib_connect_smoke TWS API client version 10.35.01 (P0 exit criterion 3, read-only)
2026-12-01T15:00:00.000Z CONFIG mode=paper account=****1234 host=127.0.0.1 port=4002 clientId=7 timeoutSeconds=30
2026-12-01T15:00:00.000Z CON-04(1) OK
2026-12-01T15:00:00.050Z CONNECTED serverVersion=<n> TwsConnectionTime=<Gateway 给出的时间>
2026-12-01T15:00:00.060Z CALLBACK connectAck                         （有些版本不回调，可以没有）
2026-12-01T15:00:00.070Z CALLBACK managedAccounts [****1234]
2026-12-01T15:00:00.070Z CON-04(2) OK
2026-12-01T15:00:00.071Z CALLBACK nextValidId 1
2026-12-01T15:00:00.071Z REQUEST reqAccountSummary reqId=9001 group=All tags=NetLiquidation,TotalCashValue,AvailableFunds
2026-12-01T15:00:00.071Z ACTION reqAccountSummary
2026-12-01T15:00:00.080Z CALLBACK error id=-1 code=2104 msg=Market data farm connection is OK:usfarm (allowed)
2026-12-01T15:00:00.090Z CALLBACK accountSummary reqId=9001 account=****1234 tag=NetLiquidation value=... currency=USD
...（TotalCashValue、AvailableFunds）
2026-12-01T15:00:00.100Z CALLBACK accountSummaryEnd reqId=9001
2026-12-01T15:00:00.100Z REQUEST reqPositions
2026-12-01T15:00:00.100Z ACTION reqPositions
2026-12-01T15:00:00.120Z CALLBACK position account=****1234 symbol=... secType=STK conId=... position=... avgCost=...   （无持仓则没有这一行）
2026-12-01T15:00:00.130Z CALLBACK positionEnd
2026-12-01T15:00:00.130Z RESULT exit=0 (OK) requestsSent=2 summaryRows=3 positionRows=<n>
2026-12-01T15:00:00.130Z ACTION cancelAccountSummary
2026-12-01T15:00:00.130Z ACTION cancelPositions
2026-12-01T15:00:00.130Z ACTION eDisconnect
2026-12-01T15:00:00.131Z EXIT 0
```

2104 / 2106 / 2158 可能出现在任意位置，标 `(allowed)`。任何其他错误码会标 `(NOT in allow-list 2104/2106/2158)` 并以退出码 6 结束。

### 5.2 反向检查（CON-04②，建议做）

把 `--account` 故意改错 1 位（仍以 DU 开头，使 CON-04① 通过）：

```powershell
.\ib_connect_smoke.exe --mode paper --account DU<改错 1 位> --port 4002 --log smoke-mismatch.log
echo $LASTEXITCODE     # 期望 4
```

期望日志含 `CON-04(2) MISMATCH MANAGED_ACCOUNT_MISMATCH ... requestsBeforeDisconnect=0`，其后只有 `ACTION eDisconnect`，**没有** `REQUEST` 行。

另可试：`--port 4001`（Paper 配 Live 端口）→ 退出码 2、不发起连接（CON-04①）。

---

## 6. 交回给 Agent5 的内容

1. `smoke-paper.log` 全文与退出码（期望 0）；
2. `smoke-mismatch.log` 全文与退出码（期望 4，若做了反向检查）；
3. IB Gateway 版本号、TWS API 版本号（日志第 1 行）、`third_party/twsapi/README.md` 中记录的 SHA-256、运行日期；
4. `SmokeChecklistSelfCheck.exe` 的最后一行输出；
5. 若编译时按 §4.1 改过回调签名，交回改动（diff）。

日志中账户号已只留后 4 位（TST-07）；交回前仍请目视确认没有完整账户号。Agent5 据此改判退出标准③（W3）、关闭 D-08。

---

## 7. 本环境（Linux）已做的验证

| 项 | 结果（2026-11-29） |
|---|---|
| `IbSmokeChecklist` + `SmokeChecklistSelfCheck` 在 `linux-gcc-debug`、`linux-clang-coverage`、`linux-gcc-release` 构建中编译（`-Werror`） | 0 警告 |
| `SmokeChecklistSelfCheck`（`ctest -L tool`） | 53 项断言全部通过：正常流程（请求顺序、取消订阅后断开、请求数 2、日志无明文账户号）、managedAccounts / nextValidId 两种到达顺序、CON-04① 三种拒绝与 Live 确认、CON-04② 改错 1 位（退出码 4、断开前请求数 0、只断开）、白名单外错误码（6）、eConnect 期间 502 后连接失败（3 而非 6）、握手中被断开（3）、超时（5）、回调顺序异常（3）、参数解析、脱敏、时间戳格式 |
| `scripts/check_headers.sh` | 含 `SmokeChecklist.h`，g++ / clang++ 自包含编译通过 |
| `static_checks.py forbidden-calls` | PASS（扫描本目录 4 个文件）；临时放入一行 `placeOrder` 调用可被检出（反例已删除） |
| `IbConnectSmoke.cpp` | **未用真实 TWS API 编译**。仅用按本文 §4.1 签名手写的最小替身头文件（不入库）做过 g++ / clang++ `-Werror` 编译与"连接失败 → 退出码 3""CON-04① 拒绝 → 退出码 2""--help → 0"三次运行，用来排除拼写与类型错误；这不能代替 Windows 上的真实编译（W3） |
