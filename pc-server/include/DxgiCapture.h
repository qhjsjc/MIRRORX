#pragma once
#include <d3d11.h>
#include <dxgi1_2.h>
#include <wrl/client.h>

namespace mirrorx {
void PrintAvailableDisplays();

struct CapturedFrame {
    Microsoft::WRL::ComPtr<ID3D11Texture2D> texture;
    DXGI_OUTDUPL_FRAME_INFO info{};
    DXGI_OUTDUPL_DESC duplication{};
};
class DxgiCapture {
public:
    DxgiCapture() = default;
    ~DxgiCapture();
    DxgiCapture(const DxgiCapture&) = delete;
    DxgiCapture& operator=(const DxgiCapture&) = delete;
    bool Initialize(unsigned int outputIndex = 0);
    bool Acquire(CapturedFrame& frame, unsigned int timeoutMs = 16);
    void ReleaseFrame();
    void Shutdown();
    bool IsReady() const { return duplication_ != nullptr; }
    unsigned int OutputIndex() const { return outputIndex_; }
    int OutputLeft() const { return outputLeft_; }
    int OutputTop() const { return outputTop_; }
    unsigned int OutputWidth() const { return outputWidth_; }
    unsigned int OutputHeight() const { return outputHeight_; }
    ID3D11Device* Device() const { return device_.Get(); }
    ID3D11DeviceContext* Context() const { return context_.Get(); }
private:
    Microsoft::WRL::ComPtr<ID3D11Device> device_;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> context_;
    Microsoft::WRL::ComPtr<IDXGIOutputDuplication> duplication_;
    bool frameAcquired_ = false;
    unsigned int outputIndex_ = 0;
    int outputLeft_ = 0, outputTop_ = 0;
    unsigned int outputWidth_ = 0, outputHeight_ = 0;
};
}
