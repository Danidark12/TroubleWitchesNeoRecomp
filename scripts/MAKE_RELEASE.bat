@echo off
title Trouble Witches Neo! Recomp - make release
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0make_release.ps1" %*
echo.
pause
