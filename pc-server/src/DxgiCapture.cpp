#include "DxgiCapture.h"
#include <d3d11.h>
#include <dxgi1_2.h>
#include <iostream>

namespace mirrorx {
void PrintAvailableDisplays() {
    Microsoft::WRL::ComPtr<IDXGIFactory1> factory;
    if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory)))) return;

    Microsoft::WRL::ComPtr<IDXGIAdapter1> selectedAdapter;
    for (UINT adapterIndex = 0;; ++adapterIndex) {
        Microsoft::WRL::ComPtr<IDXGIAdapter1> candidate;
        if (factory->EnumAdapters1(adapterIndex, &candidate) == DXGI_ERROR_NOT_FOUND) break;
        DXGI_ADAPTER_DESC1 desc{};
        if (FAILED(candidate->GetDesc1(&desc)) || desc.VendorId != 0x10DE) continue;
        Microsoft::WRL::ComPtr<IDXGIOutput> output;
        if (SUCCEEDED(candidate->EnumOutputs(0, &output))) {
            selectedAdapter = candidate;
            break;
        }
    }
    if (!selectedAdapter) {
        if (FAILED(factory->EnumAdapters1(0, &selectedAdapter))) return;
    }

    DXGI_ADAPTER_DESC1 adapterDesc{};
    selectedAdapter->GetDesc1(&adapterDesc);
    std::wcout << L"Available displays on " << adapterDesc.Description << L":\n";
    for (UINT outputIndex = 0;; ++outputIndex) {
        Microsoft::WRL::ComPtr<IDXGIOutput> output;
        if (selectedAdapter->EnumOutputs(outputIndex, &output) == DXGI_ERROR_NOT_FOUND) break;
        DXGI_OUTPUT_DESC desc{};
        if (FAILED(output->GetDesc(&desc))) continue;
        const auto width = desc.DesktopCoordinates.right - desc.DesktopCoordinates.left;
        const auto height = desc.DesktopCoordinates.bottom - desc.DesktopCoordinates.top;
        std::wcout << L"  [" << outputIndex << L"] " << desc.DeviceName
                   << L"  " << width << L"x" << height << L"\n";
    }
    std::wcout << L"Select the index in the Android app's Monitor index setting.\n";
}

DxgiCapture::~DxgiCapture() { Shutdown(); }

bool DxgiCapture::Initialize(unsigned int outputIndex) {
    Shutdown();
    outputIndex_ = outputIndex;
    D3D_FEATURE_LEVEL selected{};
    constexpr D3D_FEATURE_LEVEL levels[] = {
        D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0
    };
    const UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT | D3D11_CREATE_DEVICE_VIDEO_SUPPORT;

    // Prefer NVIDIA when the requested display is attached to it so the same
    // D3D11 device can be consumed by NVENC without a cross-adapter copy.
    Microsoft::WRL::ComPtr<IDXGIAdapter1> nvidiaAdapter;
    Microsoft::WRL::ComPtr<IDXGIFactory1> factory;
    if (SUCCEEDED(CreateDXGIFactory1(IID_PPV_ARGS(&factory)))) {
        for (UINT index = 0;; ++index) {
            Microsoft::WRL::ComPtr<IDXGIAdapter1> candidate;
            if (factory->EnumAdapters1(index, &candidate) == DXGI_ERROR_NOT_FOUND) break;
            DXGI_ADAPTER_DESC1 desc{};
            if (FAILED(candidate->GetDesc1(&desc)) || desc.VendorId != 0x10DE) continue;
            Microsoft::WRL::ComPtr<IDXGIOutput> requestedOutput;
            if (SUCCEEDED(candidate->EnumOutputs(outputIndex, &requestedOutput))) {
                nvidiaAdapter = candidate;
                break;
            }
        }
    }

    HRESULT hr = E_FAIL;
    const D3D_FEATURE_LEVEL fallback[] = {D3D_FEATURE_LEVEL_11_0};
    if (nvidiaAdapter) {
        hr = D3D11CreateDevice(nvidiaAdapter.Get(), D3D_DRIVER_TYPE_UNKNOWN, nullptr,
            flags, levels, ARRAYSIZE(levels), D3D11_SDK_VERSION,
            &device_, &selected, &context_);
        if (FAILED(hr)) {
            hr = D3D11CreateDevice(nvidiaAdapter.Get(), D3D_DRIVER_TYPE_UNKNOWN, nullptr,
                flags, fallback, ARRAYSIZE(fallback), D3D11_SDK_VERSION,
                &device_, &selected, &context_);
        }
    }
    if (FAILED(hr)) {
        hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr,
            flags, levels, ARRAYSIZE(levels), D3D11_SDK_VERSION,
            &device_, &selected, &context_);
    }
    if (FAILED(hr)) {
        hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr,
            flags, fallback, ARRAYSIZE(fallback), D3D11_SDK_VERSION,
            &device_, &selected, &context_);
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
