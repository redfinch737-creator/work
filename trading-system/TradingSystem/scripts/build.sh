#!/usr/bin/env bash
# 用途：Linux 一键干净构建 + 运行单元测试（ARC-01.AC1 在本环境的等价物；TST-02 单元层每次构建运行）。
# 用法：scripts/build.sh [--clean] [--preset linux-gcc-debug] [--all-layers]
set -euo pipefail
cd "$(dirname "$0")/.."

preset="linux-gcc-debug"
clean=0
layers="unit"
while [[ $# -gt 0 ]]; do
  case "$1" in
    --clean) clean=1 ;;
    --preset) preset="$2"; shift ;;
    --all-layers) layers="unit|int|stress|fault" ;;
    *) echo "unknown option: $1" >&2; exit 2 ;;
  esac
  shift
done

if [[ $clean -eq 1 ]]; then rm -rf "build/${preset}"; fi
cmake --preset "${preset}"
cmake --build --preset "${preset}" --parallel
ctest --test-dir "build/${preset}" -L "${layers}" --output-on-failure
