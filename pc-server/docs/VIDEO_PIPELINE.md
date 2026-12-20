# Video pipeline and NVENC setup

## Data path

1. `DxgiCapture` acquires a desktop frame as a Direct3D 11 BGRA texture.
2. `D3D11VideoConverter` converts BGRA to an NV12 Direct3D 11 texture on the GPU.
3. `NvencEncoder` registers/maps that NV12 texture with NVENC and produces an H.264 Annex-B access unit.
4. `FramePipeline` adds the frame dimensions/timestamp header and sends the access unit in a Video packet.
5. Android extracts SPS/PPS from Annex-B access units, configures `MediaCodec`, and renders decoded frames to the SurfaceView.

The protocol's version-2 Hello payload also negotiates the selected DXGI output, target frame rate, and bitrate before capture starts.

The conversion uses a GPU video-processor stage and a separate NV12 texture. It is GPU-resident, but should not be described as zero-copy.

## Enable NVIDIA hardware encoding

The NVENC adapter is compiled only when the NVIDIA Video Codec SDK headers are supplied. The NVENC driver library itself is loaded at runtime from the installed NVIDIA display driver.

1. Download the NVIDIA Video Codec SDK from the [official NVIDIA SDK page](https://developer.nvidia.com/video-codec-sdk) and accept its license terms.
2. Extract the SDK to a local directory. The directory passed to CMake must contain the SDK's `Interface/nvEncodeAPI.h`.
3. Configure the Windows x64 build with the SDK root, for example:

```powershell
cmake -S pc-server -B build/pc-server -A x64 -DMIRRORX_NVENC_SDK_ROOT="C:/SDKs/Video_Codec_SDK"
cmake --build build/pc-server --config Release
```

4. Run the server on a Windows PC with an NVIDIA display driver that exposes `nvEncodeAPI64.dll` and a GPU that supports H.264 NVENC.

When the SDK root is omitted, the server still builds but video encoding is unavailable; the app can retain its input-only session. A successful SDK-free CI build does not verify the SDK-enabled adapter or actual GPU encoding.

## Current validation boundary

- GitHub Actions validates the Windows server's SDK-free configuration and the Android Gradle build.
- The SDK-enabled NVENC path must additionally be compiled with the licensed SDK headers and tested on the target PC.
- H.264 decoding depends on the target Android device's MediaCodec implementation and still requires a real PC-to-tablet streaming test.
- Wi-Fi and ADB-reverse USB transport are implemented, but both require testing on the actual devices.
- Monitor, FPS, and bitrate values are negotiated per Android connection. The server validates the selected monitor range, FPS options, and bitrate range.
