#include "Transport.h"
#include <cstring>

namespace mirrorx {
bool ReceiveExact(SOCKET socket, void* data, int bytes) {
    auto* cursor = static_cast<char*>(data);
    int received = 0;
    while (received < bytes) {
        const int count = recv(socket, cursor + received, bytes - received, 0);
        if (count <= 0) return false;
        received += count;
    }
    return true;
}

bool SendPacket(SOCKET socket, PacketType type, const std::vector<std::uint8_t>& payload) {
    if (payload.size() > kMaxPayload) return false;
    PacketHeader header{kMagic, static_cast<std::uint16_t>(type),
                        static_cast<std::uint32_t>(payload.size())};
    auto sendAll = [socket](const char* data, int size) {
        int sent = 0;
        while (sent < size) {
            const int count = send(socket, data + sent, size - sent, 0);
            if (count <= 0) return false;
            sent += count;
        }
        return true;
    };
    return sendAll(reinterpret_cast<const char*>(&header), sizeof(header)) &&
           (payload.empty() || sendAll(reinterpret_cast<const char*>(payload.data()),
                                       static_cast<int>(payload.size())));
}

bool ReceivePacket(SOCKET socket, PacketHeader& header, std::vector<std::uint8_t>& payload) {
    if (!ReceiveExact(socket, &header, sizeof(header))) return false;
    if (header.magic != kMagic || header.length > kMaxPayload) return false;
    payload.resize(header.length);
    return payload.empty() || ReceiveExact(socket, payload.data(), static_cast<int>(payload.size()));
}
}
