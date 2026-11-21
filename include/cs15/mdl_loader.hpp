#pragma once

#include "cs15/math.hpp"
#include "cs15/wad_loader.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace cs15 {

// GoldSrc StudioMDL v10 (.mdl) full binary parser + skeletal animation evaluator
constexpr int32_t STUDIOMDL_VERSION = 10;

struct Mat3x4 {
    float m[3][4] = {
        {1, 0, 0, 0},
        {0, 1, 0, 0},
        {0, 0, 1, 0}
    };

    Vec3 transformPoint(const Vec3& v) const {
        return {
            m[0][0] * v.x + m[0][1] * v.y + m[0][2] * v.z + m[0][3],
            m[1][0] * v.x + m[1][1] * v.y + m[1][2] * v.z + m[1][3],
            m[2][0] * v.x + m[2][1] * v.y + m[2][2] * v.z + m[2][3]
        };
    }

    Vec3 transformNormal(const Vec3& n) const {
        return {
            m[0][0] * n.x + m[0][1] * n.y + m[0][2] * n.z,
            m[1][0] * n.x + m[1][1] * n.y + m[1][2] * n.z,
            m[2][0] * n.x + m[2][1] * n.y + m[2][2] * n.z
        };
    }
};

struct MdlBone {
    std::string name;
    int32_t parent = -1;
    int32_t flags = 0;
    float value[6]{}; // pos xyz, rot euler xyz (radians)
    float scale[6]{}; // per-channel anim delta scale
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
    int32_t numBlends = 1;
    int32_t animIndex = 0;
    int32_t seqGroup = 0;
};

struct MdlTri {
    uint16_t v[3]{};
    uint16_t n[3]{};
    Vec2 uv[3]{};
    int16_t texIndex = 0;
};

struct MdlSubModel {
    std::string name;
    std::vector<Vec3> verts;
    std::vector<uint8_t> vertBones;
    std::vector<Vec3> norms;
    std::vector<uint8_t> normBones;
    std::vector<MdlTri> tris;
};

struct MdlBodyPart {
    std::string name;
    int32_t numModels = 0;
    std::vector<MdlSubModel> subModels;
};

class MdlFile {
public:
    bool load(const std::string& path);
    bool loadFromMemory(const uint8_t* data, size_t size);

    // Find best matching sequence index (case-insensitive substring or exact match)
    int findSequence(const std::string& nameOrSubstr, int fallback = 0) const;

    // Evaluate all bone matrices in model space for a given sequence and fractional frame.
    // If parentMdl & parentBones are provided, performs GoldSrc EF_BONEMERGE (inheriting matched
    // parent bone transforms while properly concatenating unmatched child bones such as weapon barrels).
    void computeBoneMatrices(int seqIndex, float frame, std::vector<Mat3x4>& outBones,
                             const MdlFile* parentMdl = nullptr,
                             const std::vector<Mat3x4>* parentBones = nullptr) const;

    bool hasMeshes() const;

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
    std::vector<int16_t> skinRefs;
    std::vector<MdlBodyPart> bodyParts;

private:
    float readAnimValue(size_t animBoneOff, uint16_t channelOff, int frame,
                        float baseVal, float scale) const;
    std::vector<uint8_t> rawData_; // retained for fast zero-copy RLE skeletal anim evaluation
};

} // namespace cs15
