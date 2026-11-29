#!/usr/bin/env bash
# 用途：头文件自包含检查（p0-worklist §"每个公共头文件单独编译"）：src/core、src/infra/tools/ib_connect_smoke（07 A3-05）与 tests/{support,fakes} 下每个 .h
#       单独作为翻译单元编译（-fsyntax-only），g++ 与 clang++ 都用工程的告警选项（-Werror）。
# 用法：scripts/check_headers.sh   （需先配置 linux-gcc-debug 预设，以取得 _deps 下 GoogleTest / nlohmann_json 的头文件）
set -uo pipefail
cd "$(dirname "$0")/.."
root="$(pwd)"
deps="${root}/build/linux-gcc-debug/_deps"
if [[ ! -d "${deps}/googletest-src" ]]; then echo "请先运行 cmake --preset linux-gcc-debug" >&2; exit 2; fi
flags=(-std=c++20 -fsyntax-only -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow -Werror
       -DTS_ORDER_ENTRY_ENABLED=0 -DTS_PROJECT_VERSION=\"0.0.0\" -DTS_TESTDATA_DIR=\"${root}/testdata\"
       -I"${root}/src/core" -I"${root}/tests/support" -I"${root}/tests/fakes"
       -isystem "${deps}/googletest-src/googletest/include" -isystem "${deps}/googletest-src/googlemock/include"
       -isystem "${deps}/nlohmann_json-src/include")
fail=0
count=0
for cxx in g++ clang++; do
  while IFS= read -r h; do
    count=$((count + 1))
    if ! printf '#include "%s"\n' "${h}" | "${cxx}" "${flags[@]}" -x c++ - 2>/tmp/ts-hdr.err; then
      echo "[${cxx}] FAIL ${h}"; sed 's/^/    /' /tmp/ts-hdr.err | head -20; fail=1
    fi
  done < <(find src/core src/infra/tools/ib_connect_smoke tests/support tests/fakes -name '*.h' | sort)
done
echo "头文件自包含检查：${count} 次编译（g++ + clang++），$([[ ${fail} -eq 0 ]] && echo PASS || echo FAIL)"
exit "${fail}"
