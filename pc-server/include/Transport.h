#pragma once
#include "Protocol.h"
#include <winsock2.h>
#include <vector>

namespace mirrorx {
bool ReceiveExact(SOCKET socket, void* data, int bytes);
bool SendPacket(SOCKET socket, PacketType type, const std::vector<std::uint8_t>& payload);
bool ReceivePacket(SOCKET socket, PacketHeader& header, std::vector<std::uint8_t>& payload);
}
