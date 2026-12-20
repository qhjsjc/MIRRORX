# Development status

## Implemented in main

- Windows TCP listener with a six-digit per-process pairing PIN.
- Framed TCP packets with exact reads/writes and a 16 MiB payload limit.
- DXGI Desktop Duplication capture and D3D11 BGRA-to-NV12 conversion stages.
- Frame pipeline interface that packages Annex-B H.264 access units for Android.
- Android SurfaceView, TCP packet receiver, and MediaCodec decoder wrapper.
- Remote pointer movement, left click, long-press right click, two-finger wheel, and common keyboard / modifier / function-key packet mappings.
- Windows server can accept a subsequent client after disconnect.
- If capture, conversion, or NVENC initialization fails, the server keeps an input-only session open and Android displays that video is unavailable.
- Server command-line options: `--display=N`, `--fps=15|30|60`, and `--bitrate=1000..50000`; requested FPS now paces the frame pipeline.
- Pointer coordinates are mapped to the selected DXGI output rectangle, including monitors positioned left/above the primary display.
- `scripts/start-usb.bat` creates ADB port forwarding, starts the server, and removes forwarding on exit.

## Build verification

- GitHub Actions run `50610763735` completed successfully for Windows server and Android client.
- Later changes after that run require a fresh CI run.
- CI success verifies compilation and artifact generation only. It does not prove real-time capture, encoding, network operation, or physical tablet input.

## Remaining blockers

- `NvencEncoder.cpp` is still a stub: `Initialize` and `Encode` return failure. Live video transmission is therefore not available yet.
- The NVIDIA Video Codec SDK must be obtained separately. Setting `MIRRORX_NVENC_SDK_ROOT` only exposes the SDK header to the build; it does not complete the NVENC adapter.
- Android H.264 SPS/PPS/CSD handling and decoder recovery need validation against actual encoder output.
- DXGI access-lost recovery, display mode changes, frame pacing, adaptive bitrate, and actual multi-monitor discovery remain unfinished.
- Android now retries a dropped connection up to three times using the same pairing PIN; a server restart generates a new PIN and requires the user to reconnect manually.
- USB mode requires Android Platform Tools on the PC and USB debugging enabled on the tablet.
- Physical PC + Galaxy Tab testing is still required.

## Network and privacy

This is a personal-use prototype with no encrypted session transport. Use only on a trusted private network or USB ADB forwarding. Do not expose TCP port 47990 to the public internet.

## Next engineering steps

1. Complete the SDK-backed D3D11 NVENC adapter using the NVIDIA Video Codec SDK samples/API.
2. Add SPS/PPS and keyframe-aware MediaCodec configuration and recovery.
3. Improve Android reconnect UX for server restarts and provide explicit connect/disconnect controls.
4. Recover DXGI duplication after display changes or access loss.
5. Run CI after each code batch and test Wi-Fi + USB on physical devices.
