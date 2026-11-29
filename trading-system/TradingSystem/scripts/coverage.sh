#!/usr/bin/env bash
# 用途：Linux 覆盖率报告（TST-01④ 的本环境等价物；RT-17 验证 clang + llvm-cov 分支覆盖）。
#   - 构建 linux-clang-coverage 预设（-fprofile-instr-generate -fcoverage-mapping）
#   - 运行单元 + 集成层测试（--gtest_filter='Unit_*:Int_*'）。**不含 Fault（及 Stress / Sys）层**，原因（07 §1.11、验收报告 §4）：
#     TST-01 的覆盖率门槛针对 domain / app 的业务逻辑，由单元 + 集成层负责达到；Fault 层测的是 Fake 的故障注入与启动序列的
#     失败路径，计入它会让"由故障注入顺带走到"的行看起来已被测试，掩盖单元 / 集成层的缺口。Fault 层照常由 ctest -L fault 运行。
#   - llvm-cov 只统计 src/core/domain/** 与 src/core/app/**（TST-01①），输出行 / 分支 / 函数覆盖汇总与 HTML
#   - coverage-exclusions.txt 中的文件级排除（每条带理由）以正则传给 -ignore-filename-regex
# 用法：scripts/coverage.sh [--no-build] [--build-dir <目录>]
#   --build-dir：构建目录（相对工程根目录或绝对路径），默认 build/linux-clang-coverage；也可用环境变量 TS_COVERAGE_BUILD_DIR。
#                并行开发时各自用自己的目录（例如 build/a3-clang），不共用预设默认目录（07 修复轮）。
set -euo pipefail
cd "$(dirname "$0")/.."
root="$(pwd)"
preset="linux-clang-coverage"
bdir="${TS_COVERAGE_BUILD_DIR:-build/${preset}}"
do_build=1
while [[ $# -gt 0 ]]; do
  case "$1" in
    --no-build) do_build=0; shift ;;
    --build-dir) bdir="${2:?--build-dir 需要目录参数}"; shift 2 ;;
    --build-dir=*) bdir="${1#--build-dir=}"; shift ;;
    *) echo "未知参数：$1（用法：scripts/coverage.sh [--no-build] [--build-dir <目录>]）" >&2; exit 2 ;;
  esac
done
bdir="${bdir%/}"
out="${bdir}/coverage"
if [[ "${out}" != /* ]]; then out_abs="${root}/${out}"; else out_abs="${out}"; fi

if [[ "${do_build}" -eq 1 ]]; then
  cmake --preset "${preset}" -B "${bdir}"
  cmake --build "${bdir}" --parallel
fi

LLVM_PROFDATA="${LLVM_PROFDATA:-$(command -v llvm-profdata-18 || command -v llvm-profdata)}"
LLVM_COV="${LLVM_COV:-$(command -v llvm-cov-18 || command -v llvm-cov)}"

rm -rf "${out}" && mkdir -p "${out}"
LLVM_PROFILE_FILE="${out_abs}/tests-%p.profraw" \
  "${bdir}/tests/TradingTests" --gtest_filter='Unit_*:Int_*' --gtest_output="xml:${out}/tests.xml" || test_rc=$?
"${LLVM_PROFDATA}" merge -sparse "${out}"/tests-*.profraw -o "${out}/tests.profdata"

ignore='(_deps|tests)/'
if [[ -f coverage-exclusions.txt ]]; then
  # 每行："<正则>  # 理由"；空行与 # 开头忽略
  extra="$(grep -v '^\s*#' coverage-exclusions.txt | sed 's/\s*#.*$//' | grep -v '^\s*$' | paste -sd'|' - || true)"
  if [[ -n "${extra}" ]]; then ignore="${ignore}|${extra}"; fi
fi

srcs=("${root}/src/core/domain" "${root}/src/core/app")
"${LLVM_COV}" report "${bdir}/tests/TradingTests" -instr-profile="${out}/tests.profdata" \
  -ignore-filename-regex="${ignore}" -show-branch-summary "${srcs[@]}" | tee "${out}/summary.txt"
"${LLVM_COV}" show "${bdir}/tests/TradingTests" -instr-profile="${out}/tests.profdata" \
  -ignore-filename-regex="${ignore}" -show-branches=count -format=html -output-dir="${out}/html" "${srcs[@]}"
"${LLVM_COV}" export "${bdir}/tests/TradingTests" -instr-profile="${out}/tests.profdata" \
  -ignore-filename-regex="${ignore}" -summary-only "${srcs[@]}" > "${out}/summary.json"

"${LLVM_COV}" export "${bdir}/tests/TradingTests" -instr-profile="${out}/tests.profdata" \
  -ignore-filename-regex="${ignore}" -format=lcov "${srcs[@]}" > "${out}/lcov.info"

echo "覆盖率报告：${out}/summary.txt、${out}/html/index.html"
# 门槛（TST-01、06 Q-30）：行覆盖 100%（扣除 TS_COV_EXCL 标记行）；分支覆盖只报告
gate_rc=0
python3 scripts/coverage_gate.py "${out}/lcov.info" --root "${root}" | tee "${out}/gate.txt" || gate_rc=${PIPESTATUS[0]}
if [[ "${test_rc:-0}" -ne 0 ]]; then exit "${test_rc}"; fi
exit "${gate_rc}"
