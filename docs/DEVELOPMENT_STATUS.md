# Development status

## Implemented in main

- Windows TCP listener with a six-digit per-process pairing PIN and framed packet transport.
- Protocol version 2 handshake negotiates the selected monitor, frame rate (15/30/60), and bitrate (1,000–50,000 Kbps).
- DXGI Desktop Duplication capture and D3D11 BGRA-to-NV12 GPU video conversion.
- NVIDIA Video Codec SDK-backed Direct3D 11 H.264 NVENC adapter source, enabled with `MIRRORX_NVENC_SDK_ROOT`.
- H.264 Annex-B frame packets with width, height, and presentation timestamp metadata.
- Android SurfaceView video output with MediaCodec configuration from SPS/PPS; decoder restarts wait for a fresh SPS/PPS + IDR access unit.
- Remote pointer movement, tap-to-click, long-press right-click, drag-and-drop, two-finger wheel scrolling, physical keyboard keys, and soft-keyboard Unicode text input.
- Android connect/disconnect control, bounded connect timeout, reconnect attempts, and input-only status handling.
- DXGI device-loss recovery and capture/converter/encoder reinitialization after display resolution changes.
- Wi-Fi TCP transport, ADB reverse USB helper, and a Windows Firewall helper restricted to Private networks/local subnet.
- GitHub Actions build artifacts for the Windows server and Android debug APK.

## Remote internet mode

- Added a Render WebSocket relay service under `relay-server/`.
- Added a Windows Go relay agent that makes an outbound WSS connection and bridges it to the local MIRRORX TCP server.
- Added `--pin=N` and `--loopback` server options; remote launcher uses an 8-digit code and binds the PC listener only to localhost.
- Added Android OkHttp WebSocket transport. The app treats an HTTPS host value as remote relay mode and expects an 8-digit code; ordinary host/IP values retain the local TCP path.
- Render deployment is not yet created: the connected Render workspace could not access this private GitHub repository because Git deployment credentials are not configured.
- The remote mode still needs CI validation, relay deployment, and end-to-end physical testing.

## Validation boundary

No physical PC-to-tablet test has been performed yet, as requested. The full feature set will be assembled before the first end-to-end test.

The latest GitHub Actions run completed successfully for both the Windows server and Android client. The default CI build compiles the Windows server without the separately distributed NVIDIA SDK and builds the Android APK. It does not prove SDK-enabled NVENC compilation, real GPU encoding, real-time H.264 decoding, or physical device connectivity.

The following are intentionally reserved for the final test phase:
- Compile the SDK-enabled Windows server using the NVIDIA Video Codec SDK headers.
- Run H.264 encoding on the target NVIDIA GPU and decode on the Galaxy Tab.
- Verify Wi-Fi and ADB-reverse USB sessions.
- Verify touch, drag, wheel, keyboard, Unicode text, monitor selection, reconnects, and display mode changes.
- Measure frame rate, latency, bitrate, and thermal behavior.

## Remaining engineering work

- Complete final code review and resolve any CI build errors.
- Improve video decoder recovery around keyframes, dropped frames, and surface lifecycle.
- Finish first-run connection guidance, firewall setup, and final Windows server packaging.
- Prepare a repeatable final device-test checklist and release artifacts (checklist document added).

## Network and privacy

This is a personal-use application and encrypted sessions are intentionally not included. The PIN is a basic pairing gate. Use only on a trusted private network or USB ADB forwarding; do not expose TCP port 47990 to the public internet.
