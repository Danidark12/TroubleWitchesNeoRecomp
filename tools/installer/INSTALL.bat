@echo off
title Trouble Witches Neo! Recomp - installer
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0installer\install.ps1" %*
echo.
pause
