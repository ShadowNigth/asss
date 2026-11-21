#pragma once

#include "cs15/math.hpp"

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace cs15 {

struct Texture2D {
    std::string name;
    int width = 0;
    int height = 0;
    std::vector<ColorRGBA> pixels; // RGBA8888

    ColorRGBA sample(float u, float v) const {
        if (width <= 0 || height <= 0 || pixels.empty()) return {180, 180, 180, 255};
        float fu = u - std::floor(u);
        float fv = v - std::floor(v);
        int tx = int(fu * width) % width;
        int ty = int(fv * height) % height;
        if (tx < 0) tx += width;
        if (ty < 0) ty += height;
        return pixels[size_t(ty) * size_t(width) + size_t(tx)];
    }
};

// GoldSrc WAD3 loader (.wad)
class WadArchive {
public:
    bool load(const std::string& path);
    bool loadFromMemory(const uint8_t* data, size_t size);

    const Texture2D* findTexture(const std::string& name) const;
    const std::unordered_map<std::string, Texture2D>& textures() const { return textures_; }

    // Helper also used by BSP LUMP_TEXTURES to decode an embedded GoldSrc miptex
    static bool decodeMipTex(const uint8_t* data, size_t maxBytes, Texture2D& outTex);

private:
    std::unordered_map<std::string, Texture2D> textures_;
};

} // namespace cs15
