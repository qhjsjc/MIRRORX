# MIRRORX final device validation checklist

This checklist is intentionally for the final validation phase. Do not start physical PC-to-tablet testing until feature implementation and packaging are considered complete.

## Prerequisites

- [ ] Windows 10/11 PC with current NVIDIA graphics driver.
- [ ] NVIDIA Video Codec SDK installed separately and its license accepted.
- [ ] `MIRRORX_NVENC_SDK_ROOT` points to the SDK folder containing `Interface/nvEncodeAPI.h`.
- [ ] Galaxy Tab runs Android 8.0 (API 26) or later.
- [ ] Both devices are on a trusted private Wi-Fi network, or USB debugging is enabled for ADB.
- [ ] No public router port forwarding is configured for TCP 47990.

## Build and packaging

- [ ] Build the Windows server with the SDK-enabled command in README.
- [ ] Confirm the build actually compiles `NvencEncoder.cpp` with `MIRRORX_ENABLE_NVENC`.
- [ ] Launch the server and confirm it reports the available monitor indexes and a temporary six-digit PIN.
- [ ] Install the generated Android APK.
- [ ] Confirm the app version and permissions are correct.

## Wi-Fi connection

- [ ] Run `scripts/setup-firewall.bat` and approve elevation.
- [ ] Confirm the firewall rule is limited to Private profile, local subnet, TCP 47990, and the MIRRORX server executable.
- [ ] Run `scripts/start-wifi.bat`.
- [ ] Enter the PC's local IPv4 address, port 47990, and the current PIN in Android.
- [ ] Confirm pairing succeeds and the video appears.

## USB connection

- [ ] Connect the tablet by USB and approve its debugging prompt.
- [ ] Confirm `adb devices` lists the tablet as `device`.
- [ ] Run `scripts/start-usb.bat`.
- [ ] Enter host `127.0.0.1`, port 47990, and the current PIN.
- [ ] Confirm pairing and video streaming work over the reverse tunnel.

## Video quality and recovery

- [ ] Confirm H.264 frames decode and render continuously.
- [ ] Try 15, 30, and 60 FPS settings.
- [ ] Try a low, medium, and high bitrate within the supported range.
- [ ] Switch the selected monitor and verify the correct display is captured.
- [ ] Change display resolution and confirm capture/encoder recovery.
- [ ] Disconnect/reconnect and confirm the decoder waits for a fresh SPS/PPS + IDR frame.
- [ ] Check for sustained frame drops, freezes, excessive latency, or overheating.

## Remote input

- [ ] Pointer movement reaches the selected monitor, including monitors positioned left or above the primary display.
- [ ] Tap performs left click.
- [ ] Long press performs right click.
- [ ] Drag-and-drop works.
- [ ] Two-finger scrolling works.
- [ ] Physical keyboard letters, numbers, modifiers, navigation keys, and F1–F12 work.
- [ ] Android soft-keyboard text works with Korean, English, numbers, and punctuation.
- [ ] Disconnecting during input does not leave a mouse button or key held down.

## Final security and release checks

- [ ] Confirm the firewall rule is not enabled for Public networks.
- [ ] Confirm no router port forwarding or public exposure exists.
- [ ] Remove the firewall rule with `scripts/setup-firewall.bat -Remove` if no longer needed.
- [ ] Record actual FPS, bitrate, latency, and thermal observations.
- [ ] Archive the tested APK and Windows bundle with their commit SHA.
