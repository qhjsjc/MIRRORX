#pragma once
#include <d3d11.h>
#include <d3d11_1.h>
#include <wrl/client.h>
namespace mirrorx {
class D3D11VideoConverter {
public:
 bool Initialize(ID3D11Device* device, unsigned int width, unsigned int height);
 bool Convert(ID3D11Texture2D* bgra, ID3D11Texture2D** nv12Output);
 void Shutdown();
private:
 Microsoft::WRL::ComPtr<ID3D11VideoDevice> videoDevice_;
 Microsoft::WRL::ComPtr<ID3D11VideoContext> videoContext_;
 Microsoft::WRL::ComPtr<ID3D11VideoProcessorEnumerator> enumerator_;
 Microsoft::WRL::ComPtr<ID3D11VideoProcessor> processor_;
 Microsoft::WRL::ComPtr<ID3D11Texture2D> nv12Texture_;
 unsigned int width_ = 0, height_ = 0;
};
}
