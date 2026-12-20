# MIRRORX

Windows 11 PC to Android tablet screen mirroring and remote-control prototype.

## Current implementation

- Windows TCP listener and temporary six-digit PIN pairing.
- DXGI Desktop Duplication capture class using D3D11 textures.
- GPU video-processor conversion from captured BGRA frames to NV12.
- Frame packet pipeline that passes NV12 textures to the H.264 encoder interface.
- Android SurfaceView preview, framed TCP video receive loop, and MediaCodec decoder.
- Initial touch-to-mouse remote input packet path (needs real-device validation).
- GitHub Actions build checks for the Windows C++ server and Android client.

## Important status

**This is not yet a working screen-mirroring build.** The NVENC adapter is still a stub and returns failure. The server therefore does not transmit live video yet. The code has not been compiled on a Windows runner or Android runner in this session, and no physical-device test is claimed.

## Build requirements

- Windows 10/11, Visual Studio 2022 C++ desktop workload, and CMake 3.24+.
- Android Studio / Android SDK platform 35 and JDK 17.
- NVIDIA Video Codec SDK for the remaining hardware encoder integration. The SDK is distributed separately by NVIDIA and is subject to its license.

## Build

Windows server:
```powershell
cmake -S pc-server -B build/pc-server -A x64
cmake --build build/pc-server --config Release
```

Android client:
```bash
gradle -p android-client assembleDebug
```

## Security

This is a personal-use prototype and encrypted sessions are intentionally not included. The six-digit PIN is only a basic pairing gate; use only on a trusted private Wi-Fi network. Do not expose the server to the public internet or configure public port forwarding.

## Performance terminology

The current capture/conversion design keeps frame processing on the GPU but creates a separate NV12 texture for color conversion. It is not zero-copy. Performance and latency claims require profiling on the target PC and tablet.
