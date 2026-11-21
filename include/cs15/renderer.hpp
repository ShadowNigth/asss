#pragma once

#include "cs15/game.hpp"
#include "cs15/math.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace cs15 {

class SoftwareRenderer {
public:
    SoftwareRenderer(int width = 640, int height = 360);

    void resize(int width, int height);
    void render(const Game& game);

    // Optional ANSI terminal preview string
    std::string toAnsiAscii(int cols = 80, int rows = 28) const;

    int width() const { return width_; }
    int height() const { return height_; }
    const uint8_t* rgbData() const { return rgb_.data(); }
    const std::vector<uint8_t>& rgbBuffer() const { return rgb_; }

private:
    struct CamVert {
        Vec3 cam; // x=right, y=up, z=depth
        Vec2 uv;
    };

    struct ScreenVert {
        float x = 0, y = 0, invZ = 0, uOverZ = 0, vOverZ = 0;
    };

    void clearSky(const WorldMap& map, float pitchDeg);
    void drawWorld(const Game& game);
    void drawPlayersAndEntities(const Game& game);
    void drawViewmodel(const Game& game);
    void drawPostFX(const Game& game);
    void drawHUD(const Game& game);

    void drawRadar(const Game& game);
    void drawBuyMenu(const Game& game);
    void drawTeamMenu(const Game& game);
    void drawScoreboard(const Game& game);
    void drawConsole(const Game& game);

    // 3D raster primitives
    void drawTriangleWorld(const Vec3& p0, const Vec3& p1, const Vec3& p2,
                           const Vec2& uv0, const Vec2& uv1, const Vec2& uv2,
                           const Texture2D* tex, float shade, ColorRGBA tint);
    void drawSolidTriangleWorld(const Vec3& p0, const Vec3& p1, const Vec3& p2,
                                ColorRGBA color);
    void rasterizeTexturedTri(const ScreenVert& a, const ScreenVert& b, const ScreenVert& c,
                              const Texture2D* tex, float shade, ColorRGBA tint);
    void rasterizeSolidTri(const ScreenVert& a, const ScreenVert& b, const ScreenVert& c,
                           ColorRGBA color);
    void drawOrientedBox(const Vec3& center, const Vec3& halfSize,
                         const Vec3& axisX, const Vec3& axisY, const Vec3& axisZ,
                         ColorRGBA baseColor, bool isViewmodel = false);
    void drawStudioModel(const MdlFile& mdl, int seqIndex, float frame,
                         const Vec3& origin, const Vec3& axisFwd, const Vec3& axisLeft, const Vec3& axisUp,
                         bool isViewmodel, int bodyMask = 1,
                         const MdlFile* parentMdl = nullptr,
                         const std::vector<Mat3x4>* parentBones = nullptr,
                         std::vector<Mat3x4>* outBones = nullptr);
    void drawLine3D(const Vec3& a, const Vec3& b, ColorRGBA col);
    void drawBillboard(const Vec3& worldPos, float worldRadius, ColorRGBA col, float alpha);

    // 2D HUD primitives
    void putPixelBlend(int x, int y, ColorRGBA col, float alpha);
    void fillRect(int x, int y, int w, int h, ColorRGBA col, float alpha = 1.0f);
    void strokeRect(int x, int y, int w, int h, ColorRGBA col, float alpha = 1.0f);
    void drawLine2D(int x0, int y0, int x1, int y1, ColorRGBA col, float alpha = 1.0f);
    void drawCircle(int cx, int cy, int r, ColorRGBA col, float alpha, bool filled);
    void drawChar(int x, int y, char c, ColorRGBA col, int scale = 1);
    void drawText(int x, int y, const std::string& text, ColorRGBA col, int scale = 1);
    void drawTextShadow(int x, int y, const std::string& text, ColorRGBA col, int scale = 1);

    int width_ = 640;
    int height_ = 360;
    std::vector<uint8_t> rgb_;
    std::vector<float> zbuf_;

    // Frame camera state
    Vec3 camPos_{0, 0, 0};
    CameraBasis camBasis_{};
    float focal_ = 320.0f;
    float halfW_ = 320.0f;
    float halfH_ = 180.0f;
    ColorRGBA fogColor_{200, 185, 150, 255};
    Vec3 sunDir_{0.55f, 0.32f, 0.77f};
};

} // namespace cs15
