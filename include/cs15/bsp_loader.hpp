#pragma once

#include "cs15/math.hpp"
#include "cs15/wad_loader.hpp"

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace cs15 {

// GoldSrc BSP v30 constants
constexpr int32_t GOLDSRC_BSP_VERSION = 30;
constexpr int GOLDSRC_HEADER_LUMPS = 15;

enum BspLumpType : int {
    LUMP_ENTITIES     = 0,
    LUMP_PLANES       = 1,
    LUMP_TEXTURES     = 2,
    LUMP_VERTICES     = 3,
    LUMP_VISIBILITY   = 4,
    LUMP_NODES        = 5,
    LUMP_TEXINFO      = 6,
    LUMP_FACES        = 7,
    LUMP_LIGHTING     = 8,
    LUMP_CLIPNODES    = 9,
    LUMP_LEAVES       = 10,
    LUMP_MARKSURFACES = 11,
    LUMP_EDGES        = 12,
    LUMP_SURFEDGES    = 13,
    LUMP_MODELS       = 14
};

struct BspPlane {
    Vec3 normal;
    float dist = 0.0f;
    int32_t type = 0;
};

struct BspTexInfo {
    Vec3 vecS;
    float shiftS = 0.0f;
    Vec3 vecT;
    float shiftT = 0.0f;
    uint32_t mipTexIndex = 0;
    uint32_t flags = 0;
};

struct BspFace {
    uint16_t planeIndex = 0;
    uint16_t side = 0;
    uint32_t firstEdge = 0;
    uint16_t numEdges = 0;
    uint16_t texInfo = 0;
    uint8_t styles[4]{};
    int32_t lightOffset = -1;
};

struct BspNode {
    uint32_t planeIndex = 0;
    int16_t children[2]{};
    int16_t mins[3]{};
    int16_t maxs[3]{};
    uint16_t firstFace = 0;
    uint16_t numFaces = 0;
};

struct BspLeaf {
    int32_t contents = 0;
    int32_t visOffset = -1;
    int16_t mins[3]{};
    int16_t maxs[3]{};
    uint16_t firstMarkSurface = 0;
    uint16_t numMarkSurfaces = 0;
    uint8_t ambientLevels[4]{};
};

struct BspClipNode {
    int32_t planeIndex = 0;
    int16_t children[2]{};
};

struct BspEdge {
    uint16_t v[2]{};
};

struct BspModel {
    Vec3 mins;
    Vec3 maxs;
    Vec3 origin;
    int32_t headNodes[4]{};
    int32_t visLeafs = 0;
    int32_t firstFace = 0;
    int32_t numFaces = 0;
};

struct BspMipTexInfo {
    std::string name;
    int width = 0;
    int height = 0;
    bool embedded = false;
    Texture2D texture; // populated if embedded
};

struct BspEntity {
    std::unordered_map<std::string, std::string> kv;

    std::string get(const std::string& key, const std::string& def = "") const {
        auto it = kv.find(key);
        return it == kv.end() ? def : it->second;
    }

    Vec3 getOrigin() const;
    float getYaw() const;
};

class BspFile {
public:
    bool load(const std::string& path);
    bool loadFromMemory(const uint8_t* data, size_t size);

    // BSP point contents test (CONTENTS_SOLID = -2, CONTENTS_EMPTY = -1)
    int32_t pointContents(const Vec3& p, int hull = 0) const;

    // BSP ray trace against hull 0 (world geometry)
    bool traceRay(const Vec3& start, const Vec3& end, float& fracOut, Vec3& normalOut) const;

    int32_t version = 0;
    std::string entityLumpRaw;
    std::vector<BspEntity> entities;
    std::vector<BspPlane> planes;
    std::vector<BspMipTexInfo> textures;
    std::vector<Vec3> vertices;
    std::vector<uint8_t> visibility;
    std::vector<BspNode> nodes;
    std::vector<BspTexInfo> texInfos;
    std::vector<BspFace> faces;
    std::vector<uint8_t> lighting;
    std::vector<BspClipNode> clipNodes;
    std::vector<BspLeaf> leaves;
    std::vector<uint16_t> markSurfaces;
    std::vector<BspEdge> edges;
    std::vector<int32_t> surfEdges;
    std::vector<BspModel> models;

private:
    void parseEntities();
    bool recursiveHullCheck(int32_t num, float p1f, float p2f,
                            const Vec3& p1, const Vec3& p2,
                            float& fracOut, Vec3& normalOut) const;
};

} // namespace cs15
