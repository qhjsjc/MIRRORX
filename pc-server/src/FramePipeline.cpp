#include "FramePipeline.h"
#include "InputController.h"
#include <chrono>
#include <cstring>
#include <algorithm>
#include <thread>

namespace mirrorx {
bool StreamCapturedFrames(SOCKET client, DxgiCapture& capture,
                          D3D11VideoConverter& converter,
                          NvencEncoder& encoder, unsigned int maxFrames,
                          unsigned int targetFps, unsigned int bitrateKbps) {
    unsigned int sentFrames = 0;
    const unsigned int safeFps = std::clamp(targetFps, 1u, 240u);
    const auto frameInterval = std::chrono::microseconds(1000000 / safeFps);
    auto nextFrameTime = std::chrono::steady_clock::now();
    unsigned int activeWidth = capture.OutputWidth();
    unsigned int activeHeight = capture.OutputHeight();
    unsigned int conversionFailures = 0;
    unsigned int encodingFailures = 0;

    while (maxFrames == 0 || sentFrames < maxFrames) {
        std::this_thread::sleep_until(nextFrameTime);
        nextFrameTime += frameInterval;

        CapturedFrame frame;
        if (!capture.Acquire(frame, 100)) {
            if (!capture.IsReady()) {
                // DXGI_ERROR_ACCESS_LOST / device reset: rebuild duplication and
                // all device-bound GPU resources before resuming the stream.
                std::this_thread::sleep_for(std::chrono::milliseconds(250));
                if (!capture.Initialize(capture.OutputIndex())) continue;
                SetRemoteInputBounds(capture.OutputLeft(), capture.OutputTop(),
                                     capture.OutputWidth(), capture.OutputHeight());
                activeWidth = capture.OutputWidth();
                activeHeight = capture.OutputHeight();
                converter.Shutdown();
                encoder.Shutdown();
                if (!converter.Initialize(capture.Device(), activeWidth, activeHeight) ||
                    !encoder.Initialize(capture.Device(), activeWidth, activeHeight,
                                        safeFps, bitrateKbps)) return false;
                nextFrameTime = std::chrono::steady_clock::now();
            }
            continue;
        }

        const unsigned int width = frame.duplication.ModeDesc.Width;
        const unsigned int height = frame.duplication.ModeDesc.Height;
        if (width != activeWidth || height != activeHeight) {
            capture.ReleaseFrame();
            converter.Shutdown();
            encoder.Shutdown();
            activeWidth = width;
            activeHeight = height;
            SetRemoteInputBounds(capture.OutputLeft(), capture.OutputTop(), width, height);
            if (!converter.Initialize(capture.Device(), activeWidth, activeHeight) ||
                !encoder.Initialize(capture.Device(), activeWidth, activeHeight,
                                    safeFps, bitrateKbps)) return false;
            continue;
        }

        Microsoft::WRL::ComPtr<ID3D11Texture2D> nv12;
        const bool converted = converter.Convert(frame.texture.Get(), nv12.GetAddressOf());
        const auto pts = static_cast<std::uint64_t>(
            std::chrono::duration_cast<std::chrono::microseconds>(
                std::chrono::steady_clock::now().time_since_epoch()).count());
        capture.ReleaseFrame();
        if (!converted) {
            if (++conversionFailures >= 60) return false;
            continue;
        }
        conversionFailures = 0;

        std::vector<std::uint8_t> encoded;
        if (!encoder.Encode(nv12.Get(), encoded) || encoded.empty()) {
            if (++encodingFailures >= 60) return false;
            continue;
        }
        encodingFailures = 0;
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
