# TradingCore —— 静态库，只用 C++ 标准库（ARC-01①）。
# 公共头文件按 "domain/..." 与 "app/..." 引用（ARC-01②：TradingApp 只 include app/ 头文件，由 scripts/static_checks.py 检查）。

file(GLOB_RECURSE TS_CORE_SOURCES CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/domain/*.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/app/*.cpp")
file(GLOB_RECURSE TS_CORE_HEADERS CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/domain/*.h"
  "${CMAKE_CURRENT_SOURCE_DIR}/app/*.h")

add_library(TradingCore STATIC ${TS_CORE_SOURCES} ${TS_CORE_HEADERS})
add_library(TradingSystem::Core ALIAS TradingCore)

target_include_directories(TradingCore PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_features(TradingCore PUBLIC cxx_std_20)

if(TS_ORDER_ENTRY_ENABLED)
  set(_ts_order_entry 1)
else()
  set(_ts_order_entry 0)
endif()
target_compile_definitions(TradingCore
  PRIVATE
    TS_ORDER_ENTRY_ENABLED=${_ts_order_entry}
    TS_PROJECT_VERSION="${PROJECT_VERSION}")

ts_apply_common_options(TradingCore)
