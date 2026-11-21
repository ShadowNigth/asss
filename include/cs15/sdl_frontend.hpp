#pragma once

#include <string>

namespace cs15 {

struct DesktopConfig {
    int width = 800;
    int height = 450;
    std::string mapName = "de_dust2";
    std::string gameDir;
    int botQuota = 9;
};

// Native desktop SDL2 frontend (requires compiling with -DCS15_USE_SDL2 and linking SDL2)
int runSdlDesktop(const DesktopConfig& cfg);

} // namespace cs15
