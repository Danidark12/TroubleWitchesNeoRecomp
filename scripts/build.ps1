# Developer build of Trouble Witches Neo! Recomp (players use INSTALL.bat from the release zip).
#
# Needs: Visual Studio 2026 (Desktop development with C++, C++ Clang Compiler for Windows),
# CMake, Ninja, the ReXGlue SDK 0.13 for Windows (pass -Sdk or set REXGLUE_SDK), and
# assets\default.xex from your own copy of the game (never commit it).
param([string]$Sdk = $env:REXGLUE_SDK)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
Set-Location $root
if (-not (Test-Path 'assets\default.xex')) { throw 'Put default.xex from your copy of the game in assets\ first.' }

if (-not $Sdk) { $Sdk = Join-Path $env:USERPROFILE 'rexglue-sdk' }
$exe = Get-ChildItem -LiteralPath $Sdk -Recurse -Filter rexglue.exe -ErrorAction SilentlyContinue | Select-Object -First 1
if (-not $exe) { throw 'ReXGlue SDK not found. Pass -Sdk <folder> or set REXGLUE_SDK.' }
$Sdk = Split-Path -Parent $exe.DirectoryName

$vsw = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$vs = & $vsw -latest -prerelease -products * -property installationPath
& (Join-Path $vs 'Common7\Tools\Launch-VsDevShell.ps1') -Arch amd64 -HostArch amd64 -SkipAutomaticLocation | Out-Null
if (Test-Path 'C:\Program Files\LLVM\bin') { $env:PATH = 'C:\Program Files\LLVM\bin;' + $env:PATH }
$env:PATH = (Join-Path $Sdk 'bin') + ';' + $env:PATH
$env:CMAKE_PREFIX_PATH = $Sdk
Set-Location $root

cmake --preset win-amd64
if ($LASTEXITCODE) { throw 'cmake configure failed' }
cmake --build --preset win-amd64-release
if ($LASTEXITCODE) { throw 'build failed' }
Write-Host 'Built: out\build\win-amd64\Release\twneo.exe' -ForegroundColor Green
