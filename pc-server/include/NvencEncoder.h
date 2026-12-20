#pragma once
#include <d3d11.h>
#include <cstdint>
#include <memory>
#include <vector>

namespace mirrorx {
// Uses the NVIDIA Video Codec SDK when MIRRORX_NVENC_SDK_ROOT is configured.
// The NVENC driver DLL is loaded at runtime; it is supplied by the NVIDIA driver.
class NvencEncoder {
public:
    NvencEncoder() = default;
    ~NvencEncoder();
    NvencEncoder(const NvencEncoder&) = delete;
    NvencEncoder& operator=(const NvencEncoder&) = delete;
    bool Initialize(ID3D11Device* device, unsigned int width, unsigned int height,
                    unsigned int fps = 60, unsigned int bitrateKbps = 12000);
    bool Encode(ID3D11Texture2D* texture, std::vector<std::uint8_t>& annexB);
    void Shutdown();
    bool IsReady() const { return ready_; }
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
    bool ready_ = false;
    unsigned int width_ = 0;
    unsigned int height_ = 0;
};
}
