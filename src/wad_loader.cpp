#include "cs15/wad_loader.hpp"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <fstream>

namespace cs15 {

static std::string lowerStr(std::string s) {
    for (char& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

bool WadArchive::decodeMipTex(const uint8_t* data, size_t maxBytes, Texture2D& outTex) {
    if (!data || maxBytes < 40) return false;

    char nameBuf[17]{};
    std::memcpy(nameBuf, data, 16);
    nameBuf[16] = '\0';

    uint32_t width = 0, height = 0;
    uint32_t offsets[4]{};
    std::memcpy(&width, data + 16, 4);
    std::memcpy(&height, data + 20, 4);
    std::memcpy(offsets, data + 24, 16);

    if (width == 0 || height == 0 || width > 2048 || height > 2048) return false;
    if (offsets[0] == 0) return false; // external WAD reference, no embedded pixels

    size_t mip0Size = size_t(width) * size_t(height);
    size_t mip1Size = size_t(width / 2) * size_t(height / 2);
    size_t mip2Size = size_t(width / 4) * size_t(height / 4);
    size_t mip3Size = size_t(width / 8) * size_t(height / 8);

    size_t palOffset = size_t(offsets[3]) + mip3Size;
    if (offsets[3] == 0) {
        palOffset = size_t(offsets[0]) + mip0Size + mip1Size + mip2Size + mip3Size;
    }

    if (size_t(offsets[0]) + mip0Size > maxBytes) return false;
    if (palOffset + 2 > maxBytes) return false;

    uint16_t colorCount = 0;
    std::memcpy(&colorCount, data + palOffset, 2);
    if (colorCount == 0 || colorCount > 256) colorCount = 256;

    size_t palDataOff = palOffset + 2;
    if (palDataOff + size_t(colorCount) * 3 > maxBytes) return false;

    const uint8_t* indices = data + offsets[0];
    const uint8_t* palette = data + palDataOff;
    bool alphaTest = (nameBuf[0] == '{');

    outTex.name = lowerStr(std::string(nameBuf));
    outTex.width = int(width);
    outTex.height = int(height);
    outTex.pixels.resize(mip0Size);

    for (size_t i = 0; i < mip0Size; ++i) {
        uint8_t idx = indices[i];
        if (alphaTest && idx == 255) {
            outTex.pixels[i] = {0, 0, 0, 0};
        } else {
            size_t p = size_t(idx < colorCount ? idx : 0) * 3;
            outTex.pixels[i] = {palette[p], palette[p + 1], palette[p + 2], 255};
        }
    }
    return true;
}

bool WadArchive::load(const std::string& path) {
    std::ifstream f(path, std::ios::binary | std::ios::ate);
    if (!f.is_open()) return false;
    auto sz = f.tellg();
    if (sz < 12) return false;
    f.seekg(0, std::ios::beg);
    std::vector<uint8_t> buf(static_cast<size_t>(sz));
    f.read(reinterpret_cast<char*>(buf.data()), sz);
    if (!f) return false;
    return loadFromMemory(buf.data(), buf.size());
}

bool WadArchive::loadFromMemory(const uint8_t* data, size_t size) {
    textures_.clear();
    if (!data || size < 12) return false;

    if (std::memcmp(data, "WAD3", 4) != 0 && std::memcmp(data, "WAD2", 4) != 0) {
        return false;
    }

    uint32_t numLumps = 0, dirOffset = 0;
    std::memcpy(&numLumps, data + 4, 4);
    std::memcpy(&dirOffset, data + 8, 4);

    if (numLumps > 65536) return false;
    if (size_t(dirOffset) + size_t(numLumps) * 32 > size) return false;

    for (uint32_t i = 0; i < numLumps; ++i) {
        const uint8_t* entry = data + dirOffset + size_t(i) * 32;
        uint32_t filePos = 0, diskSize = 0, uncompressedSize = 0;
        uint8_t type = entry[12];
        uint8_t compression = entry[13];
        std::memcpy(&filePos, entry + 0, 4);
        std::memcpy(&diskSize, entry + 4, 4);
        std::memcpy(&uncompressedSize, entry + 8, 4);

        char nameBuf[17]{};
        std::memcpy(nameBuf, entry + 16, 16);
        nameBuf[16] = '\0';

        // 0x43 ('C') = GoldSrc miptex texture
        if (type == 0x43 && compression == 0 && size_t(filePos) + size_t(diskSize) <= size) {
            Texture2D tex;
            if (decodeMipTex(data + filePos, diskSize, tex)) {
                std::string key = lowerStr(std::string(nameBuf));
                if (!key.empty()) tex.name = key;
                textures_[tex.name] = std::move(tex);
            }
        }
    }
    return true;
}

const Texture2D* WadArchive::findTexture(const std::string& name) const {
    auto it = textures_.find(lowerStr(name));
    return it == textures_.end() ? nullptr : &it->second;
}

} // namespace cs15
