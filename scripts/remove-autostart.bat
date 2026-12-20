@echo off
schtasks /Delete /TN "MIRRORX Server" /F
if exist "%~dp0..\mirrorx-pairing-pin.txt" del "%~dp0..\mirrorx-pairing-pin.txt"
echo MIRRORX auto-start task removed.
pause
