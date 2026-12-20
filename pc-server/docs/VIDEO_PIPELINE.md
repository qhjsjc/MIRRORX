# Video pipeline design

The capture path uses DXGI Desktop Duplication to acquire an ID3D11Texture2D frame. Desktop Duplication normally supplies BGRA8; the D3D11 video-processor stage converts that texture into an NV12 D3D11 texture suitable for common H.264 NVENC input configurations.

Intended flow:
1. DxgiCapture::Acquire obtains the duplicated desktop texture.
2. D3D11VideoConverter::Convert performs BGRA-to-NV12 conversion on the GPU.
3. NvencEncoder::Encode accepts the NV12 texture and returns an H.264 Annex-B access unit.
4. FramePipeline prepends VideoFrameHeader and sends a framed Video packet.
5. Android receives the packet and queues the access unit into MediaCodec for SurfaceView rendering.

The converter is GPU-resident but performs a GPU video-processing conversion into a separate NV12 texture. It is therefore not accurately described as zero-copy.

## Remaining blocker

NvencEncoder.cpp is still a nonfunctional adapter stub. A complete SDK-backed implementation requires the NVIDIA Video Codec SDK headers and sample support classes, plus Windows build/test access. The SDK is distributed separately under NVIDIA's license. The current server does not yet invoke the frame pipeline, and the client cannot display frames until the encoder and server integration are completed.
