#include "NvencEncoder.h"
#include <iostream>
#include <algorithm>
#include <cstring>

#if defined(MIRRORX_ENABLE_NVENC)
#include <Windows.h>
#include <nvEncodeAPI.h>
#endif

namespace mirrorx {
struct NvencEncoder::Impl {
#if defined(MIRRORX_ENABLE_NVENC)
    HMODULE library = nullptr;
    NV_ENCODE_API_FUNCTION_LIST api{};
    NV_ENC_SESSION_HANDLE session = nullptr;
    NV_ENC_OUTPUT_PTR bitstream = nullptr;
    NV_ENC_REGISTERED_PTR registered = nullptr;
    NV_ENC_INPUT_PTR mapped = nullptr;
    ID3D11Texture2D* registeredTexture = nullptr;
    std::uint64_t frameIndex = 0;
    NV_ENC_CONFIG config{};
#endif
};

NvencEncoder::NvencEncoder() = default;
NvencEncoder::~NvencEncoder() { Shutdown(); }

bool NvencEncoder::Initialize(ID3D11Device* device, unsigned int width,
                              unsigned int height, unsigned int fps,
                              unsigned int bitrateKbps) {
    Shutdown();
    if (!device || width == 0 || height == 0 || (width & 1) || (height & 1) ||
        fps == 0 || bitrateKbps < 100 || bitrateKbps > 200000) return false;
#if defined(MIRRORX_ENABLE_NVENC)
    auto state = std::make_unique<Impl>();
    state->library = LoadLibraryW(L"nvEncodeAPI64.dll");
    if (!state->library) {
        std::cerr << "NVIDIA NVENC driver library nvEncodeAPI64.dll was not found.\n";
        return false;
    }
    using CreateInstanceFn = NVENCSTATUS (NVENCAPI *)(NV_ENCODE_API_FUNCTION_LIST*);
    auto createInstance = reinterpret_cast<CreateInstanceFn>(
        GetProcAddress(state->library, "NvEncodeAPICreateInstance"));
    if (!createInstance) {
        std::cerr << "NvEncodeAPICreateInstance export was not found.\n";
        FreeLibrary(state->library);
        return false;
    }
    state->api.version = NV_ENCODE_API_FUNCTION_LIST_VER;
    if (createInstance(&state->api) != NV_ENC_SUCCESS) {
        std::cerr << "Could not initialize the NVENC API function table.\n";
        FreeLibrary(state->library);
        return false;
    }

    NV_ENC_OPEN_ENCODE_SESSION_EX_PARAMS openParams{};
    openParams.version = NV_ENC_OPEN_ENCODE_SESSION_EX_PARAMS_VER;
    openParams.device = device;
    openParams.deviceType = NV_ENC_DEVICE_TYPE_DIRECTX;
    openParams.apiVersion = NVENCAPI_VERSION;
    if (state->api.nvEncOpenEncodeSessionEx(&openParams, &state->session) != NV_ENC_SUCCESS) {
        std::cerr << "NVENC could not open a Direct3D 11 encode session.\n";
        FreeLibrary(state->library);
        return false;
    }

    NV_ENC_PRESET_CONFIG preset{};
    preset.version = NV_ENC_PRESET_CONFIG_VER;
    preset.presetCfg.version = NV_ENC_CONFIG_VER;
    if (state->api.nvEncGetEncodePresetConfigEx(
            state->session, NV_ENC_CODEC_H264_GUID, NV_ENC_PRESET_P4_GUID,
            NV_ENC_TUNING_INFO_LOW_LATENCY, &preset) != NV_ENC_SUCCESS) {
        std::cerr << "NVENC could not load the low-latency H.264 preset.\n";
        state->api.nvEncDestroyEncoder(state->session);
        FreeLibrary(state->library);
        return false;
    }
    state->config = preset.presetCfg;
    state->config.profileGUID = NV_ENC_H264_PROFILE_BASELINE_GUID;
    state->config.gopLength = fps * 2;
    state->config.frameIntervalP = 1;
    state->config.rcParams.rateControlMode = NV_ENC_PARAMS_RC_CBR;
    state->config.rcParams.averageBitRate = bitrateKbps * 1000;
    state->config.rcParams.maxBitRate = bitrateKbps * 1000;
    state->config.rcParams.vbvBufferSize = bitrateKbps * 2000;
    state->config.rcParams.vbvInitialDelay = bitrateKbps * 1000;
    state->config.encodeCodecConfig.h264Config.idrPeriod = fps * 2;
    state->config.encodeCodecConfig.h264Config.repeatSPSPPS = 1;
    state->config.encodeCodecConfig.h264Config.disableSPSPPS = 0;

    NV_ENC_INITIALIZE_PARAMS init{};
    init.version = NV_ENC_INITIALIZE_PARAMS_VER;
    init.encodeGUID = NV_ENC_CODEC_H264_GUID;
    init.presetGUID = NV_ENC_PRESET_P4_GUID;
    init.tuningInfo = NV_ENC_TUNING_INFO_LOW_LATENCY;
    init.encodeWidth = width;
    init.encodeHeight = height;
    init.darWidth = width;
    init.darHeight = height;
    init.frameRateNum = fps;
    init.frameRateDen = 1;
    init.enablePTD = 1;
    init.encodeConfig = &state->config;
    if (state->api.nvEncInitializeEncoder(state->session, &init) != NV_ENC_SUCCESS) {
        std::cerr << "NVENC H.264 encoder initialization failed.\n";
        state->api.nvEncDestroyEncoder(state->session);
        FreeLibrary(state->library);
        return false;
    }

    NV_ENC_CREATE_BITSTREAM_BUFFER bitstream{};
    bitstream.version = NV_ENC_CREATE_BITSTREAM_BUFFER_VER;
    if (state->api.nvEncCreateBitstreamBuffer(state->session, &bitstream) != NV_ENC_SUCCESS) {
        std::cerr << "NVENC bitstream buffer allocation failed.\n";
        state->api.nvEncDestroyEncoder(state->session);
        FreeLibrary(state->library);
        return false;
    }
    state->bitstream = bitstream.bitstreamBuffer;
    impl_ = std::move(state);
    width_ = width;
    height_ = height;
    ready_ = true;
    std::cout << "NVENC hardware H.264 encoder initialized (" << width << "x"
              << height << " @ " << fps << " FPS, " << bitrateKbps << " Kbps).\n";
    return true;
#else
    (void)fps;
    (void)bitrateKbps;
    std::cerr << "NVENC SDK headers are unavailable. Set MIRRORX_NVENC_SDK_ROOT.\n";
    return false;
#endif
}

bool NvencEncoder::Encode(ID3D11Texture2D* texture, std::vector<std::uint8_t>& annexB) {
    annexB.clear();
#if defined(MIRRORX_ENABLE_NVENC)
    if (!ready_ || !impl_ || !texture) return false;
    auto& state = *impl_;
    if (state.registeredTexture != texture) {
        if (state.mapped) {
            state.api.nvEncUnmapInputResource(state.session, state.mapped);
            state.mapped = nullptr;
        }
        if (state.registered) {
            state.api.nvEncUnregisterResource(state.session, state.registered);
            state.registered = nullptr;
        }
        NV_ENC_REGISTER_RESOURCE resource{};
        resource.version = NV_ENC_REGISTER_RESOURCE_VER;
        resource.resourceType = NV_ENC_INPUT_RESOURCE_TYPE_DIRECTX;
        resource.resourceToRegister = texture;
        resource.width = width_;
        resource.height = height_;
        resource.bufferFormat = NV_ENC_BUFFER_FORMAT_NV12;
        resource.bufferUsage = NV_ENC_INPUT_IMAGE;
        if (state.api.nvEncRegisterResource(state.session, &resource) != NV_ENC_SUCCESS)
            return false;
        state.registered = resource.registeredResource;
        state.registeredTexture = texture;
    }

    NV_ENC_MAP_INPUT_RESOURCE map{};
    map.version = NV_ENC_MAP_INPUT_RESOURCE_VER;
    map.registeredResource = state.registered;
    if (state.api.nvEncMapInputResource(state.session, &map) != NV_ENC_SUCCESS)
        return false;
    state.mapped = map.mappedResource;

    NV_ENC_PIC_PARAMS picture{};
    picture.version = NV_ENC_PIC_PARAMS_VER;
    picture.inputBuffer = map.mappedResource;
    picture.bufferFmt = map.mappedBufferFmt;
    picture.inputWidth = width_;
    picture.inputHeight = height_;
    picture.outputBitstream = state.bitstream;
    picture.pictureStruct = NV_ENC_PIC_STRUCT_FRAME;
    picture.frameIdx = static_cast<std::uint32_t>(state.frameIndex++);
    const NVENCSTATUS encodeStatus = state.api.nvEncEncodePicture(state.session, &picture);

    bool success = false;
    if (encodeStatus == NV_ENC_SUCCESS) {
        NV_ENC_LOCK_BITSTREAM lock{};
        lock.version = NV_ENC_LOCK_BITSTREAM_VER;
        lock.outputBitstream = state.bitstream;
        lock.doNotWait = 0;
        if (state.api.nvEncLockBitstream(state.session, &lock) == NV_ENC_SUCCESS) {
            if (lock.bitstreamBufferPtr && lock.bitstreamSizeInBytes > 0) {
                const auto* bytes = static_cast<const std::uint8_t*>(lock.bitstreamBufferPtr);
                annexB.assign(bytes, bytes + lock.bitstreamSizeInBytes);
                success = true;
            }
            state.api.nvEncUnlockBitstream(state.session, state.bitstream);
        }
    } else if (encodeStatus != NV_ENC_ERR_NEED_MORE_INPUT) {
        std::cerr << "NVENC frame encoding failed (status " << encodeStatus << ").\n";
    }
    state.api.nvEncUnmapInputResource(state.session, state.mapped);
    state.mapped = nullptr;
    return success;
#else
    (void)texture;
    return false;
#endif
}

void NvencEncoder::Shutdown() {
#if defined(MIRRORX_ENABLE_NVENC)
    if (impl_) {
        auto& state = *impl_;
        if (state.session) {
            if (state.mapped) state.api.nvEncUnmapInputResource(state.session, state.mapped);
            if (state.registered) state.api.nvEncUnregisterResource(state.session, state.registered);
            if (state.bitstream) state.api.nvEncDestroyBitstreamBuffer(state.session, state.bitstream);
            state.api.nvEncDestroyEncoder(state.session);
        }
        if (state.library) FreeLibrary(state.library);
    }
#endif
    impl_.reset();
    ready_ = false;
    width_ = height_ = 0;
}
}
