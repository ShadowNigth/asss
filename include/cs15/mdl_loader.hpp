#pragma once

#include "cs15/math.hpp"
#include "cs15/wad_loader.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace cs15 {

// GoldSrc StudioMDL v10 (.mdl) binary parser
constexpr int32_t STUDIOMDL_VERSION = 10;

struct MdlBone {
    std::string name;
    int32_t parent = -1;
    int32_t flags = 0;
    float value[6]{};
};

struct MdlHitbox {
    int32_t bone = 0;
    int32_t group = 0; // 1=head, 2=chest, 3=stomach, 4=leftarm, 5=rightarm, 6=leftleg, 7=rightleg
    Vec3 bbMin;
    Vec3 bbMax;
};

struct MdlSequence {
    std::string label;
    float fps = 30.0f;
    int32_t flags = 0;
    int32_t activity = 0;
    int32_t numFrames = 0;
};

struct MdlBodyPart {
    std::string name;
    int32_t numModels = 0;
};

class MdlFile {
public:
    bool load(const std::string& path);
    bool loadFromMemory(const uint8_t* data, size_t size);

    std::string name;
    int32_t version = 0;
    Vec3 eyePosition;
    Vec3 hullMin;
    Vec3 hullMax;
    Vec3 bbMin;
    Vec3 bbMax;

    std::vector<MdlBone> bones;
    std::vector<MdlHitbox> hitboxes;
    std::vector<MdlSequence> sequences;
    std::vector<Texture2D> textures;
    std::vector<MdlBodyPart> bodyParts;
};

} // namespace cs15
