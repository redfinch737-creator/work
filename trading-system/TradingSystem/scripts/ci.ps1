<#
.SYNOPSIS
  TST-01⑤ "流水线" = 孟军电脑上的一条命令：每次合并到主分支前运行。**未在本环境验证。**
  依次：静态检查 → 干净构建 + 单元 + 集成 → 覆盖率 → 追溯表。任一步失败即停止并返回非 0。
#>
$ErrorActionPreference = 'Stop'
Set-Location (Join-Path $PSScriptRoot '..')
python scripts\static_checks.py all; if ($LASTEXITCODE) { exit $LASTEXITCODE }
& scripts\build.ps1 -Clean -Configuration Release -AllLayers; if ($LASTEXITCODE) { exit $LASTEXITCODE }
& scripts\coverage.ps1; if ($LASTEXITCODE) { exit $LASTEXITCODE }
& scripts\trace.ps1 -Phase P0 -Xml build\windows-msvc\test-results\unit.xml,build\windows-msvc\test-results\int.xml
exit $LASTEXITCODE
