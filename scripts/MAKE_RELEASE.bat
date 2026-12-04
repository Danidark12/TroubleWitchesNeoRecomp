@echo off
title Trouble Witches Neo! Recomp - make release
set "ver=%~1"
if "%ver%"=="" set /p "ver=Version number (for example 1.0.1): "
if "%ver%"=="" set "ver=1.0.0"
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0make_release.ps1" -Version %ver%
echo.
pause
