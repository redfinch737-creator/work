# 第三方依赖（只用于 TradingTests）。版本在此锁定，并与 dependencies.json 保持一致（NFR-01②、NFR-07）。
#
# - GoogleTest v1.15.2（BSD-3-Clause）
# - nlohmann/json v3.11.3（MIT）：仅测试与 Fake 用于读取 TD-PF（JSON）与 TD-IB（JSONL）。
#   TradingCore 不依赖它（ARC-01：TradingCore 只用标准库）。新增依赖须按 NFR-07 登记许可，见 docs/p0-worklist.md 待澄清 Q-24。
#
# 离线构建：可用 -DFETCHCONTENT_SOURCE_DIR_GOOGLETEST=<路径> / -DFETCHCONTENT_SOURCE_DIR_NLOHMANN_JSON=<路径> 指向本地源码。
# Windows 上若改用 vcpkg 清单模式（§8 第 3 项），把 TS_USE_VCPKG_DEPS 设为 ON，改由 find_package 提供。

include(FetchContent)

option(TS_USE_VCPKG_DEPS "用 find_package（vcpkg）而不是 FetchContent 提供 GTest 与 nlohmann_json" OFF)

if(TS_USE_VCPKG_DEPS)
  find_package(GTest CONFIG REQUIRED)
  find_package(nlohmann_json CONFIG REQUIRED)
else()
  # Windows：GoogleTest 与工程使用同一 CRT（/MD）
  set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
  set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
  set(BUILD_GMOCK ON CACHE BOOL "" FORCE)

  FetchContent_Declare(googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG        v1.15.2
    GIT_SHALLOW    TRUE
    SYSTEM)

  set(JSON_BuildTests OFF CACHE INTERNAL "")
  set(JSON_Install OFF CACHE INTERNAL "")
  FetchContent_Declare(nlohmann_json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG        v3.11.3
    GIT_SHALLOW    TRUE
    SYSTEM)

  FetchContent_MakeAvailable(googletest nlohmann_json)
endif()
