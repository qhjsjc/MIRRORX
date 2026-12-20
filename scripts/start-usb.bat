@echo off
setlocal
set "ROOT=%~dp0.."
set "SERVER=%ROOT%\build\pc-server\Release\mirrorx-server.exe"
if not exist "%SERVER%" set "SERVER=%ROOT%\mirrorx-server.exe"

where adb >nul 2>nul
if errorlevel 1 (
  echo Android Platform Tools (adb) was not found in PATH.
  echo Install Platform Tools and add its folder to PATH.
  pause
  exit /b 1
)

if not exist "%SERVER%" (
  echo MIRRORX server was not found:
  echo %SERVER%
  echo Build the source checkout or download the Windows bundle.
  pause
  exit /b 1
)

echo Checking connected Android devices...
adb devices
echo.
echo Creating USB tunnel: tablet localhost:47990 -^> PC localhost:47990
adb reverse tcp:47990 tcp:47990
if errorlevel 1 (
  echo Could not create ADB port forwarding.
  pause
  exit /b 1
)

echo.
echo Starting MIRRORX server. Set the Android app host to 127.0.0.1.
"%SERVER%" %*
set "SERVER_EXIT=%ERRORLEVEL%"

echo.
echo Removing USB tunnel...
adb reverse --remove tcp:47990
exit /b %SERVER_EXIT%
