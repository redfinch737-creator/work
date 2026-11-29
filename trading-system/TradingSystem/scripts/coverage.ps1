<#
.SYNOPSIS
  TST-01④：一键生成两份覆盖率报告（行覆盖：VS 2026 自带覆盖率工具；分支覆盖：clang-cl + llvm-cov）。**未在本环境验证（RT-17）。**
.DESCRIPTION
  1) 分支覆盖：windows-clangcl-coverage 预设构建 TradingCore + TradingTests，运行 Unit_* 与 Int_*
     （不含 Fault / Stress / Sys 层：TST-01 门槛针对 domain / app 业务逻辑，由单元 + 集成层负责；Fault 层测 Fake 故障注入与
     启动失败路径，计入会掩盖单元 / 集成层的缺口。Fault 层照常由 ctest -L fault 运行。07 §1.11、验收报告 §4），
     llvm-profdata merge → llvm-cov report/show，只统计 src\core\domain 与 src\core\app。
  2) 行覆盖：Microsoft.CodeCoverage.Console（VS 2026 Enterprise/Community 是否提供需 RT-17 实测）收集 windows-msvc Debug 构建的覆盖率。
  RT-17 不可行时：分支要求降级为"订单状态机、再平衡、风控链三个模块人工分支表"，并记入变更记录（TST-01④）。
#>
param([switch] $SkipLineCoverage)
$ErrorActionPreference = 'Stop'
Set-Location (Join-Path $PSScriptRoot '..')
$out = 'build\windows-clangcl-coverage\coverage'

cmake --preset windows-clangcl-coverage; if ($LASTEXITCODE) { exit $LASTEXITCODE }
cmake --build --preset windows-clangcl-coverage --parallel; if ($LASTEXITCODE) { exit $LASTEXITCODE }
New-Item -ItemType Directory -Force $out | Out-Null
$env:LLVM_PROFILE_FILE = (Join-Path (Resolve-Path $out) 'tests-%p.profraw')
& build\windows-clangcl-coverage\tests\TradingTests.exe --gtest_filter='Unit_*:Int_*'
llvm-profdata merge -sparse (Get-ChildItem "$out\tests-*.profraw").FullName -o "$out\tests.profdata"
# 文件级排除（coverage-exclusions.txt，每行 "<正则>  # 理由"）
$ignore = '(_deps|tests)[\\/]'
$extra = Get-Content coverage-exclusions.txt | Where-Object { $_ -notmatch '^\s*#' -and $_.Trim() } | ForEach-Object { ($_ -replace '\s*#.*$', '') -replace '/', '[\\/]' }
if ($extra) { $ignore = $ignore + '|' + ($extra -join '|') }
llvm-cov report build\windows-clangcl-coverage\tests\TradingTests.exe -instr-profile="$out\tests.profdata" `
  -ignore-filename-regex=$ignore -show-branch-summary src\core\domain src\core\app | Tee-Object "$out\summary.txt"
llvm-cov show build\windows-clangcl-coverage\tests\TradingTests.exe -instr-profile="$out\tests.profdata" `
  -ignore-filename-regex=$ignore -show-branches=count -format=html -output-dir="$out\html" src\core\domain src\core\app
llvm-cov export build\windows-clangcl-coverage\tests\TradingTests.exe -instr-profile="$out\tests.profdata" `
  -ignore-filename-regex=$ignore -format=lcov src\core\domain src\core\app | Out-File -Encoding utf8 "$out\lcov.info"
# 门槛（TST-01、06 Q-30）：扣除 TS_COV_EXCL 标记行后行覆盖 100%（本环境未验证 Windows 路径归一化）
python scripts\coverage_gate.py "$out\lcov.info" --root .
$gateRc = $LASTEXITCODE

if (-not $SkipLineCoverage) {
  # VS 自带行覆盖率（需 RT-17 确认工具名称与版本）
  Microsoft.CodeCoverage.Console collect build\windows-msvc\tests\Debug\TradingTests.exe --output "$out\line-coverage.cobertura.xml" --output-format cobertura
}
exit $gateRc
