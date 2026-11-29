<#
.SYNOPSIS
  追溯表生成（§9 第 4、5 条）：调用跨平台实现 scripts/trace.py。Agent5 在阶段验收时使用。
.DESCRIPTION
  -Strict：阶段退出判定（07 D-13）。传给 trace.py --strict：存在跳过 / 待执行 / 待评审项或「未完成」的需求时退出码 3。
  平时（不加 -Strict）行为不变：只有缺口 / 失败 / 未标需求的测试才返回非 0。
.EXAMPLE
  scripts\trace.ps1 -Phase P0 -Xml build\windows-msvc\test-results\unit.xml,build\windows-msvc\test-results\int.xml
.EXAMPLE
  scripts\trace.ps1 -Phase P0 -Strict -Xml build\windows-msvc\test-results\unit.xml,build\windows-msvc\test-results\int.xml,build\windows-msvc\test-results\fault.xml
#>
param(
  [string] $Phase = 'P0',
  [string[]] $Xml = @('build\windows-msvc\test-results\unit.xml'),
  [string] $Out = 'build\trace',
  # 脚本 / 人工结果（06 Q-29 之后的 trace.py --results）：静态检查结果与 docs\manual-results.md
  [string[]] $Results = @('build\trace\static-checks.tsv', 'docs\manual-results.md'),
  # 阶段退出判定（07 D-13）：未完成 / 跳过 / 待执行也算失败（退出码 3）
  [switch] $Strict
)
$ErrorActionPreference = 'Stop'
Set-Location (Join-Path $PSScriptRoot '..')
python scripts\static_checks.py all --results build\trace\static-checks.tsv | Out-Null
$resultArgs = @(); foreach ($r in $Results) { $resultArgs += @('--results', $r) }
$strictArgs = @(); if ($Strict) { $strictArgs = @('--strict') }
python scripts\trace.py --spec ..\03-requirements-spec-v1.2.md --phase $Phase --out $Out @strictArgs @resultArgs @Xml
exit $LASTEXITCODE
