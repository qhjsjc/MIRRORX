#include "FramePipeline.h"
#include <chrono>
#include <cstring>
#include <algorithm>
#include <thread>
namespace mirrorx {
bool StreamCapturedFrames(SOCKET client, DxgiCapture& capture,
                          D3D11VideoConverter& converter,
                          NvencEncoder& encoder, unsigned int maxFrames, unsigned int targetFps) {
    unsigned int sentFrames = 0;
    const unsigned int safeFps = std::clamp(targetFps, 1u, 240u);
    const auto frameInterval = std::chrono::microseconds(1000000 / safeFps);
    auto nextFrameTime = std::chrono::steady_clock::now();
    while (maxFrames == 0 || sentFrames < maxFrames) {
        std::this_thread::sleep_until(nextFrameTime);
        nextFrameTime += frameInterval;
        CapturedFrame frame;
        if (!capture.Acquire(frame, 100)) continue;
        Microsoft::WRL::ComPtr<ID3D11Texture2D> nv12;
        const bool converted = converter.Convert(frame.texture.Get(), nv12.GetAddressOf());
        const auto pts = static_cast<std::uint64_t>(
            std::chrono::duration_cast<std::chrono::microseconds>(
                std::chrono::steady_clock::now().time_since_epoch()).count());
        const auto width = frame.duplication.ModeDesc.Width;
        const auto height = frame.duplication.ModeDesc.Height;
        capture.ReleaseFrame();
        if (!converted) continue;
        std::vector<std::uint8_t> encoded;
        if (!encoder.Encode(nv12.Get(), encoded) || encoded.empty()) continue;
        VideoFrameHeader meta{width, height, pts};
        std::vector<std::uint8_t> payload(sizeof(meta) + encoded.size());
        std::memcpy(payload.data(), &meta, sizeof(meta));
        std::memcpy(payload.data() + sizeof(meta), encoded.data(), encoded.size());
        if (!SendPacket(client, PacketType::Video, payload)) return false;
        ++sentFrames;
        const auto now = std::chrono::steady_clock::now();
        if (now > nextFrameTime + frameInterval * 3) nextFrameTime = now;
    }
    return true;
}
}
