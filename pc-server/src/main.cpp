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
#include <ws2tcpip.h>
#include <mstcpip.h>
#include <iostream>
#include <string>
#include <cstring>
#include <random>
#include <cstdlib>
#pragma comment(lib, "Ws2_32.lib")

int main(int argc, char* argv[]) {
    unsigned int displayIndex = 0;
    unsigned int targetFps = 60;
    unsigned int bitrateKbps = 12000;
    std::uint32_t requestedPin = 0;\n    bool loopbackOnly = false;
    for (int i = 1; i < argc; ++i) {
        const std::string option(argv[i]);
        try {
            if (option.rfind("--display=", 0) == 0)
                displayIndex = static_cast<unsigned int>(std::stoul(option.substr(10)));
            else if (option.rfind("--fps=", 0) == 0)
                targetFps = static_cast<unsigned int>(std::stoul(option.substr(6)));
            else if (option.rfind("--bitrate=", 0) == 0)
                bitrateKbps = static_cast<unsigned int>(std::stoul(option.substr(10)));
            else if (option.rfind("--pin=", 0) == 0)
                requestedPin = static_cast<std::uint32_t>(std::stoul(option.substr(6)));
            else if (option == "--loopback")
                loopbackOnly = true;
            else if (option == "--help") {
                std::cout << "MIRRORX options: --display=N --fps=15|30|60 --bitrate=1000..50000 --pin=N --loopback\n";
                return 0;
            }
        } catch (...) {
            std::cerr << "Invalid option value: " << option << "\n";
            return 2;
        }
    }
    if (targetFps != 15 && targetFps != 30 && targetFps != 60) {
        std::cerr << "FPS must be 15, 30, or 60.\n";
        return 2;
    }
    if (bitrateKbps < 1000 || bitrateKbps > 50000 || displayIndex > 15 ||
        (requestedPin != 0 && (requestedPin < 100000 || requestedPin > 99999999))) {
        std::cerr << "Bitrate must be 1000..50000 Kbps and display index 0..15.\n";
        return 2;
    }
    WSADATA data{};
    if (WSAStartup(MAKEWORD(2, 2), &data) != 0) {
        std::cerr << "Winsock initialization failed.\n"; return 1;
    }
    SOCKET listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listener == INVALID_SOCKET) { WSACleanup(); return 1; }

    std::random_device random;
    std::uniform_int_distribution<std::uint32_t> pinRange(100000, 999999);
    const std::uint32_t pairingPin = requestedPin != 0 ? requestedPin : pinRange(random);

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(loopbackOnly ? INADDR_LOOPBACK : INADDR_ANY);
    address.sin_port = htons(47990);
    if (bind(listener, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == SOCKET_ERROR ||
        listen(listener, 4) == SOCKET_ERROR) {
        std::cerr << "Could not bind TCP port 47990.\n";
        closesocket(listener); WSACleanup(); return 1;
    }
    std::cout << "MIRRORX server listening on TCP 47990.\n"
              << "Temporary pairing PIN: " << pairingPin << "\n"
              << "Default capture display: " << displayIndex << ", target: " << targetFps
              << " FPS, " << bitrateKbps << " Kbps\n"
              << "Waiting for Android client…\n";
    mirrorx::PrintAvailableDisplays();

    SOCKET client = INVALID_SOCKET;
    while ((client = accept(listener, nullptr, nullptr)) != INVALID_SOCKET) {
        const BOOL noDelay = TRUE;
        const BOOL keepAlive = TRUE;
        setsockopt(client, IPPROTO_TCP, TCP_NODELAY,
            reinterpret_cast<const char*>(&noDelay), sizeof(noDelay));
        setsockopt(client, SOL_SOCKET, SO_KEEPALIVE,
            reinterpret_cast<const char*>(&keepAlive), sizeof(keepAlive));
        tcp_keepalive keepaliveSettings{1, 10000, 3000};
        DWORD keepaliveBytes = 0;
        WSAIoctl(client, SIO_KEEPALIVE_VALS, &keepaliveSettings,
            sizeof(keepaliveSettings), nullptr, 0, &keepaliveBytes, nullptr, nullptr);
        mirrorx::PacketHeader header{};
        std::vector<std::uint8_t> payload;
        const bool received = mirrorx::ReceivePacket(client, header, payload);
        bool paired = false;
        unsigned int sessionDisplayIndex = displayIndex;
        unsigned int sessionFps = targetFps;
        unsigned int sessionBitrateKbps = bitrateKbps;
        if (received && header.type == static_cast<std::uint16_t>(mirrorx::PacketType::Hello) &&
            payload.size() == sizeof(mirrorx::HelloPayload)) {
            mirrorx::HelloPayload hello{};
            std::memcpy(&hello, payload.data(), sizeof(hello));
            const bool settingsValid = hello.displayIndex <= 15 &&
                (hello.fps == 15 || hello.fps == 30 || hello.fps == 60) &&
                hello.bitrateKbps >= 1000 && hello.bitrateKbps <= 50000;
            const std::string reply =
                hello.version != mirrorx::kProtocolVersion ? "PROTOCOL_VERSION_MISMATCH" :
                hello.pin != pairingPin ? "PAIRING_REJECTED" :
                !settingsValid ? "INVALID_STREAM_SETTINGS" : "PAIRING_ACCEPTED";
            paired = reply == "PAIRING_ACCEPTED";
            if (paired) {
                sessionDisplayIndex = hello.displayIndex;
                sessionFps = hello.fps;
                sessionBitrateKbps = hello.bitrateKbps;
            }
            std::vector<std::uint8_t> bytes(reply.begin(), reply.end());
            mirrorx::SendPacket(client, mirrorx::PacketType::Status, bytes);
        }

        if (paired) {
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
                inputRunning.store(false);
            });

            bool videoStarted = false;
            mirrorx::DxgiCapture capture;
            if (!capture.Initialize(sessionDisplayIndex)) {
                std::cerr << "DXGI Desktop Duplication initialization failed. Input-only session remains available.\n";
            } else {
                mirrorx::SetRemoteInputBounds(capture.OutputLeft(), capture.OutputTop(),
                    capture.OutputWidth(), capture.OutputHeight());
                mirrorx::CapturedFrame firstFrame;
                if (!capture.Acquire(firstFrame, 1000)) {
                    std::cerr << "No desktop frame available from DXGI. Input-only session remains available.\n";
                } else {
                    const auto width = firstFrame.duplication.ModeDesc.Width;
                    const auto height = firstFrame.duplication.ModeDesc.Height;
                    capture.ReleaseFrame();
                    mirrorx::D3D11VideoConverter converter;
                    mirrorx::NvencEncoder encoder;
                    if (!converter.Initialize(capture.Device(), width, height)) {
                        std::cerr << "D3D11 BGRA-to-NV12 conversion initialization failed.\n";
                    } else if (!encoder.Initialize(capture.Device(), width, height, sessionFps, sessionBitrateKbps)) {
                        std::cerr << "NVENC is not ready. Input-only session remains available.\n";
                    } else {
                        videoStarted = true;
                        mirrorx::StreamCapturedFrames(client, capture, converter, encoder, 0, sessionFps, sessionBitrateKbps);
                    }
                }
            }
            if (!videoStarted && inputRunning.load()) {
                const std::string notice = "VIDEO_UNAVAILABLE_INPUT_ONLY";
                std::vector<std::uint8_t> bytes(notice.begin(), notice.end());
                mirrorx::SendPacket(client, mirrorx::PacketType::Status, bytes);
                // Keep the input channel alive until the Android client disconnects.
                inputThread.join();
            } else {
                inputRunning.store(false);
                shutdown(client, SD_RECEIVE);
                if (inputThread.joinable()) inputThread.join();
            }
        }
        closesocket(client);
        std::cout << "Client disconnected. Waiting for another connection…\n";
    }
    closesocket(listener);
    WSACleanup();
    return 0;
}
