@echo off
setlocal
set "ROOT=%~dp0.."
cd /d "%ROOT%"

where cmake >nul 2>nul
if errorlevel 1 (
  echo CMake was not found. Install CMake 3.24+ and Visual Studio 2022 C++ tools.
  pause
  exit /b 1
)

if defined MIRRORX_NVENC_SDK_ROOT (
  echo Configuring MIRRORX with NVIDIA Video Codec SDK...
  cmake -S pc-server -B build\pc-server -A x64 -DMIRRORX_NVENC_SDK_ROOT="%MIRRORX_NVENC_SDK_ROOT%"
) else (
  echo Configuring MIRRORX without NVIDIA Video Codec SDK.
  echo Video encoding will remain unavailable until the SDK root is configured.
  cmake -S pc-server -B build\pc-server -A x64
)
if errorlevel 1 goto :failed

cmake --build build\pc-server --config Release
if errorlevel 1 goto :failed

where go >nul 2>nul
if errorlevel 1 (
  echo.
  echo Go 1.22+ was not found. Local mirroring is built, but remote mode needs the
  echo prebuilt mirrorx-relay-agent.exe from the Windows release bundle or Go 1.22+.
) else (
  if not exist build\pc-agent mkdir build\pc-agent
  go -C pc-agent build -o ..\build\pc-agent\mirrorx-relay-agent.exe .
  if errorlevel 1 goto :failed
  echo Remote relay agent build completed.
)

echo.
echo MIRRORX Windows server build completed:
echo %ROOT%\build\pc-server\Release\mirrorx-server.exe
pause
exit /b 0

:failed
echo.
echo MIRRORX build failed. Review the build output above.
pause
exit /b 1
