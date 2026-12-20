#include "Protocol.h"
#include "Transport.h"
#include "DxgiCapture.h"
#include "D3D11VideoConverter.h"
#include "NvencEncoder.h"
#include "FramePipeline.h"
#include "InputController.h"
#include <atomic>
#include <thread>
#include <winsock2.h>
#include <iostream>
#include <string>
#include <cstring>
#include <random>
#pragma comment(lib, "Ws2_32.lib")

int main() {
    WSADATA data{};
    if (WSAStartup(MAKEWORD(2, 2), &data) != 0) {
        std::cerr << "Winsock initialization failed.\n"; return 1;
    }
    SOCKET listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listener == INVALID_SOCKET) { WSACleanup(); return 1; }

    std::random_device random;
    std::uniform_int_distribution<std::uint32_t> pinRange(100000, 999999);
    const std::uint32_t pairingPin = pinRange(random);

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    address.sin_port = htons(47990);
    if (bind(listener, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == SOCKET_ERROR ||
        listen(listener, 4) == SOCKET_ERROR) {
        std::cerr << "Could not bind TCP port 47990.\n";
        closesocket(listener); WSACleanup(); return 1;
    }
    std::cout << "MIRRORX server listening on TCP 47990.\n"
              << "Temporary pairing PIN: " << pairingPin << "\n"
              << "Waiting for Android client…\n";

    SOCKET client = INVALID_SOCKET;
    while ((client = accept(listener, nullptr, nullptr)) != INVALID_SOCKET) {
        mirrorx::PacketHeader header{};
        std::vector<std::uint8_t> payload;
        const bool received = mirrorx::ReceivePacket(client, header, payload);
        bool paired = false;
        if (received && header.type == static_cast<std::uint16_t>(mirrorx::PacketType::Hello) &&
            payload.size() == sizeof(mirrorx::HelloPayload)) {
            mirrorx::HelloPayload hello{};
            std::memcpy(&hello, payload.data(), sizeof(hello));
            const std::string reply =
                hello.version != mirrorx::kProtocolVersion ? "PROTOCOL_VERSION_MISMATCH" :
                hello.pin != pairingPin ? "PAIRING_REJECTED" : "PAIRING_ACCEPTED";
            paired = reply == "PAIRING_ACCEPTED";
            std::vector<std::uint8_t> bytes(reply.begin(), reply.end());
            mirrorx::SendPacket(client, mirrorx::PacketType::Status, bytes);
        }

        if (paired) {
            mirrorx::DxgiCapture capture;
            if (!capture.Initialize()) {
                std::cerr << "DXGI Desktop Duplication initialization failed.\n";
            } else {
                mirrorx::CapturedFrame firstFrame;
                if (!capture.Acquire(firstFrame, 1000)) {
                    std::cerr << "No desktop frame available from DXGI.\n";
                } else {
                    const auto width = firstFrame.duplication.ModeDesc.Width;
                    const auto height = firstFrame.duplication.ModeDesc.Height;
                    capture.ReleaseFrame();
                    mirrorx::D3D11VideoConverter converter;
                    mirrorx::NvencEncoder encoder;
                    if (!converter.Initialize(capture.Device(), width, height)) {
                        std::cerr << "D3D11 BGRA-to-NV12 conversion initialization failed.\n";
                    } else if (!encoder.Initialize(capture.Device(), width, height, 60, 12000)) {
                        std::cerr << "NVENC is not ready. Install/configure the NVIDIA Video Codec SDK and complete the adapter.\n";
                    } else {
                        std::atomic<bool> inputRunning{true};
                        std::thread inputThread([&]() {
                            while (inputRunning.load()) {
                                mirrorx::PacketHeader inputHeader{};
                                std::vector<std::uint8_t> inputBytes;
                                if (!mirrorx::ReceivePacket(client, inputHeader, inputBytes)) break;
                                if (inputHeader.type == static_cast<std::uint16_t>(mirrorx::PacketType::Input) &&
                                    inputBytes.size() == sizeof(mirrorx::InputPacket)) {
                                    mirrorx::InputPacket input{};
                                    std::memcpy(&input, inputBytes.data(), sizeof(input));
                                    mirrorx::ApplyRemoteInput(input);
                                }
                            }
                        });
                        mirrorx::StreamCapturedFrames(client, capture, converter, encoder);
                        inputRunning.store(false);
                        shutdown(client, SD_RECEIVE);
                        if (inputThread.joinable()) inputThread.join();
                    }
                }
            }
        }
        closesocket(client);
        std::cout << "Client disconnected. Waiting for another connection…\n";
    }
    closesocket(listener);
    WSACleanup();
    return 0;
}
