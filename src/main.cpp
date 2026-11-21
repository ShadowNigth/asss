#include "cs15/bsp_loader.hpp"
#include "cs15/game.hpp"
#include "cs15/mdl_loader.hpp"
#include "cs15/network.hpp"
#include "cs15/pak_loader.hpp"
#include "cs15/renderer.hpp"
#include "cs15/sdl_frontend.hpp"
#include "cs15/wad_loader.hpp"
#include "cs15/web_server.hpp"

#include <chrono>
#include <csignal>
#include <cstdlib>
#include <iostream>
#include <string>
#include <thread>

namespace {

volatile bool gStopRequested = false;

void handleSignal(int) {
    gStopRequested = true;
}

void printUsage(const char* prog) {
    std::cout
        << "Counter-Strike 1.5 — Standalone C++17 Engine & Port (Ch0wW/counterstrike-betas cs15_retail)\n\n"
        << "Usage: " << prog << " [mode] [options]\n\n"
        << "Modes:\n"
        << "  --web                   Run built-in HTTP/WebSocket live browser server (default)\n"
        << "  --sdl                   Run native desktop window (requires SDL2 build)\n"
        << "  --dedicated             Run headless UDP dedicated server (port 27015)\n"
        << "  --terminal              Run ANSI 24-bit color preview in terminal\n"
        << "  --inspect-bsp <file>    Inspect a real GoldSrc CS 1.5 .bsp map file\n"
        << "  --inspect-wad <file>    Inspect a real GoldSrc CS 1.5 .wad texture archive\n"
        << "  --inspect-mdl <file>    Inspect a real GoldSrc CS 1.5 .mdl StudioMDL file\n"
        << "  --inspect-pak <file>    Inspect a GoldSrc .pak archive\n\n"
        << "Options:\n"
        << "  --port <N>              TCP/UDP port (default: 8080 for --web, 27015 for --dedicated)\n"
        << "  --map <name|file.bsp>   Map to load (built-in: de_dust2, cs_office, de_aztec, as_oilrig, or .bsp path)\n"
        << "  --gamedir <path>        Path to extracted cs15_retail/cstrike directory for .wad/.bsp assets\n"
        << "  --width <W>             Render width (default: 640)\n"
        << "  --height <H>            Render height (default: 360)\n"
        << "  --fps <N>               Target FPS for web streaming (default: 35)\n"
        << "  --bots <N>              Number of tactical AI bots (default: 9)\n"
        << "  --help                  Show this help message\n";
}

int inspectBsp(const std::string& path) {
    cs15::BspFile bsp;
    if (!bsp.load(path)) {
        std::cerr << "Failed to parse GoldSrc BSP v30: " << path << "\n";
        return 1;
    }
    std::cout << "=== GoldSrc BSP v" << bsp.version << ": " << path << " ===\n"
              << "  Entities:     " << bsp.entities.size() << "\n"
              << "  Planes:       " << bsp.planes.size() << "\n"
              << "  Textures:     " << bsp.textures.size() << "\n"
              << "  Vertices:     " << bsp.vertices.size() << "\n"
              << "  Nodes:        " << bsp.nodes.size() << "\n"
              << "  Leaves:       " << bsp.leaves.size() << "\n"
              << "  ClipNodes:    " << bsp.clipNodes.size() << "\n"
              << "  Faces:        " << bsp.faces.size() << "\n"
              << "  Models:       " << bsp.models.size() << "\n"
              << "  Lightmap raw: " << bsp.lighting.size() << " bytes\n"
              << "  Vis raw:      " << bsp.visibility.size() << " bytes\n";
    int ctSp = 0, tSp = 0, bombT = 0, host = 0;
    for (const auto& e : bsp.entities) {
        std::string c = e.get("classname");
        if (c == "info_player_start") ctSp++;
        else if (c == "info_player_deathmatch") tSp++;
        else if (c == "func_bomb_target" || c == "info_bomb_target") bombT++;
        else if (c == "hostage_entity") host++;
    }
    std::cout << "  CS Entities:  CT spawns=" << ctSp << ", T spawns=" << tSp
              << ", Bomb targets=" << bombT << ", Hostages=" << host << "\n";
    return 0;
}

int inspectWad(const std::string& path) {
    cs15::WadArchive wad;
    if (!wad.load(path)) {
        std::cerr << "Failed to parse GoldSrc WAD3: " << path << "\n";
        return 1;
    }
    std::cout << "=== GoldSrc WAD3: " << path << " ===\n"
              << "  Decoded MipTex textures: " << wad.textures().size() << "\n";
    int shown = 0;
    for (const auto& kv : wad.textures()) {
        if (shown++ < 12) {
            std::cout << "    - " << kv.first << " (" << kv.second.width << "x" << kv.second.height << ")\n";
        }
    }
    return 0;
}

int inspectMdl(const std::string& path) {
    cs15::MdlFile mdl;
    if (!mdl.load(path)) {
        std::cerr << "Failed to parse GoldSrc StudioMDL v10: " << path << "\n";
        return 1;
    }
    std::cout << "=== GoldSrc StudioMDL v" << mdl.version << ": " << path << " ===\n"
              << "  Internal name: " << mdl.name << "\n"
              << "  Bones:         " << mdl.bones.size() << "\n"
              << "  Hitboxes:      " << mdl.hitboxes.size() << "\n"
              << "  Sequences:     " << mdl.sequences.size() << "\n"
              << "  Textures:      " << mdl.textures.size() << "\n"
              << "  BodyParts:     " << mdl.bodyParts.size() << "\n";
    return 0;
}

int inspectPak(const std::string& path) {
    cs15::PakArchive pak;
    if (!pak.load(path)) {
        std::cerr << "Failed to parse GoldSrc PAK: " << path << "\n";
        return 1;
    }
    std::cout << "=== GoldSrc PAK: " << path << " ===\n"
              << "  Entries: " << pak.entries().size() << "\n";
    for (size_t i = 0; i < std::min<size_t>(15, pak.entries().size()); ++i) {
        std::cout << "    - " << pak.entries()[i].name << " (" << pak.entries()[i].size << " bytes)\n";
    }
    return 0;
}

} // namespace

int main(int argc, char** argv) {
    std::signal(SIGINT, handleSignal);
    std::signal(SIGTERM, handleSignal);

    std::string mode = "web";
    uint16_t port = 0;
    int width = 640;
    int height = 360;
    int fps = 35;
    int bots = 9;
    std::string mapName = "de_dust2";
    std::string gameDir;
    std::string inspectPath;

    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        auto nextArg = [&]() -> std::string {
            return (i + 1 < argc) ? std::string(argv[++i]) : std::string();
        };
        if (a == "--help" || a == "-h") { printUsage(argv[0]); return 0; }
        else if (a == "--web") mode = "web";
        else if (a == "--sdl") mode = "sdl";
        else if (a == "--dedicated") mode = "dedicated";
        else if (a == "--terminal") mode = "terminal";
        else if (a == "--inspect-bsp") { mode = "inspect-bsp"; inspectPath = nextArg(); }
        else if (a == "--inspect-wad") { mode = "inspect-wad"; inspectPath = nextArg(); }
        else if (a == "--inspect-mdl") { mode = "inspect-mdl"; inspectPath = nextArg(); }
        else if (a == "--inspect-pak") { mode = "inspect-pak"; inspectPath = nextArg(); }
        else if (a == "--port") port = uint16_t(std::atoi(nextArg().c_str()));
        else if (a == "--map") mapName = nextArg();
        else if (a == "--gamedir") gameDir = nextArg();
        else if (a == "--width") width = std::atoi(nextArg().c_str());
        else if (a == "--height") height = std::atoi(nextArg().c_str());
        else if (a == "--fps") fps = std::atoi(nextArg().c_str());
        else if (a == "--bots") bots = std::atoi(nextArg().c_str());
        else {
            std::cerr << "Unknown option: " << a << "\n";
            printUsage(argv[0]);
            return 1;
        }
    }

    if (mode == "inspect-bsp") return inspectBsp(inspectPath);
    if (mode == "inspect-wad") return inspectWad(inspectPath);
    if (mode == "inspect-mdl") return inspectMdl(inspectPath);
    if (mode == "inspect-pak") return inspectPak(inspectPath);

    if (mode == "dedicated") {
        cs15::NetServerConfig cfg;
        cfg.port = port ? port : 27015;
        cfg.mapName = mapName;
        cfg.gameDir = gameDir;
        cfg.botQuota = bots;
        return cs15::runDedicatedServer(cfg, &gStopRequested);
    }

    if (mode == "sdl") {
        cs15::DesktopConfig cfg;
        cfg.width = width;
        cfg.height = height;
        cfg.mapName = mapName;
        cfg.gameDir = gameDir;
        cfg.botQuota = bots;
        return cs15::runSdlDesktop(cfg);
    }

    if (mode == "terminal") {
        cs15::Game game;
        game.console().setCVar("bot_quota", std::to_string(bots));
        game.loadMap(mapName, gameDir);
        cs15::SoftwareRenderer ren(320, 180);
        std::cout << "\x1b[2J";
        for (int f = 0; f < 120 && !gStopRequested; ++f) {
            cs15::InputState in;
            in.yawDelta = 1.2f;
            game.update(0.05f, in);
            ren.render(game);
            std::cout << ren.toAnsiAscii(96, 30) << std::flush;
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        return 0;
    }

    // Default: --web
    cs15::WebServerConfig cfg;
    cfg.port = port ? port : 8080;
    cfg.width = width;
    cfg.height = height;
    cfg.targetFps = fps;
    cfg.initialMap = mapName;
    cfg.gameDir = gameDir;
    cfg.botQuota = bots;
    return cs15::runWebServer(cfg, &gStopRequested);
}
