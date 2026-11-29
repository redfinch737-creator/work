# TradingSystem 顶层构建脚本（规格书 v1.2.4 §7.1、ARC-01）
#
# 4 个 project（ARC-01）：
#   TradingCore  —— 静态库，只用 C++ 标准库（src/core）          本环境构建
#   TradingInfra —— 静态库，TWS/SQLite/DPAPI 等真实实现（src/infra） 选项 TS_BUILD_INFRA，默认 OFF（本环境无 TWS API/Windows）
#   TradingApp   —— Qt 6 exe（src/app）                            选项 TS_BUILD_APP，默认 OFF（本环境无 Qt）
#   TradingTests —— GoogleTest exe（tests）                        选项 TS_BUILD_TESTS，默认 ON
#
# 依赖方向：TradingApp → TradingInfra → TradingCore；TradingTests → TradingInfra、TradingCore。
#
# 另有 P0 退出标准③ 的最小连接程序 src/infra/tools/ib_connect_smoke（07 §4.1、A3-05）：
#   IbSmokeChecklist + SmokeChecklistSelfCheck（只用标准库 + TradingCore）默认构建；
#   ib_connect_smoke（TWS API）只在 TS_BUILD_IB_SMOKE=ON 且给出 TS_TWSAPI_DIR 时构建（本环境未编译、未运行）。
cmake_minimum_required(VERSION 3.25)

project(TradingSystem
  VERSION 0.0.1
  DESCRIPTION "个人版股票量化交易系统（规格书 v1.2.4）"
  LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)          # 不用 GNU 扩展（-std=c++20 而非 gnu++20），保证 MSVC 可编译
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)  # 供 scripts/static_checks.py 与 clang 工具使用

option(TS_BUILD_TESTS          "构建 TradingTests（GoogleTest）"                                   ON)
option(TS_BUILD_INFRA          "构建 TradingInfra（需要 TWS API、SQLite、Windows SDK；本环境不可用）" OFF)
option(TS_BUILD_APP            "构建 TradingApp（需要 Qt 6.12.x；本环境不可用）"                    OFF)
option(TS_ORDER_ENTRY_ENABLED  "CON-08：编译进下单/改单/撤单能力。P0–P2 必须为 OFF，P3a 起才允许 ON" OFF)
option(TS_ENABLE_COVERAGE      "TST-01：clang 源码级覆盖率（-fprofile-instr-generate -fcoverage-mapping）" OFF)
option(TS_WARNINGS_AS_ERRORS   "警告视为错误"                                                     ON)
option(TS_BUILD_IB_SMOKE       "构建最小连接程序 ib_connect_smoke（需要 TS_TWSAPI_DIR；本环境不可用）" OFF)
set(TS_TWSAPI_DIR "" CACHE PATH "TWS API 根目录（含 source/cppclient/client），TS_BUILD_IB_SMOKE=ON 时必填")

if(TS_BUILD_APP AND NOT TS_BUILD_INFRA)
  message(FATAL_ERROR "TS_BUILD_APP 需要 TS_BUILD_INFRA（TradingApp 组装 TradingInfra 的实现）")
endif()

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(CompilerOptions)

if(TS_BUILD_TESTS)
  enable_testing()   # 须在 ib_connect_smoke 的 add_test 之前
endif()

add_subdirectory(src/core)
add_subdirectory(src/infra/tools/ib_connect_smoke)   # SmokeChecklist 默认构建；TWS 部分受 TS_BUILD_IB_SMOKE 控制

if(TS_BUILD_INFRA)
  add_subdirectory(src/infra)
endif()

if(TS_BUILD_APP)
  add_subdirectory(src/app)
endif()

if(TS_BUILD_TESTS)
  enable_testing()
  include(Dependencies)
  add_subdirectory(tests)
endif()

message(STATUS "TradingSystem: TESTS=${TS_BUILD_TESTS} INFRA=${TS_BUILD_INFRA} APP=${TS_BUILD_APP} "
               "ORDER_ENTRY=${TS_ORDER_ENTRY_ENABLED} COVERAGE=${TS_ENABLE_COVERAGE} IB_SMOKE=${TS_BUILD_IB_SMOKE}")
