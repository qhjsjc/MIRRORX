# MIRRORX

Windows 11 PC to Android tablet screen mirroring and remote-control prototype.

## Current implementation

- Windows TCP listener and temporary six-digit PIN pairing.
- DXGI Desktop Duplication capture class using D3D11 textures.
- GPU video-processor conversion from captured BGRA frames to NV12.
- Frame packet pipeline that passes NV12 textures to the H.264 encoder interface.
- Android SurfaceView preview, framed TCP video receive loop, and MediaCodec decoder.
- Remote mouse movement, tap-to-left-click, long-press right-click, and keyboard input packet paths (needs real-device validation).
- Android two-finger scrolling and common keyboard keys (needs real-device validation).
- Windows server accepts a new client after the previous connection disconnects.
- If video capture or NVENC initialization fails, the paired session remains open for input-only control and Android displays a clear status message.
- GitHub Actions build checks for the Windows C++ server and Android client.

## Important status

**This is not yet a working screen-mirroring build.** The NVENC adapter is still a stub and returns failure, so live video is not transmitted yet. Latest GitHub Actions checks passed for both the Windows server and Android APK, but no physical PC/tablet connection test is claimed.

## Build requirements

- Windows 10/11, Visual Studio 2022 C++ desktop workload, and CMake 3.24+.
- Android Studio / Android SDK platform 35 and JDK 17.
- NVIDIA Video Codec SDK for the remaining hardware encoder integration. The SDK is distributed separately by NVIDIA and is subject to its license.

## Connect over USB (ADB)

USB networking uses Android Debug Bridge reverse forwarding so the Android app can connect to the PC through `127.0.0.1`; it does not require a public network port.

1. Enable USB debugging on the Android tablet and connect it to the Windows PC.
2. Build the Windows server, then double-click `scripts/start-usb.bat` (or run it from a terminal with optional server flags, for example `scripts\\start-usb.bat --fps=30`). The helper creates the ADB reverse tunnel, starts the server, and removes the tunnel when the server exits.
3. In the Android app, set the host to `127.0.0.1` and port to `47990`, then enter the six-digit PIN shown by the server.

For Wi-Fi, put both devices on the same trusted private network, enter the PC's local IPv4 address, and allow the server through Windows Firewall on Private networks only.

## Build

Windows server:
```powershell
cmake -S pc-server -B build/pc-server -A x64
cmake --build build/pc-server --config Release
.\\build\\pc-server\\Release\\mirrorx-server.exe --display=0 --fps=60 --bitrate=12000
```

Available capture settings: `--display=N` selects a DXGI output index, `--fps=15|30|60` sets the requested frame rate, and `--bitrate=1000..50000` sets the encoder bitrate in Kbps. These values are passed to the encoder interface; actual video quality/throughput remains unavailable until the NVENC adapter is implemented.

Android client:
```bash
gradle -p android-client assembleDebug
```

## Security

This is a personal-use prototype and encrypted sessions are intentionally not included. The six-digit PIN is only a basic pairing gate; use only on a trusted private Wi-Fi network. Do not expose the server to the public internet or configure public port forwarding.

## Performance terminology

The current capture/conversion design keeps frame processing on the GPU but creates a separate NV12 texture for color conversion. It is not zero-copy. Performance and latency claims require profiling on the target PC and tablet.
