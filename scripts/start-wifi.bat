@echo off
setlocal
set "ROOT=%~dp0.."
set "SERVER=%ROOT%\build\pc-server\Release\mirrorx-server.exe"
if not exist "%SERVER%" set "SERVER=%ROOT%\mirrorx-server.exe"

if not exist "%SERVER%" (
  echo MIRRORX server was not found:
  echo %SERVER%
  echo Build the source checkout or download the Windows bundle.
  pause
  exit /b 1
)

echo Local IPv4 addresses:
ipconfig | findstr /i "IPv4"
echo.
echo Connect the Android tablet to the same trusted private Wi-Fi network.
echo If Windows Firewall blocks the connection, run "%ROOT%\scripts\setup-firewall.bat".
echo The firewall helper allows TCP 47990 on Private networks only.
echo The pairing PIN will be printed by the server below.
echo.
"%SERVER%" %*
set "SERVER_EXIT=%ERRORLEVEL%"
echo.
echo MIRRORX server stopped with exit code %SERVER_EXIT%.
pause
exit /b %SERVER_EXIT%
