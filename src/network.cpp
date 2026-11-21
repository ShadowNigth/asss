#include "cs15/network.hpp"

#include <arpa/inet.h>
#include <chrono>
#include <cstring>
#include <fcntl.h>
#include <iostream>
#include <netinet/in.h>
#include <sys/socket.h>
#include <thread>
#include <unistd.h>

namespace cs15 {

std::vector<uint8_t> buildStateSnapshot(const Game& game) {
    std::vector<uint8_t> out;
    out.reserve(512);

    auto pushU32 = [&](uint32_t v) {
        for (int i = 0; i < 4; ++i) out.push_back(uint8_t((v >> (i * 8)) & 0xFF));
    };
    auto pushF32 = [&](float f) {
        uint32_t u = 0;
        std::memcpy(&u, &f, 4);
        pushU32(u);
    };

    // Magic "CS15"
    out.push_back('C'); out.push_back('S'); out.push_back('1'); out.push_back('5');
    out.push_back(uint8_t(game.roundPhase()));
    out.push_back(uint8_t(game.ctScore()));
    out.push_back(uint8_t(game.tScore()));
    out.push_back(uint8_t(game.players().size()));
    pushF32(game.roundTimer());

    for (const auto& p : game.players()) {
        out.push_back(uint8_t(p.id));
        out.push_back(uint8_t(p.team));
        out.push_back(uint8_t(p.alive ? 1 : 0));
        out.push_back(uint8_t(std::max(0, std::min(255, p.health))));
        pushF32(p.pos.x);
        pushF32(p.pos.y);
        pushF32(p.pos.z);
        pushF32(p.yaw);
    }
    return out;
}

int runDedicatedServer(const NetServerConfig& cfg, volatile bool* stopFlag) {
    Game game;
    game.console().setCVar("bot_quota", std::to_string(cfg.botQuota));
    if (!game.loadMap(cfg.mapName, cfg.gameDir)) {
        std::cerr << "[DEDICATED] Failed to load map: " << cfg.mapName << "\n";
        return 1;
    }
    // Make player 0 a bot on dedicated server so match runs autonomously
    game.players()[0].isHuman = false;
    game.players()[0].isBot = true;
    game.players()[0].name = "[POD]Alpha";

    int sock = ::socket(AF_INET, SOCK_DGRAM, 0);
    if (sock < 0) {
        std::cerr << "[DEDICATED] Failed to create UDP socket\n";
        return 1;
    }

    int reuse = 1;
    ::setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
    ::fcntl(sock, F_SETFL, O_NONBLOCK);

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(cfg.port);

    if (::bind(sock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        std::cerr << "[DEDICATED] Failed to bind UDP port " << cfg.port << "\n";
        ::close(sock);
        return 1;
    }

    std::cout << "[CS 1.5 Dedicated Server] Listening on 0.0.0.0:" << cfg.port
              << " | Map: " << game.map().name
              << " | Tickrate: " << cfg.tickRate << " Hz\n";

    const double dt = 1.0 / double(std::max(10, cfg.tickRate));
    auto nextTick = std::chrono::steady_clock::now();
    int tickCount = 0;

    while (!stopFlag || !(*stopFlag)) {
        // Handle incoming UDP queries / client packets
        uint8_t buf[1024];
        sockaddr_in peer{};
        socklen_t peerLen = sizeof(peer);
        ssize_t n = ::recvfrom(sock, buf, sizeof(buf), 0,
                               reinterpret_cast<sockaddr*>(&peer), &peerLen);
        while (n > 0) {
            // GoldSrc A2S_INFO query (\xFF\xFF\xFF\xFFTSource Engine Query\0) or "STATUS"
            if (n >= 5 && buf[0] == 0xFF && buf[1] == 0xFF && buf[2] == 0xFF && buf[3] == 0xFF && buf[4] == 'T') {
                std::string resp = std::string("\xFF\xFF\xFF\xFFI\x11") +
                                   "Counter-Strike 1.5 C++ Server" + '\0' +
                                   game.map().name + '\0' +
                                   "cstrike" + '\0' +
                                   "Counter-Strike 1.5" + '\0';
                ::sendto(sock, resp.data(), resp.size(), 0,
                         reinterpret_cast<sockaddr*>(&peer), peerLen);
            } else {
                auto snap = buildStateSnapshot(game);
                ::sendto(sock, snap.data(), snap.size(), 0,
                         reinterpret_cast<sockaddr*>(&peer), peerLen);
            }
            peerLen = sizeof(peer);
            n = ::recvfrom(sock, buf, sizeof(buf), 0,
                           reinterpret_cast<sockaddr*>(&peer), &peerLen);
        }

        InputState emptyIn;
        game.update(float(dt), emptyIn);
        tickCount++;

        if (tickCount % (cfg.tickRate * 10) == 0) {
            std::cout << "[CS15] Round " << game.roundNumber()
                      << " | CT " << game.ctScore() << " - " << game.tScore() << " T"
                      << " | Time: " << int(game.roundTimer()) << "s\n";
        }

        nextTick += std::chrono::microseconds(int64_t(dt * 1e6));
        std::this_thread::sleep_until(nextTick);
    }

    ::close(sock);
    return 0;
}

} // namespace cs15
