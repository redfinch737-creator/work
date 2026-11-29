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
