#include "cs15/sdl_frontend.hpp"
#include "cs15/game.hpp"
#include "cs15/renderer.hpp"

#include <iostream>

#ifdef CS15_USE_SDL2
#include <SDL2/SDL.h>
#endif

namespace cs15 {

int runSdlDesktop(const DesktopConfig& cfg) {
#ifndef CS15_USE_SDL2
    (void)cfg;
    std::cerr << "[SDL2] This binary was compiled without SDL2 support.\n"
              << "       Rebuild with `make sdl2` or `cmake -DENABLE_SDL2=ON ..` (requires libsdl2-dev),\n"
              << "       or run with `--web --port 8080` for the built-in zero-dependency live frontend!\n";
    return 1;
#else
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) != 0) {
        std::cerr << "[SDL2] Init failed: " << SDL_GetError() << "\n";
        return 1;
    }

    SDL_Window* win = SDL_CreateWindow("Counter-Strike 1.5 (C++17 Standalone)",
                                       SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                       cfg.width, cfg.height, SDL_WINDOW_RESIZABLE);
    SDL_Renderer* sdlRen = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    SDL_Texture* tex = SDL_CreateTexture(sdlRen, SDL_PIXELFORMAT_RGB24, SDL_TEXTUREACCESS_STREAMING,
                                         cfg.width, cfg.height);
    SDL_SetRelativeMouseMode(SDL_TRUE);

    Game game;
    game.console().setCVar("bot_quota", std::to_string(cfg.botQuota));
    if (!game.loadMap(cfg.mapName, cfg.gameDir)) {
        game.loadMap("de_dust2");
    }
    SoftwareRenderer renderer(cfg.width, cfg.height);

    bool running = true;
    uint64_t prevTicks = SDL_GetPerformanceCounter();
    const double freq = double(SDL_GetPerformanceFrequency());

    while (running) {
        InputState in;
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) running = false;
            else if (ev.type == SDL_MOUSEMOTION) {
                in.yawDelta += float(ev.motion.xrel) * 0.18f;
                in.pitchDelta += float(ev.motion.yrel) * 0.18f;
            } else if (ev.type == SDL_MOUSEBUTTONDOWN) {
                if (ev.button.button == SDL_BUTTON_LEFT) in.firePressed = true;
                if (ev.button.button == SDL_BUTTON_RIGHT) in.altFirePressed = true;
            } else if (ev.type == SDL_MOUSEWHEEL) {
                game.localCycleWeapon(ev.wheel.y > 0 ? -1 : 1);
            } else if (ev.type == SDL_KEYDOWN) {
                SDL_Keycode k = ev.key.keysym.sym;
                if (k == SDLK_ESCAPE) running = false;
                else if (k == SDLK_b) game.localToggleBuyMenu();
                else if (k == SDLK_m) game.localToggleTeamMenu();
                else if (k == SDLK_q) game.localToggleLastWeapon();
                else if (k == SDLK_n) game.localToggleNightVision();
                else if (k == SDLK_BACKQUOTE) game.ui().consoleOpen = !game.ui().consoleOpen;
                else if (k >= SDLK_0 && k <= SDLK_9) {
                    int num = int(k - SDLK_0);
                    if (game.ui().buyMenuOpen || game.ui().teamMenuOpen) game.localHandleMenuKey(num);
                    else if (num >= 1 && num <= 5) game.localSelectSlot(static_cast<WeaponSlot>(num));
                }
            }
        }

        const uint8_t* ks = SDL_GetKeyboardState(nullptr);
        in.forward  = ks[SDL_SCANCODE_W] != 0;
        in.backward = ks[SDL_SCANCODE_S] != 0;
        in.left     = ks[SDL_SCANCODE_A] != 0;
        in.right    = ks[SDL_SCANCODE_D] != 0;
        in.jump     = ks[SDL_SCANCODE_SPACE] != 0;
        in.crouch   = ks[SDL_SCANCODE_LCTRL] != 0 || ks[SDL_SCANCODE_C] != 0;
        in.walk     = ks[SDL_SCANCODE_LSHIFT] != 0;
        in.reload   = ks[SDL_SCANCODE_R] != 0;
        in.use      = ks[SDL_SCANCODE_E] != 0;
        in.drop     = ks[SDL_SCANCODE_G] != 0;
        game.ui().scoreboardOpen = ks[SDL_SCANCODE_TAB] != 0;

        uint32_t mb = SDL_GetMouseState(nullptr, nullptr);
        in.fire    = (mb & SDL_BUTTON(SDL_BUTTON_LEFT)) != 0;
        in.altFire = (mb & SDL_BUTTON(SDL_BUTTON_RIGHT)) != 0;

        uint64_t now = SDL_GetPerformanceCounter();
        float dt = float(double(now - prevTicks) / freq);
        prevTicks = now;

        game.update(dt, in);
        game.drainSoundEvents();
        renderer.render(game);

        SDL_UpdateTexture(tex, nullptr, renderer.rgbData(), renderer.width() * 3);
        SDL_RenderCopy(sdlRen, tex, nullptr, nullptr);
        SDL_RenderPresent(sdlRen);
    }

    SDL_DestroyTexture(tex);
    SDL_DestroyRenderer(sdlRen);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
#endif
}

} // namespace cs15
