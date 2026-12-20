#pragma once
#include <d3d11.h>
#include <cstdint>
#include <vector>

namespace mirrorx {
// NVENC implementation is deliberately isolated behind this interface.
// Build with the NVIDIA Video Codec SDK headers/libs to enable hardware encoding.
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
    bool ready_ = false;
    unsigned int width_ = 0;
    unsigned int height_ = 0;
};
}
