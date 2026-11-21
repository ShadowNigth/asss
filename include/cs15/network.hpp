#pragma once

#include "cs15/game.hpp"

#include <cstdint>
#include <string>

namespace cs15 {

struct NetServerConfig {
    uint16_t port = 27015;
    int tickRate = 60;
    std::string mapName = "de_dust2";
    std::string gameDir;
    int botQuota = 9;
};

// Runs a dedicated CS 1.5 UDP server (POSIX sockets, GoldSrc-style A2S_INFO + binary snapshot protocol)
int runDedicatedServer(const NetServerConfig& cfg, volatile bool* stopFlag = nullptr);

// Helper to serialize a compact snapshot packet of current game state
std::vector<uint8_t> buildStateSnapshot(const Game& game);

} // namespace cs15
