#pragma once
#include "Protocol.h"
namespace mirrorx {
// InputPacket kinds: 0=pointer move, 1=mouse button, 2=wheel, 3=virtual key, 4=Unicode UTF-16 unit.
// Coordinates are normalized to [0,1].
bool ApplyRemoteInput(const InputPacket& packet);
void SetRemoteInputBounds(int left, int top, unsigned int width, unsigned int height);
}
