#include "cs15/bsp_loader.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>

namespace cs15 {

Vec3 BspEntity::getOrigin() const {
    auto it = kv.find("origin");
    if (it == kv.end()) return {0, 0, 0};
    Vec3 v;
    std::sscanf(it->second.c_str(), "%f %f %f", &v.x, &v.y, &v.z);
    return v;
}

float BspEntity::getYaw() const {
    auto it = kv.find("angles");
    if (it != kv.end()) {
        float p = 0, y = 0, r = 0;
        std::sscanf(it->second.c_str(), "%f %f %f", &p, &y, &r);
        return y;
    }
    auto it2 = kv.find("angle");
    if (it2 != kv.end()) {
        return std::strtof(it2->second.c_str(), nullptr);
    }
    return 0.0f;
}

bool BspFile::load(const std::string& path) {
    std::ifstream f(path, std::ios::binary | std::ios::ate);
    if (!f.is_open()) return false;
    auto sz = f.tellg();
    if (sz < 4 + GOLDSRC_HEADER_LUMPS * 8) return false;
    f.seekg(0, std::ios::beg);
    std::vector<uint8_t> buf(static_cast<size_t>(sz));
    f.read(reinterpret_cast<char*>(buf.data()), sz);
    if (!f) return false;
    return loadFromMemory(buf.data(), buf.size());
}

struct BspLumpHeader {
    int32_t offset = 0;
    int32_t length = 0;
};

bool BspFile::loadFromMemory(const uint8_t* data, size_t size) {
    entities.clear();
    planes.clear();
    textures.clear();
    vertices.clear();
    visibility.clear();
    nodes.clear();
    texInfos.clear();
    faces.clear();
    lighting.clear();
    clipNodes.clear();
    leaves.clear();
    markSurfaces.clear();
    edges.clear();
    surfEdges.clear();
    models.clear();

    if (!data || size < 4 + GOLDSRC_HEADER_LUMPS * 8) return false;

    std::memcpy(&version, data, 4);
    if (version != GOLDSRC_BSP_VERSION) return false;

    BspLumpHeader lumps[GOLDSRC_HEADER_LUMPS]{};
    std::memcpy(lumps, data + 4, sizeof(lumps));

    auto validLump = [&](int idx) -> bool {
        if (lumps[idx].offset < 0 || lumps[idx].length < 0) return false;
        return size_t(lumps[idx].offset) + size_t(lumps[idx].length) <= size;
    };

    for (int i = 0; i < GOLDSRC_HEADER_LUMPS; ++i) {
        if (!validLump(i)) return false;
    }

    // 0. Entities
    if (lumps[LUMP_ENTITIES].length > 0) {
        entityLumpRaw.assign(
            reinterpret_cast<const char*>(data + lumps[LUMP_ENTITIES].offset),
            size_t(lumps[LUMP_ENTITIES].length));
        parseEntities();
    }

    // 1. Planes (20 bytes each)
    {
        size_t cnt = size_t(lumps[LUMP_PLANES].length) / 20;
        planes.resize(cnt);
        const uint8_t* p = data + lumps[LUMP_PLANES].offset;
        for (size_t i = 0; i < cnt; ++i, p += 20) {
            std::memcpy(&planes[i].normal.x, p + 0, 4);
            std::memcpy(&planes[i].normal.y, p + 4, 4);
            std::memcpy(&planes[i].normal.z, p + 8, 4);
            std::memcpy(&planes[i].dist, p + 12, 4);
            std::memcpy(&planes[i].type, p + 16, 4);
        }
    }

    // 2. Textures (miptex lump)
    if (lumps[LUMP_TEXTURES].length >= 4) {
        const uint8_t* base = data + lumps[LUMP_TEXTURES].offset;
        size_t len = size_t(lumps[LUMP_TEXTURES].length);
        uint32_t numTex = 0;
        std::memcpy(&numTex, base, 4);
        if (numTex < 8192 && 4 + size_t(numTex) * 4 <= len) {
            textures.resize(numTex);
            for (uint32_t i = 0; i < numTex; ++i) {
                int32_t off = -1;
                std::memcpy(&off, base + 4 + i * 4, 4);
                if (off < 0 || size_t(off) + 40 > len) continue;
                const uint8_t* mt = base + off;
                char nameBuf[17]{};
                std::memcpy(nameBuf, mt, 16);
                nameBuf[16] = '\0';
                uint32_t w = 0, h = 0, off0 = 0;
                std::memcpy(&w, mt + 16, 4);
                std::memcpy(&h, mt + 20, 4);
                std::memcpy(&off0, mt + 24, 4);

                BspMipTexInfo info;
                info.name = nameBuf;
                for (char& c : info.name) c = char(std::tolower(static_cast<unsigned char>(c)));
                info.width = int(w);
                info.height = int(h);
                if (off0 > 0) {
                    if (WadArchive::decodeMipTex(mt, len - size_t(off), info.texture)) {
                        info.embedded = true;
                    }
                }
                textures[i] = std::move(info);
            }
        }
    }

    // 3. Vertices (12 bytes each)
    {
        size_t cnt = size_t(lumps[LUMP_VERTICES].length) / 12;
        vertices.resize(cnt);
        if (cnt > 0) {
            std::memcpy(vertices.data(), data + lumps[LUMP_VERTICES].offset, cnt * 12);
        }
    }

    // 4. Visibility
    if (lumps[LUMP_VISIBILITY].length > 0) {
        visibility.assign(
            data + lumps[LUMP_VISIBILITY].offset,
            data + lumps[LUMP_VISIBILITY].offset + lumps[LUMP_VISIBILITY].length);
    }

    // 5. Nodes (24 bytes each)
    {
        size_t cnt = size_t(lumps[LUMP_NODES].length) / 24;
        nodes.resize(cnt);
        const uint8_t* p = data + lumps[LUMP_NODES].offset;
        for (size_t i = 0; i < cnt; ++i, p += 24) {
            std::memcpy(&nodes[i].planeIndex, p + 0, 4);
            std::memcpy(nodes[i].children, p + 4, 4);
            std::memcpy(nodes[i].mins, p + 8, 6);
            std::memcpy(nodes[i].maxs, p + 14, 6);
            std::memcpy(&nodes[i].firstFace, p + 20, 2);
            std::memcpy(&nodes[i].numFaces, p + 22, 2);
        }
    }

    // 6. TexInfo (40 bytes each)
    {
        size_t cnt = size_t(lumps[LUMP_TEXINFO].length) / 40;
        texInfos.resize(cnt);
        const uint8_t* p = data + lumps[LUMP_TEXINFO].offset;
        for (size_t i = 0; i < cnt; ++i, p += 40) {
            std::memcpy(&texInfos[i].vecS, p + 0, 12);
            std::memcpy(&texInfos[i].shiftS, p + 12, 4);
            std::memcpy(&texInfos[i].vecT, p + 16, 12);
            std::memcpy(&texInfos[i].shiftT, p + 28, 4);
            std::memcpy(&texInfos[i].mipTexIndex, p + 32, 4);
            std::memcpy(&texInfos[i].flags, p + 36, 4);
        }
    }

    // 7. Faces (20 bytes each)
    {
        size_t cnt = size_t(lumps[LUMP_FACES].length) / 20;
        faces.resize(cnt);
        const uint8_t* p = data + lumps[LUMP_FACES].offset;
        for (size_t i = 0; i < cnt; ++i, p += 20) {
            std::memcpy(&faces[i].planeIndex, p + 0, 2);
            std::memcpy(&faces[i].side, p + 2, 2);
            std::memcpy(&faces[i].firstEdge, p + 4, 4);
            std::memcpy(&faces[i].numEdges, p + 8, 2);
            std::memcpy(&faces[i].texInfo, p + 10, 2);
            std::memcpy(faces[i].styles, p + 12, 4);
            std::memcpy(&faces[i].lightOffset, p + 16, 4);
        }
    }

    // 8. Lighting (RGB lightmap bytes)
    if (lumps[LUMP_LIGHTING].length > 0) {
        lighting.assign(
            data + lumps[LUMP_LIGHTING].offset,
            data + lumps[LUMP_LIGHTING].offset + lumps[LUMP_LIGHTING].length);
    }

    // 9. ClipNodes (8 bytes each)
    {
        size_t cnt = size_t(lumps[LUMP_CLIPNODES].length) / 8;
        clipNodes.resize(cnt);
        const uint8_t* p = data + lumps[LUMP_CLIPNODES].offset;
        for (size_t i = 0; i < cnt; ++i, p += 8) {
            std::memcpy(&clipNodes[i].planeIndex, p + 0, 4);
            std::memcpy(clipNodes[i].children, p + 4, 4);
        }
    }

    // 10. Leaves (28 bytes each)
    {
        size_t cnt = size_t(lumps[LUMP_LEAVES].length) / 28;
        leaves.resize(cnt);
        const uint8_t* p = data + lumps[LUMP_LEAVES].offset;
        for (size_t i = 0; i < cnt; ++i, p += 28) {
            std::memcpy(&leaves[i].contents, p + 0, 4);
            std::memcpy(&leaves[i].visOffset, p + 4, 4);
            std::memcpy(leaves[i].mins, p + 8, 6);
            std::memcpy(leaves[i].maxs, p + 14, 6);
            std::memcpy(&leaves[i].firstMarkSurface, p + 20, 2);
            std::memcpy(&leaves[i].numMarkSurfaces, p + 22, 2);
            std::memcpy(leaves[i].ambientLevels, p + 24, 4);
        }
    }

    // 11. MarkSurfaces (2 bytes each)
    {
        size_t cnt = size_t(lumps[LUMP_MARKSURFACES].length) / 2;
        markSurfaces.resize(cnt);
        if (cnt > 0) {
            std::memcpy(markSurfaces.data(), data + lumps[LUMP_MARKSURFACES].offset, cnt * 2);
        }
    }

    // 12. Edges (4 bytes each)
    {
        size_t cnt = size_t(lumps[LUMP_EDGES].length) / 4;
        edges.resize(cnt);
        if (cnt > 0) {
            std::memcpy(edges.data(), data + lumps[LUMP_EDGES].offset, cnt * 4);
        }
    }

    // 13. SurfEdges (4 bytes each)
    {
        size_t cnt = size_t(lumps[LUMP_SURFEDGES].length) / 4;
        surfEdges.resize(cnt);
        if (cnt > 0) {
            std::memcpy(surfEdges.data(), data + lumps[LUMP_SURFEDGES].offset, cnt * 4);
        }
    }

    // 14. Models (64 bytes each)
    {
        size_t cnt = size_t(lumps[LUMP_MODELS].length) / 64;
        models.resize(cnt);
        const uint8_t* p = data + lumps[LUMP_MODELS].offset;
        for (size_t i = 0; i < cnt; ++i, p += 64) {
            std::memcpy(&models[i].mins, p + 0, 12);
            std::memcpy(&models[i].maxs, p + 12, 12);
            std::memcpy(&models[i].origin, p + 24, 12);
            std::memcpy(models[i].headNodes, p + 36, 16);
            std::memcpy(&models[i].visLeafs, p + 52, 4);
            std::memcpy(&models[i].firstFace, p + 56, 4);
            std::memcpy(&models[i].numFaces, p + 60, 4);
        }
    }

    return true;
}

void BspFile::parseEntities() {
    entities.clear();
    const std::string& s = entityLumpRaw;
    size_t i = 0, n = s.size();

    auto skipWS = [&]() {
        while (i < n && (s[i] == ' ' || s[i] == '\t' || s[i] == '\r' || s[i] == '\n' || s[i] == '\0')) ++i;
    };

    auto readQuoted = [&]() -> std::string {
        skipWS();
        if (i >= n || s[i] != '"') return {};
        ++i;
        std::string out;
        while (i < n && s[i] != '"') {
            out.push_back(s[i++]);
        }
        if (i < n && s[i] == '"') ++i;
        return out;
    };

    while (i < n) {
        skipWS();
        if (i >= n) break;
        if (s[i] != '{') { ++i; continue; }
        ++i;
        BspEntity ent;
        while (i < n) {
            skipWS();
            if (i >= n || s[i] == '}') {
                if (i < n) ++i;
                break;
            }
            if (s[i] == '"') {
                std::string k = readQuoted();
                std::string v = readQuoted();
                if (!k.empty()) ent.kv[k] = v;
            } else {
                ++i;
            }
        }
        if (!ent.kv.empty()) entities.push_back(std::move(ent));
    }
}

int32_t BspFile::pointContents(const Vec3& p, int hull) const {
    if (models.empty()) return -1;
    if (hull == 0) {
        if (nodes.empty() || leaves.empty()) return -1;
        int32_t num = models[0].headNodes[0];
        while (num >= 0) {
            if (size_t(num) >= nodes.size()) return -1;
            const BspNode& node = nodes[size_t(num)];
            if (node.planeIndex >= planes.size()) return -1;
            const BspPlane& pl = planes[node.planeIndex];
            float d = p.dot(pl.normal) - pl.dist;
            num = (d < 0.0f) ? node.children[1] : node.children[0];
        }
        int32_t leafIdx = -(num + 1);
        if (leafIdx < 0 || size_t(leafIdx) >= leaves.size()) return -1;
        return leaves[size_t(leafIdx)].contents;
    } else {
        if (clipNodes.empty()) return -1;
        int32_t num = models[0].headNodes[std::min(hull, 3)];
        while (num >= 0) {
            if (size_t(num) >= clipNodes.size()) return -1;
            const BspClipNode& node = clipNodes[size_t(num)];
            if (node.planeIndex < 0 || size_t(node.planeIndex) >= planes.size()) return -1;
            const BspPlane& pl = planes[size_t(node.planeIndex)];
            float d = p.dot(pl.normal) - pl.dist;
            num = (d < 0.0f) ? node.children[1] : node.children[0];
        }
        return num; // negative contents code (-1 empty, -2 solid)
    }
}

bool BspFile::recursiveHullCheck(int32_t num, float p1f, float p2f,
                                 const Vec3& p1, const Vec3& p2,
                                 float& fracOut, Vec3& normalOut) const {
    if (num < 0) {
        int32_t leafIdx = -(num + 1);
        int32_t contents = (leafIdx >= 0 && size_t(leafIdx) < leaves.size())
                           ? leaves[size_t(leafIdx)].contents : -1;
        // CONTENTS_SOLID == -2
        return contents != -2;
    }

    if (size_t(num) >= nodes.size()) return true;
    const BspNode& node = nodes[size_t(num)];
    if (node.planeIndex >= planes.size()) return true;
    const BspPlane& pl = planes[node.planeIndex];

    float t1 = p1.dot(pl.normal) - pl.dist;
    float t2 = p2.dot(pl.normal) - pl.dist;

    if (t1 >= 0.0f && t2 >= 0.0f) {
        return recursiveHullCheck(node.children[0], p1f, p2f, p1, p2, fracOut, normalOut);
    }
    if (t1 < 0.0f && t2 < 0.0f) {
        return recursiveHullCheck(node.children[1], p1f, p2f, p1, p2, fracOut, normalOut);
    }

    constexpr float DIST_EPS = 0.03125f;
    float frac = 0.0f;
    int side = 0;
    if (t1 < 0.0f) {
        frac = (t1 + DIST_EPS) / (t1 - t2);
        side = 1;
    } else {
        frac = (t1 - DIST_EPS) / (t1 - t2);
        side = 0;
    }
    frac = clampf(frac, 0.0f, 1.0f);
    float midf = p1f + (p2f - p1f) * frac;
    Vec3 mid = p1 + (p2 - p1) * frac;

    if (!recursiveHullCheck(node.children[side], p1f, midf, p1, mid, fracOut, normalOut)) {
        return false;
    }

    if (pointContents(mid, 0) != -2) {
        // Check far side
        if (!recursiveHullCheck(node.children[side ^ 1], midf, p2f, mid, p2, fracOut, normalOut)) {
            if (fracOut > midf) {
                // Already recorded deeper hit
            }
            return false;
        }
        return true;
    }

    fracOut = midf;
    normalOut = side ? -pl.normal : pl.normal;
    return false;
}

bool BspFile::traceRay(const Vec3& start, const Vec3& end, float& fracOut, Vec3& normalOut) const {
    fracOut = 1.0f;
    normalOut = {0, 0, 1};
    if (models.empty() || nodes.empty()) return false;
    bool clear = recursiveHullCheck(models[0].headNodes[0], 0.0f, 1.0f, start, end, fracOut, normalOut);
    return !clear && fracOut < 1.0f;
}

} // namespace cs15
