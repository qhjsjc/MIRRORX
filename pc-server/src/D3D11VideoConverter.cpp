#include "D3D11VideoConverter.h"
namespace mirrorx {
bool D3D11VideoConverter::Initialize(ID3D11Device* device, unsigned int width, unsigned int height) {
 Shutdown();
 if (!device || !width || !height || (width & 1) || (height & 1)) return false;
 if (FAILED(device->QueryInterface(IID_PPV_ARGS(&videoDevice_)))) return false;
 Microsoft::WRL::ComPtr<ID3D11DeviceContext> context;
 device->GetImmediateContext(&context);
 if (FAILED(context.As(&videoContext_))) return false;
 D3D11_VIDEO_PROCESSOR_CONTENT_DESC desc{};
 desc.InputFrameFormat = D3D11_VIDEO_FRAME_FORMAT_PROGRESSIVE;
 desc.InputWidth = width; desc.InputHeight = height;
 desc.OutputFrameFormat = D3D11_VIDEO_FRAME_FORMAT_PROGRESSIVE;
 desc.OutputWidth = width; desc.OutputHeight = height;
 desc.Usage = D3D11_VIDEO_USAGE_PLAYBACK_NORMAL;
 if (FAILED(videoDevice_->CreateVideoProcessorEnumerator(&desc, &enumerator_))) return false;
 if (FAILED(videoDevice_->CreateVideoProcessor(enumerator_.Get(), 0, &processor_))) return false;
 D3D11_TEXTURE2D_DESC texture{};
 texture.Width = width; texture.Height = height; texture.MipLevels = 1; texture.ArraySize = 1;
 texture.Format = DXGI_FORMAT_NV12; texture.SampleDesc.Count = 1;
 texture.Usage = D3D11_USAGE_DEFAULT; texture.BindFlags = D3D11_BIND_RENDER_TARGET;
 if (FAILED(device->CreateTexture2D(&texture, nullptr, &nv12Texture_))) return false;
 width_ = width; height_ = height; return true;
}
bool D3D11VideoConverter::Convert(ID3D11Texture2D* bgra, ID3D11Texture2D** nv12Output) {
 if (!bgra || !nv12Output || !processor_ || !nv12Texture_) return false;
 D3D11_TEXTURE2D_DESC source{}; bgra->GetDesc(&source);
 if (source.Width != width_ || source.Height != height_ ||
     source.Format != DXGI_FORMAT_B8G8R8A8_UNORM) return false;
 D3D11_VIDEO_PROCESSOR_INPUT_VIEW_DESC inDesc{};
 inDesc.ViewDimension = D3D11_VPIV_DIMENSION_TEXTURE2D;
 Microsoft::WRL::ComPtr<ID3D11VideoProcessorInputView> inputView;
 if (FAILED(videoDevice_->CreateVideoProcessorInputView(bgra, enumerator_.Get(), &inDesc, &inputView))) return false;
 D3D11_VIDEO_PROCESSOR_OUTPUT_VIEW_DESC outDesc{};
 outDesc.ViewDimension = D3D11_VPOV_DIMENSION_TEXTURE2D;
 Microsoft::WRL::ComPtr<ID3D11VideoProcessorOutputView> outputView;
 if (FAILED(videoDevice_->CreateVideoProcessorOutputView(nv12Texture_.Get(), enumerator_.Get(), &outDesc, &outputView))) return false;
 D3D11_VIDEO_PROCESSOR_STREAM stream{};
 stream.Enable = TRUE; stream.pInputSurface = inputView.Get();
 if (FAILED(videoContext_->VideoProcessorBlt(processor_.Get(), outputView.Get(), 0, 1, &stream))) return false;
 *nv12Output = nv12Texture_.Get(); (*nv12Output)->AddRef(); return true;
}
void D3D11VideoConverter::Shutdown() {
 nv12Texture_.Reset(); processor_.Reset(); enumerator_.Reset();
 videoContext_.Reset(); videoDevice_.Reset(); width_ = height_ = 0;
}
}
