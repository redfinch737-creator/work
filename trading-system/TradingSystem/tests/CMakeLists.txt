# TradingTests —— GoogleTest exe（ARC-01④、TST-02）。
# 链接 TradingCore（单元测试只用它与 Fake）；TS_BUILD_INFRA=ON 时再链接 TradingInfra（契约 / 集成 / 系统测试，P1a 起）。

file(GLOB_RECURSE TS_TEST_SOURCES CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/unit/*.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/int/*.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/sys/*.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/stress/*.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/fault/*.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/fakes/*.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/support/*.cpp")

add_executable(TradingTests ${TS_TEST_SOURCES})
target_include_directories(TradingTests PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}/fakes"
  "${CMAKE_CURRENT_SOURCE_DIR}/support")
# WHOLE_ARCHIVE：把 TradingCore 的全部目标文件链接进来。否则没有被任何测试引用的 .cpp 不会进入可执行文件，
# llvm-cov 也就看不到它——"行覆盖 100%"会因为漏统计而虚高（TST-01，RT-17 中发现）。
target_link_libraries(TradingTests PRIVATE "$<LINK_LIBRARY:WHOLE_ARCHIVE,TradingCore>"
  GTest::gtest GTest::gmock nlohmann_json::nlohmann_json)
if(TS_BUILD_INFRA)
  target_link_libraries(TradingTests PRIVATE TradingInfra)
endif()
target_compile_definitions(TradingTests PRIVATE TS_TESTDATA_DIR="${PROJECT_SOURCE_DIR}/testdata")
ts_apply_common_options(TradingTests)

# TST-02②：每层一条运行命令（ctest -L unit / int / stress / fault / sys）
set(_ts_layers Unit Int Stress Fault Sys)
foreach(layer IN LISTS _ts_layers)
  string(TOLOWER "${layer}" label)
  add_test(NAME ${label} COMMAND TradingTests --gtest_filter=${layer}_* --gtest_output=xml:${CMAKE_BINARY_DIR}/test-results/${label}.xml)
  set_tests_properties(${label} PROPERTIES LABELS ${label} WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
endforeach()
# TST-02①：单元测试全部 < 2 分钟、集成 < 10 分钟
set_tests_properties(unit PROPERTIES TIMEOUT 120)
set_tests_properties(int PROPERTIES TIMEOUT 600)
# Sys_ 需要 Paper 账户（TST-03），本环境不运行
if(NOT TS_BUILD_INFRA)
  set_tests_properties(sys PROPERTIES DISABLED TRUE)
endif()
