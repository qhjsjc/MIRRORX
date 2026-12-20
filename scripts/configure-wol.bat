@echo off
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0configure-wol.ps1"
if errorlevel 1 (
  echo.
  echo Wake-on-LAN setup reported an error.
)
pause
