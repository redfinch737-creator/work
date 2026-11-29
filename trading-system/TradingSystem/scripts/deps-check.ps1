<#
.SYNOPSIS
  ARC-01.AC2/AC3 依赖检查与 NFR-07 依赖许可清单：调用跨平台实现 scripts/static_checks.py。
#>
$ErrorActionPreference = 'Stop'
Set-Location (Join-Path $PSScriptRoot '..')
python scripts\static_checks.py includes licenses forbidden-calls
exit $LASTEXITCODE
