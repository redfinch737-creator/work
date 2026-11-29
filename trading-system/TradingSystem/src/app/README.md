# src/app —— TradingApp（Qt 6 exe，ARC-01③）

**本环境无 Qt，P0 只放占位说明，不写任何假的实现。** CMake 选项 `TS_BUILD_APP` 默认 OFF（需要同时 `TS_BUILD_INFRA=ON`）。

- Qt 锁定 6.12.x（NFR-01：最后一个支持 Windows 10 的版本）；只用 LGPL 模块 Core / Gui / Widgets / Network / Sql，**禁用 Qt Charts、Qt Graphs 等 GPL 模块**，图表自绘（NFR-07，`scripts/static_checks.py licenses` 检查）。
- 职责：界面、ViewModel 绑定、组装各层；**不含业务计算**。
- ARC-01②：只 include TradingCore 的 `app/` 公共头文件与 TradingInfra 的工厂头文件；
  ARC-01③：源码中不出现定点金额类型（Money / Price / Quantity / Ratio）的算术运算（`scripts/static_checks.py includes` 检查）。
- P0 中与界面相关的工作只有"Qt 界面壳 + VS 2026 构建验证"，列入 docs/p0-worklist.md "本环境无法完成的 P0 项"。
