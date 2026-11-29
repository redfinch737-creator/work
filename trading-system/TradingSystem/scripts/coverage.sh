#!/usr/bin/env bash
# 用途：Linux 覆盖率报告（TST-01④ 的本环境等价物；RT-17 验证 clang + llvm-cov 分支覆盖）。
#   - 构建 linux-clang-coverage 预设（-fprofile-instr-generate -fcoverage-mapping）
#   - 运行单元 + 集成层测试
#   - llvm-cov 只统计 src/core/domain/** 与 src/core/app/**（TST-01①），输出行 / 分支 / 函数覆盖汇总与 HTML
#   - coverage-exclusions.txt 中的文件级排除（每条带理由）以正则传给 -ignore-filename-regex
# 用法：scripts/coverage.sh [--no-build]
set -euo pipefail
cd "$(dirname "$0")/.."
root="$(pwd)"
preset="linux-clang-coverage"
bdir="build/${preset}"
out="${bdir}/coverage"

if [[ "${1:-}" != "--no-build" ]]; then
  cmake --preset "${preset}"
  cmake --build --preset "${preset}" --parallel
fi

LLVM_PROFDATA="${LLVM_PROFDATA:-$(command -v llvm-profdata-18 || command -v llvm-profdata)}"
LLVM_COV="${LLVM_COV:-$(command -v llvm-cov-18 || command -v llvm-cov)}"

rm -rf "${out}" && mkdir -p "${out}"
LLVM_PROFILE_FILE="${root}/${out}/tests-%p.profraw" \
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
