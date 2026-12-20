#pragma once
#include "D3D11VideoConverter.h"
#include "DxgiCapture.h"
#include "NvencEncoder.h"
#include "Transport.h"
namespace mirrorx {
bool StreamCapturedFrames(SOCKET client, DxgiCapture& capture,
                          D3D11VideoConverter& converter,
                          NvencEncoder& encoder, unsigned int maxFrames = 0,
                          unsigned int targetFps = 60,
                          unsigned int bitrateKbps = 12000);
}
