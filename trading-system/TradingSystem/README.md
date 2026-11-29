# TradingSystem —— 个人版股票量化交易系统（规格书 v1.2.1）

当前阶段：**P0 第一步——工程骨架与接口**。头文件是 Agent4 写测试的依据；`.cpp` 为空实现（返回 `ErrorCode::NotImplemented` 或默认值），
业务逻辑在 Agent4 的测试完成后实现（§9 第 1 条：测试先行）。

- 需求：`../03-requirements-spec-v1.2.md`（冻结 v1.2.1）、`../05-freeze-record.md`
- **P0 工作清单 / 测试索引：[docs/p0-worklist.md](docs/p0-worklist.md)**（需求 → 验收点 → 头文件与函数 → 测试文件；待澄清问题）

## 目录（§7.1）

```
src/core/domain/   TradingCore 领域层（纯逻辑，只用标准库）：common numeric time calendar instrument portfolio pricing
                   rebalance order account risk broker config events ledger throttle marketdata ports(13+1 个接口)
src/core/app/      TradingCore 应用层：启动顺序、券商装饰器（CON-04②/CON-08）、计算保护、再平衡监控、回放引擎
src/infra/         TradingInfra（占位，P1a，Windows）      src/app/  TradingApp（占位，Qt）
third_party/twsapi IBKR TWS API 源码（占位）
tests/unit int sys stress fault   测试（按层）            tests/fakes  Fake 实现      tests/support  追溯标注、测试数据访问、main
testdata/          TD-CAL-01、TD-BAR-01、TD-PF、TD-CFG-01、TD-IB（格式说明 + 示例）
scripts/           build.sh/.ps1、coverage.sh/.ps1、trace.py/.ps1、ci.ps1、deps-check.ps1、static_checks.py、make_manifest.py
docs/              p0-worklist.md、test-env.md、Doxyfile
```

## 构建

```bash
cmake --preset linux-gcc-debug && cmake --build --preset linux-gcc-debug   # 或 scripts/build.sh --clean
ctest --test-dir build/linux-gcc-debug -L unit --output-on-failure        # 每层一条命令：-L unit / int / stress / fault
scripts/coverage.sh                                                        # clang + llvm-cov 行 / 分支覆盖（RT-17）
python3 scripts/static_checks.py all                                       # ARC-01.AC2、ACC-03.AC2、NFR-08.AC1、NFR-07 等
```

Windows（未在本环境验证）：`scripts\build.ps1`（预设 `windows-msvc`，VS 2026 / v145）、`scripts\coverage.ps1`、`scripts\ci.ps1`。

CMake 选项：`TS_BUILD_TESTS`(ON)、`TS_BUILD_INFRA`(OFF)、`TS_BUILD_APP`(OFF)、`TS_ORDER_ENTRY_ENABLED`(OFF，CON-08：P0–P2 必须 OFF)、
`TS_ENABLE_COVERAGE`、`TS_WARNINGS_AS_ERRORS`(ON)。

## 工程约定（摘要，详见各头文件）

1. **错误处理统一用 `ts::Result<T>` / `ts::Status`**（`domain/common/Result.h`）。唯一的异常是 ARC-05 规定的定点溢出 / 除零
   `ts::NumericError`，只由 `app::CalculationGuard` 捕获。
2. **定点数**（`domain/numeric/FixedPoint.h`）：Money / Price / Quantity × 10⁴，Ratio × 10⁶；默认四舍五入远离零；类型间不能隐式混算。
3. **时间**：内部 UTC 毫秒（`TimestampUtc`）；美东换算内置 DST 规则，不依赖系统时区库；交易日边界美东 04:00；业务时长只经 `IClock`。
4. **参数**：全部在 `domain/config/TradingConfig.h`，默认值取自 §4.6；配置键表 `ConfigFields()`。
5. **追溯**：头文件注释用 `@req`（需求 / 验收点）、`@ex`（EX 场景）、`@rule`（§4 规则）；测试用 `ts::testing::Trace()` 标注，
   命名 `TEST(Unit_PF_10, T03_...)`。
6. TradingCore 必须能被 MSVC v145（/std:c++20 /permissive- /fp:strict）、g++ 13、clang 18 编译；不用编译器扩展。
