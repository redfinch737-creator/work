<#
.SYNOPSIS
  Windows 一键构建（ARC-01.AC1）。默认：windows-msvc 预设、Release、运行单元测试。
.DESCRIPTION
  需要 Visual Studio 2026（MSVC v145）与支持 "Visual Studio 18 2026" 生成器的 CMake。**未在本环境验证。**
  规格书 ARC-01.AC1 原文为 msbuild TradingSystem.sln；CMake 生成的 build\windows-msvc\TradingSystem.sln 可直接用 msbuild 构建：
    msbuild build\windows-msvc\TradingSystem.sln /p:Configuration=Release;Platform=x64
.EXAMPLE
  scripts\build.ps1 -Clean -Configuration Release
#>
param(
  [ValidateSet('Debug', 'Release')] [string] $Configuration = 'Release',
  [switch] $Clean,
  [switch] $AllLayers
)
$ErrorActionPreference = 'Stop'
Set-Location (Join-Path $PSScriptRoot '..')
if ($Clean -and (Test-Path 'build\windows-msvc')) { Remove-Item -Recurse -Force 'build\windows-msvc' }
cmake --preset windows-msvc
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
cmake --build --preset ("windows-msvc-" + $Configuration.ToLower()) --parallel
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
$labels = if ($AllLayers) { 'unit|int|stress|fault' } else { 'unit' }
ctest --test-dir build\windows-msvc -C $Configuration -L $labels --output-on-failure
exit $LASTEXITCODE
