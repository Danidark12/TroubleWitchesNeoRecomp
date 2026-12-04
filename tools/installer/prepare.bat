@echo off
rem RecompLauncher's setup step (see recomplauncher.json): installs the game here from the
rem player's files, without windows or questions. Players without RecompLauncher use INSTALL.bat.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0install.ps1" -Launcher %*
exit /b %errorlevel%
