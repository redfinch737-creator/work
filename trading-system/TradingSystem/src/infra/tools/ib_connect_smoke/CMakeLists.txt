# ib_connect_smoke —— P0 退出标准③ 最小连接程序（07 §4.1、A3-05、D-08）。说明：docs/ib-connect-smoke.md
#
# 两部分：
#   IbSmokeChecklist（静态库）+ SmokeChecklistSelfCheck（自检程序，ctest 标签 tool）
#       只用 C++ 标准库 + TradingCore，不 include TWS 头文件；**默认构建（Linux / Windows）都编译**，用工程告警选项（-Werror / /WX）。
#   ib_connect_smoke（可执行程序，IbConnectSmoke.cpp + TWS API 官方 C++ 客户端源码）
#       只在 TS_BUILD_IB_SMOKE=ON 且给出 TS_TWSAPI_DIR 时构建。**本环境未编译、未运行（无 TWS API / IB Gateway）。**
#       与 TS_BUILD_INFRA 无关（不改 TradingInfra 的现状）。

add_library(IbSmokeChecklist STATIC SmokeChecklist.cpp SmokeChecklist.h)
target_include_directories(IbSmokeChecklist PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(IbSmokeChecklist PUBLIC TradingCore)
ts_apply_common_options(IbSmokeChecklist)

add_executable(SmokeChecklistSelfCheck SmokeChecklistSelfCheck.cpp)
target_link_libraries(SmokeChecklistSelfCheck PRIVATE IbSmokeChecklist)
ts_apply_common_options(SmokeChecklistSelfCheck)
if(TS_BUILD_TESTS)
  add_test(NAME tool_ib_smoke_checklist COMMAND SmokeChecklistSelfCheck)
  set_tests_properties(tool_ib_smoke_checklist PROPERTIES LABELS "tool")
endif()

if(NOT TS_BUILD_IB_SMOKE)
  return()
endif()

# ----------------------------------------------------------------------------------------------- TWS API（本环境未验证）
if(NOT TS_TWSAPI_DIR)
  message(FATAL_ERROR "TS_BUILD_IB_SMOKE=ON 需要 -DTS_TWSAPI_DIR=<TWS API 根目录>（含 source/cppclient/client），见 docs/ib-connect-smoke.md")
endif()
set(_tws_client "${TS_TWSAPI_DIR}/source/cppclient/client")
if(NOT EXISTS "${_tws_client}/EClientSocket.h")
  message(FATAL_ERROR "在 ${_tws_client} 下找不到 EClientSocket.h：TS_TWSAPI_DIR 应指向 TWS API 安装 / 解压后的根目录")
endif()

# TWS API 版本（写进日志）：优先 -DTS_TWSAPI_VERSION=；否则读根目录 API_VersionNum.txt（"API_Version=10.xx.yy"）
if(NOT TS_TWSAPI_VERSION AND EXISTS "${TS_TWSAPI_DIR}/API_VersionNum.txt")
  file(STRINGS "${TS_TWSAPI_DIR}/API_VersionNum.txt" _tws_ver_line REGEX "API_Version=")
  string(REGEX REPLACE ".*API_Version=([0-9.]+).*" "\\1" TS_TWSAPI_VERSION "${_tws_ver_line}")
endif()
if(NOT TS_TWSAPI_VERSION)
  set(TS_TWSAPI_VERSION "unknown")
  message(WARNING "未能确定 TWS API 版本：请加 -DTS_TWSAPI_VERSION=10.xx.yy（要求 ≥ 10.35.01 Stable）")
endif()
message(STATUS "ib_connect_smoke: TWS API ${TS_TWSAPI_VERSION} at ${TS_TWSAPI_DIR}")

# 官方客户端源码：client/*.cpp，以及 10.35 起的 protobuf 生成文件（*.pb.cc，所在子目录随版本 / 平台不同，递归查找；
# 若同时有 Windows / Unix 两份，用 TS_TWSAPI_PROTOBUF_DIR 指定其中一份）
file(GLOB _tws_sources CONFIGURE_DEPENDS "${_tws_client}/*.cpp")
set(TS_TWSAPI_PROTOBUF_DIR "" CACHE PATH "TWS API 的 *.pb.cc 所在目录（缺省：在 client 目录下递归查找）")
if(TS_TWSAPI_PROTOBUF_DIR)
  file(GLOB _tws_pb CONFIGURE_DEPENDS "${TS_TWSAPI_PROTOBUF_DIR}/*.pb.cc")
else()
  file(GLOB_RECURSE _tws_pb CONFIGURE_DEPENDS "${_tws_client}/*.pb.cc")
endif()

add_library(TwsApiClient STATIC ${_tws_sources} ${_tws_pb})
target_include_directories(TwsApiClient SYSTEM PUBLIC "${_tws_client}")
if(_tws_pb)
  list(GET _tws_pb 0 _tws_pb_first)
  get_filename_component(_tws_pb_dir "${_tws_pb_first}" DIRECTORY)
  target_include_directories(TwsApiClient SYSTEM PUBLIC "${_tws_pb_dir}")
  find_package(Protobuf CONFIG REQUIRED)  # vcpkg：protobuf，版本须与 TWS API 生成 *.pb.cc 时所用的 protoc 一致（§8 第 4 项）
  target_link_libraries(TwsApiClient PUBLIC protobuf::libprotobuf)
endif()
# Intel 十进制浮点库（TWS API 的 Decimal 依赖它，§8 第 3 项）：Windows 版 TWS API 自带 libbid.lib；Linux 需自行编译 IntelRDFPMathLib
set(TS_TWSAPI_BID_LIB "" CACHE FILEPATH "Intel Decimal 库（libbid.lib / libbid.a）的完整路径")
if(NOT TS_TWSAPI_BID_LIB)
  find_library(TS_TWSAPI_BID_LIB NAMES bid libbid bid64 PATHS "${_tws_client}/lib" "${TS_TWSAPI_DIR}/source/cppclient/client/lib" NO_DEFAULT_PATH)
endif()
if(NOT TS_TWSAPI_BID_LIB)
  message(FATAL_ERROR "找不到 Intel Decimal 库：请用 -DTS_TWSAPI_BID_LIB=<libbid.lib 路径> 指定（见 docs/ib-connect-smoke.md）")
endif()
target_link_libraries(TwsApiClient PUBLIC "${TS_TWSAPI_BID_LIB}")
if(WIN32)
  target_link_libraries(TwsApiClient PUBLIC ws2_32)
  target_compile_definitions(TwsApiClient PUBLIC _CRT_SECURE_NO_WARNINGS)
else()
  find_package(Threads REQUIRED)
  target_link_libraries(TwsApiClient PUBLIC Threads::Threads)
endif()
# 官方源码不改、不套用本工程的告警选项（ARC-01②：原样编译）

add_executable(ib_connect_smoke IbConnectSmoke.cpp)
target_link_libraries(ib_connect_smoke PRIVATE IbSmokeChecklist TwsApiClient)
target_compile_definitions(ib_connect_smoke PRIVATE TS_TWSAPI_VERSION="${TS_TWSAPI_VERSION}")
ts_apply_common_options(ib_connect_smoke)
