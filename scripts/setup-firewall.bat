@echo off
setlocal
set "SCRIPT=%~dp0setup-firewall.ps1"
set "REMOVE="
if /i "%~1"=="-Remove" set "REMOVE=-Remove"
powershell.exe -NoProfile -ExecutionPolicy Bypass -Command "Start-Process powershell.exe -Verb RunAs -ArgumentList @('-NoProfile','-ExecutionPolicy','Bypass','-File','%SCRIPT%','%REMOVE%')"
if errorlevel 1 (
  echo Could not launch the Windows Firewall setup.
  pause
  exit /b 1
)
