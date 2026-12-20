#pragma once
#include <cstdint>
#include <vector>

namespace mirrorx {
constexpr std::uint32_t kMagic = 0x5852494D;
constexpr std::uint32_t kMaxPayload = 16 * 1024 * 1024;
constexpr std::uint16_t kProtocolVersion = 2;
enum class PacketType : std::uint16_t { Hello = 1, Video = 2, Input = 3, Status = 4 };
#pragma pack(push, 1)
struct PacketHeader { std::uint32_t magic; std::uint16_t type; std::uint32_t length; };
struct HelloPayload { std::uint32_t pin; std::uint16_t version; std::uint16_t displayIndex; std::uint16_t fps; std::uint32_t bitrateKbps; };
struct VideoFrameHeader { std::uint32_t width; std::uint32_t height; std::uint64_t ptsUs; };
struct InputPacket { std::uint8_t kind; std::uint8_t action; float x; float y; std::int32_t code; };
#pragma pack(pop)

static_assert(sizeof(PacketHeader) == 10, "Packet header wire layout changed");
static_assert(sizeof(HelloPayload) == 14, "Hello payload wire layout changed");
static_assert(sizeof(VideoFrameHeader) == 16, "Video frame header wire layout changed");
static_assert(sizeof(InputPacket) == 14, "Input packet wire layout changed");
}
