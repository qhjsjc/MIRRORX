# Development status

## Implemented code in main

- Windows TCP listener and six-digit pairing PIN handshake.
- Packet framing helpers with exact reads/writes and a 16 MiB payload ceiling.
- DXGI Desktop Duplication capture class returning D3D11 desktop textures.
- D3D11 video-processor stage for GPU BGRA-to-NV12 conversion.
- Frame pipeline that passes NV12 textures to the encoder interface and packages H.264 output for TCP.
- Android SurfaceView preview, framed TCP video receive loop, and MediaCodec decode wrapper.

## Not yet functional end-to-end

- NvencEncoder.cpp remains a stub: Initialize returns false and Encode returns false. The Windows server therefore stops before sending video.
- The server's capture/conversion/encoder pipeline has not been compiled or run on Windows.
- The Android app has not been built or tested on a physical Galaxy Tab.
- H.264 SPS/PPS configuration and stream recovery need validation with the real encoder output.
- Basic Android touch-to-Windows mouse input packet path has been added; it still needs physical-device validation.
- Keyboard input, wheel gestures, monitor selection, robust reconnect, USB ADB automation, quality controls, and physical-device testing remain unfinished.
- Encrypted sessions are intentionally out of scope for this single-user prototype; keep it on a trusted private network and do not port-forward it to the public internet.

## Required next work

1. Obtain the NVIDIA Video Codec SDK and complete the SDK-backed NVENC D3D11 adapter; this is still the blocker for actual live video.
2. Verify D3D11 video-processor format support and handle display mode changes / DXGI access-lost recovery.
3. Validate SPS/PPS delivery, keyframe cadence, decoder reconfiguration, and frame pacing.
4. Run Windows CMake and Android Gradle builds; then test Wi-Fi and USB port forwarding on real hardware.
5. Add authenticated key exchange, encrypted transport, replay protection, and rate limiting before untrusted-network use.

## Performance note

The current design performs GPU-resident BGRA-to-NV12 conversion into a separate texture. It is not zero-copy. Do not claim real-time performance until measured on the target PC and tablet.
