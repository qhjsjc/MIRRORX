#include "DxgiCapture.h"
#include <d3d11.h>
#include <dxgi1_2.h>

namespace mirrorx {
DxgiCapture::~DxgiCapture() { Shutdown(); }

bool DxgiCapture::Initialize(unsigned int outputIndex) {
    Shutdown();
    outputIndex_ = outputIndex;
    D3D_FEATURE_LEVEL selected{};
    constexpr D3D_FEATURE_LEVEL levels[] = {
        D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0
    };
    HRESULT hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr,
        D3D11_CREATE_DEVICE_BGRA_SUPPORT, levels, ARRAYSIZE(levels),
        D3D11_SDK_VERSION, &device_, &selected, &context_);
    if (FAILED(hr)) {
        const D3D_FEATURE_LEVEL fallback[] = {D3D_FEATURE_LEVEL_11_0};
        hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr,
            D3D11_CREATE_DEVICE_BGRA_SUPPORT, fallback, ARRAYSIZE(fallback),
            D3D11_SDK_VERSION, &device_, &selected, &context_);
    }
    if (FAILED(hr)) return false;

    Microsoft::WRL::ComPtr<IDXGIDevice> dxgiDevice;
    if (FAILED(device_.As(&dxgiDevice))) return false;
    Microsoft::WRL::ComPtr<IDXGIAdapter> adapter;
    if (FAILED(dxgiDevice->GetAdapter(&adapter))) return false;
    Microsoft::WRL::ComPtr<IDXGIOutput> output;
    if (FAILED(adapter->EnumOutputs(outputIndex, &output))) return false;
    DXGI_OUTPUT_DESC outputDesc{};
    if (FAILED(output->GetDesc(&outputDesc))) return false;
    outputLeft_ = outputDesc.DesktopCoordinates.left;
    outputTop_ = outputDesc.DesktopCoordinates.top;
    outputWidth_ = static_cast<unsigned int>(outputDesc.DesktopCoordinates.right - outputDesc.DesktopCoordinates.left);
    outputHeight_ = static_cast<unsigned int>(outputDesc.DesktopCoordinates.bottom - outputDesc.DesktopCoordinates.top);
    Microsoft::WRL::ComPtr<IDXGIOutput1> output1;
    if (FAILED(output.As(&output1))) return false;
    hr = output1->DuplicateOutput(device_.Get(), &duplication_);
    if (FAILED(hr)) {
        duplication_.Reset();
        return false;
    }
    return true;
}

bool DxgiCapture::Acquire(CapturedFrame& frame, unsigned int timeoutMs) {
    if (!duplication_ || frameAcquired_) return false;
    Microsoft::WRL::ComPtr<IDXGIResource> resource;
    const HRESULT hr = duplication_->AcquireNextFrame(timeoutMs, &frame.info, &resource);
    if (hr == DXGI_ERROR_WAIT_TIMEOUT) return false;
    if (hr == DXGI_ERROR_ACCESS_LOST || hr == DXGI_ERROR_DEVICE_REMOVED ||
        hr == DXGI_ERROR_DEVICE_RESET) {
        duplication_.Reset();
        return false;
    }
    if (FAILED(hr)) return false;
    frameAcquired_ = true;
    if (FAILED(resource.As(&frame.texture))) { ReleaseFrame(); return false; }
    duplication_->GetDesc(&frame.duplication);
    return true;
}

void DxgiCapture::ReleaseFrame() {
    if (duplication_ && frameAcquired_) duplication_->ReleaseFrame();
    frameAcquired_ = false;
}

void DxgiCapture::Shutdown() {
    ReleaseFrame();
    duplication_.Reset();
    context_.Reset();
    device_.Reset();
    outputLeft_ = outputTop_ = 0;
    outputWidth_ = outputHeight_ = 0;
}
}
