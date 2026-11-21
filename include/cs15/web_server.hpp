#pragma once

#include "cs15/game.hpp"
#include "cs15/renderer.hpp"

#include <cstdint>
#include <string>

namespace cs15 {

struct WebServerConfig {
    uint16_t port = 8080;
    int width = 640;
    int height = 360;
    int jpegQuality = 78;
    int targetFps = 35;
    std::string initialMap = "de_dust2";
    std::string gameDir;
    int botQuota = 9;
};

// Runs the standalone C++17 game loop + software 3D renderer + embedded HTTP/WebSocket live server.
int runWebServer(const WebServerConfig& cfg, volatile bool* stopFlag = nullptr);

} // namespace cs15
