# 编译选项（NFR-04 可复现、ARC-01 跨编译器、TST-01 覆盖率）
#
# 提供函数 ts_apply_common_options(<target>)，供 TradingCore / TradingTests 等调用。
#
# NFR-04：MSVC 用 /fp:strict；GCC/Clang 用 -ffp-contract=off 且不得开 -ffast-math，
#         保证 double（只用于指标计算）在不同编译器下不做 FMA 融合等改变结果的优化。
#         "禁用并行归约"：工程内不使用 std::execution::par / OpenMP，由代码评审与 static_checks.py 检查。

function(ts_apply_common_options target)
  if(MSVC)
    target_compile_options(${target} PRIVATE
      /W4 /permissive- /utf-8 /EHsc /fp:strict /Zc:__cplusplus /Zc:preprocessor)
    if(TS_WARNINGS_AS_ERRORS)
      target_compile_options(${target} PRIVATE /WX)
    endif()
    # NFR-01 / RT-18：发布构建不开 /GL 与 /LTCG
    set_property(TARGET ${target} PROPERTY INTERPROCEDURAL_OPTIMIZATION OFF)
  else()
    target_compile_options(${target} PRIVATE
      -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow
      -ffp-contract=off -fno-fast-math)
    if(TS_WARNINGS_AS_ERRORS)
      target_compile_options(${target} PRIVATE -Werror)
    endif()
    # D-09（07 §3、A3-06）：GCC ≥ 12 在优化构建（Release / RelWithDebInfo / MinSizeRel）中，对 std::vector 拷贝构造内联后的
    # __builtin_memmove 报 -Warray-bounds（"... out of the bounds"）；关掉它之后同一处再报 -Wstringop-overflow
    # （"writing between 2 and 9223372036854775807 bytes into a region of size 1"，OrderStateMachine.cpp 中
    # TransitionResult 的拷贝，std::vector<OrderAction>）。两者是同一个 GCC 已知误报（libstdc++ 内联后的流敏感分析
    # 把"元素数为 1"与"元素数 ≥ 2"的路径混在一起；Debug（-O0）、clang、MSVC 均不触发）。
    # 只对 GCC ≥ 12 的这几种构建类型局部关闭这两个告警，其余告警仍为错误；ASan / UBSan 构建与全部测试照常验证内存访问。
    if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_CXX_COMPILER_VERSION VERSION_GREATER_EQUAL 12)
      target_compile_options(${target} PRIVATE
        "$<$<CONFIG:Release,RelWithDebInfo,MinSizeRel>:-Wno-array-bounds;-Wno-stringop-overflow>")
    endif()
  endif()

  if(TS_ENABLE_COVERAGE)
    if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
      target_compile_options(${target} PRIVATE -fprofile-instr-generate -fcoverage-mapping)
      target_link_options(${target} PRIVATE -fprofile-instr-generate)
    else()
      message(FATAL_ERROR "TS_ENABLE_COVERAGE 需要 clang / clang-cl（TST-01④、RT-17）")
    endif()
  endif()
endfunction()
