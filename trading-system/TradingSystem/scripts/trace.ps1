<#
.SYNOPSIS
  追溯表生成（§9 第 4、5 条）：调用跨平台实现 scripts/trace.py。Agent5 在阶段验收时使用。
.EXAMPLE
  scripts\trace.ps1 -Phase P0 -Xml build\windows-msvc\test-results\unit.xml,build\windows-msvc\test-results\int.xml
#>
param(
  [string] $Phase = 'P0',
  [string[]] $Xml = @('build\windows-msvc\test-results\unit.xml'),
  [string] $Out = 'build\trace'
)
$ErrorActionPreference = 'Stop'
Set-Location (Join-Path $PSScriptRoot '..')
python scripts\trace.py --spec ..\03-requirements-spec-v1.2.md --phase $Phase --out $Out @Xml
exit $LASTEXITCODE
