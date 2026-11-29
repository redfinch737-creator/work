# TradingInfra（ARC-01②）—— P1a 起在 Windows 上实现。本环境无 TWS API / Windows SDK / SQLite 适配代码。
message(FATAL_ERROR
  "TS_BUILD_INFRA=ON，但 TradingInfra 尚未实现（P1a，需要 Windows + TWS API ≥ 10.35.01 + vcpkg）。"
  "见 src/infra/README.md。")
