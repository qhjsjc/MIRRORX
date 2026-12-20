# MIRRORX

Windows 11 PC to Android tablet screen mirroring and remote-control application.

## Implemented components

- Windows TCP server with six-digit temporary PIN pairing and single-client session handling.
- DXGI Desktop Duplication capture using Direct3D 11.
- GPU video-processor conversion from captured BGRA frames to an NV12 texture.
- NVIDIA NVENC H.264 encoder adapter using the Video Codec SDK API when the SDK headers are configured.
- H.264 Annex-B frame packets with frame dimensions and presentation timestamps.
- Android SurfaceView video output using MediaCodec, configured from H.264 SPS/PPS parameter sets.
- Touch-based pointer movement, drag-and-drop, tap-to-left-click, long-press right-click, two-finger wheel scrolling, physical keyboard input, and Android soft-keyboard Unicode text input.
- Connection timeout, retry, connect/disconnect control, and input-only status handling.
- Android connection settings for monitor index, target FPS (15/30/60), and video bitrate (1,000–50,000 Kbps), negotiated through protocol version 2.
- DXGI device-loss recovery and capture/encoder reinitialization after display resolution changes.
- Wi-Fi TCP transport and ADB reverse USB helper.
- Windows and Android CI builds with downloadable build artifacts (30-day retention).

## Current validation boundary

The NVENC adapter is implemented in source, but it is compiled only when the NVIDIA Video Codec SDK headers are supplied. The default CI build intentionally does not include that separately distributed SDK. Therefore, a successful SDK-free build does not prove that hardware encoding is ready.

No physical PC-to-tablet tests have been performed yet, by design. The complete feature set will be assembled before the first end-to-end device test. The following still require final validation after development:
- SDK-enabled NVENC compilation and runtime initialization on the NVIDIA PC.
- Real-time H.264 decode and display on the Android tablet.
- Wi-Fi and ADB-reverse USB connection behavior.
- Mouse, touch, keyboard, multi-monitor, and reconnect behavior under real use.
- Frame rate, latency, bitrate, and thermal performance.

## Build requirements

- Windows 10/11, Visual Studio 2022 C++ desktop workload, and CMake 3.24+. Go 1.22+ is needed only when building the remote relay agent from source; the Windows release ZIP includes the prebuilt agent.
- Android Studio / Android SDK platform 35 and JDK 17.
- NVIDIA Video Codec SDK for hardware H.264 encoding. The SDK is distributed separately by NVIDIA and is subject to its license.

## Enable NVIDIA NVENC

1. Download the NVIDIA Video Codec SDK from the [official NVIDIA SDK page](https://developer.nvidia.com/video-codec-sdk) and accept its license terms.
2. Extract the SDK. The CMake root must contain `Interface/nvEncodeAPI.h`.
3. Configure and build:

```powershell
cmake -S pc-server -B build/pc-server -A x64 -DMIRRORX_NVENC_SDK_ROOT="C:/SDKs/Video_Codec_SDK"
cmake --build build/pc-server --config Release
```

4. Run on a Windows PC with a supported NVIDIA GPU and a current NVIDIA driver providing `nvEncodeAPI64.dll`.

Without the SDK root, the server still builds, but the video encoder remains unavailable and the client can enter input-only mode.

## Connect over USB (ADB)

1. Enable USB debugging on the Android tablet and connect it to the Windows PC.
2. Build the server using `scripts/build-windows.bat` if it has not been built yet.
3. Run `scripts/start-usb.bat`. The helper creates the ADB reverse tunnel, starts the server, and removes the tunnel when the server exits.
4. In the Android app, set host to `127.0.0.1`, port to `47990`, and enter the six-digit PIN printed by the server.

## Connect over Wi-Fi

1. Connect both devices to the same trusted private Wi-Fi network.
2. If Windows Firewall blocks the connection, double-click `scripts/setup-firewall.bat` and approve the Windows administrator prompt. It creates a TCP 47990 allow rule restricted to the Private profile and local subnet. To remove it, run `scripts/setup-firewall.bat -Remove` from a terminal.
3. Run `scripts/start-wifi.bat` on the PC. It displays the PC's local IPv4 address and the server prints the temporary PIN.
4. Enter the PC's local IPv4 address and the PIN in the Android app.

The firewall helper does not open the port on Public networks and does not configure router port forwarding.

## Remote connection over the internet (in development)

Remote mode uses a relay so neither device needs to accept an inbound internet connection. The Windows PC connects outward to the relay through WSS and the Android tablet joins using the same temporary 8-digit code. The PC's local MIRRORX TCP listener is bound to 127.0.0.1 in remote mode.

The relay is a WebSocket binary tunnel. It forwards the existing framed MIRRORX protocol without decoding video or input packets. WSS protects traffic between each device and the relay, but the relay terminates TLS and can technically access the forwarded stream; this is not end-to-end encryption. All video traffic passes through the relay, so it uses relay bandwidth. For an initial remote session, start with 30 FPS and 4,000 Kbps; 4 Mbps is roughly 1.8 GB of video data per hour before protocol overhead. The current relay is a TCP/WebSocket prototype, not a WebRTC low-latency media path.

### Current remote setup

1. Deploy `relay-server/render.yaml` as a Render Blueprint. The relay is configured for the Render free plan; free instances can sleep while idle, so the first connection may take time to wake.
2. Build the Windows bundle. Run `scripts/start-remote.bat` on the PC and keep its window open. It prints an 8-digit code and opens an outbound relay connection.
3. In the Android app, enter the relay's HTTPS base URL in the host field (for example, `https://your-relay.onrender.com`) and the 8-digit code in the PIN field. Port is ignored in remote mode.
4. Press Connect. Both devices can be on different networks.

Do not share the 8-digit code publicly. It grants control of the PC while the remote session is active. Stop the PC launcher to end the session.

Remote mode requires the relay to be deployed and the updated Android APK and Windows bundle to be installed. The remote path is still under CI validation and has not yet been tested on physical devices.

## Build

Windows server (easiest: run `scripts/build-windows.bat`):

```powershell
cmake -S pc-server -B build/pc-server -A x64
cmake --build build/pc-server --config Release
.\\build\\pc-server\\Release\\mirrorx-server.exe --display=0 --fps=60 --bitrate=12000
```

Available settings in the Android connection screen:
- Monitor index: choose one of the monitor indexes and resolutions printed in the Windows server console (0 is usually the primary monitor).
- FPS: 15, 30, or 60.
- Video bitrate: 1,000–50,000 Kbps when NVENC is enabled.

The Windows command-line options `--display=N`, `--fps=15|30|60`, and `--bitrate=1000..50000` provide server-side defaults; Android session settings take precedence.

Android client:

```bash
gradle -p android-client assembleDebug
```

## Security

This is a personal-use application and encrypted sessions are intentionally not included. The six-digit PIN is only a basic pairing gate. Use only on a trusted private network or USB ADB forwarding; do not expose the server to the public internet or configure public port forwarding.

## Performance terminology

Capture and color conversion remain on the GPU, but conversion creates a separate NV12 texture. This is not a zero-copy pipeline. Performance and latency claims require profiling on the target PC and tablet.


## Remote power-on from Windows shutdown (S5)

MIRRORX is adding a tablet-to-router Wake-on-LAN flow for starting the PC while Windows is shut down. The home router must send the final magic packet on the wired home LAN; a cloud relay cannot broadcast into a private LAN by itself.

1. Run scripts/configure-wol.bat as Administrator and select the wired Ethernet adapter.
2. Enable Wake-on-LAN / Wake from S5 in BIOS/UEFI.
3. Configure the router's supported remote-WOL feature for the PC's wired Ethernet MAC address.
4. Test waking the fully shut-down PC from the router's own remote-WOL interface.

Router APIs are vendor/model-specific. The actual MIRRORX tablet wake integration and persistent post-boot remote connection are not complete yet. See docs/REMOTE_POWER_ON.md. The router manufacturer, exact model, and firmware are required before implementing a safe, reliable router adapter.
