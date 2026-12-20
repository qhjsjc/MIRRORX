#include "NvencEncoder.h"
#include <iostream>

#if defined(MIRRORX_ENABLE_NVENC)
#include <nvEncodeAPI.h>
#endif

namespace mirrorx {
NvencEncoder::~NvencEncoder() { Shutdown(); }

bool NvencEncoder::Initialize(ID3D11Device* device, unsigned int width,
                              unsigned int height, unsigned int fps,
                              unsigned int bitrateKbps) {
    Shutdown();
    if (!device || width == 0 || height == 0 || fps == 0 || bitrateKbps == 0)
        return false;
#if defined(MIRRORX_ENABLE_NVENC)
    // SDK-specific NV_ENCODE_API_FUNCTION_LIST setup and D3D11 resource
    // registration are intentionally implemented only when the SDK is supplied.
    // This guard prevents silently shipping a CPU readback fallback as "zero-copy".
    std::cerr << "NVENC SDK adapter integration is not yet complete.\n";
#else
    std::cerr << "Configure MIRRORX_NVENC_SDK_ROOT to enable NVENC SDK headers/libs.\n";
#endif
    width_ = width;
    height_ = height;
    return false;
}

bool NvencEncoder::Encode(ID3D11Texture2D*, std::vector<std::uint8_t>&) {
    return false;
}

void NvencEncoder::Shutdown() {
    ready_ = false;
    width_ = height_ = 0;
}
}
