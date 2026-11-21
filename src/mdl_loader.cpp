#include "cs15/mdl_loader.hpp"

#include <cstring>
#include <fstream>

namespace cs15 {

bool MdlFile::load(const std::string& path) {
    std::ifstream f(path, std::ios::binary | std::ios::ate);
    if (!f.is_open()) return false;
    auto sz = f.tellg();
    if (sz < 244) return false;
    f.seekg(0, std::ios::beg);
    std::vector<uint8_t> buf(static_cast<size_t>(sz));
    f.read(reinterpret_cast<char*>(buf.data()), sz);
    if (!f) return false;
    return loadFromMemory(buf.data(), buf.size());
}

bool MdlFile::loadFromMemory(const uint8_t* data, size_t size) {
    bones.clear();
    hitboxes.clear();
    sequences.clear();
    textures.clear();
    bodyParts.clear();

    if (!data || size < 244) return false;
    if (std::memcmp(data, "IDST", 4) != 0) return false;

    std::memcpy(&version, data + 4, 4);
    if (version != STUDIOMDL_VERSION) return false;

    char nameBuf[65]{};
    std::memcpy(nameBuf, data + 8, 64);
    nameBuf[64] = '\0';
    name = nameBuf;

    // GoldSrc studiohdr_t layout (244 bytes):
    // 0: id(4), 4: version(4), 8: name(64), 72: length(4)
    // 76: eyeposition(12), 88: min(12), 100: max(12), 112: bbmin(12), 124: bbmax(12)
    // 136: flags(4)
    // 140: numbones(4), 144: boneindex(4)
    // 148: numbonecontrollers(4), 152: bonecontrollerindex(4)
    // 156: numhitboxes(4), 160: hitboxindex(4)
    // 164: numseq(4), 168: seqindex(4)
    // 172: numseqgroups(4), 176: seqgroupindex(4)
    // 180: numtextures(4), 184: textureindex(4), 188: texturedataindex(4)
    // 192: numskinref(4), 196: numskinfamilies(4), 200: skinindex(4)
    // 204: numbodyparts(4), 208: bodypartindex(4)
    std::memcpy(&eyePosition, data + 76, 12);
    std::memcpy(&hullMin, data + 88, 12);
    std::memcpy(&hullMax, data + 100, 12);
    std::memcpy(&bbMin, data + 112, 12);
    std::memcpy(&bbMax, data + 124, 12);

    auto readI32 = [&](size_t off) -> int32_t {
        int32_t v = 0;
        if (off + 4 <= size) std::memcpy(&v, data + off, 4);
        return v;
    };

    // Bones (mstudiobone_t = 112 bytes)
    int32_t numBones = readI32(140);
    int32_t boneIdx = readI32(144);
    if (numBones > 0 && numBones < 512 && boneIdx > 0 &&
        size_t(boneIdx) + size_t(numBones) * 112 <= size) {
        bones.reserve(size_t(numBones));
        for (int32_t i = 0; i < numBones; ++i) {
            const uint8_t* p = data + boneIdx + size_t(i) * 112;
            MdlBone b;
            char bn[33]{};
            std::memcpy(bn, p, 32);
            bn[32] = '\0';
            b.name = bn;
            std::memcpy(&b.parent, p + 32, 4);
            std::memcpy(&b.flags, p + 36, 4);
            std::memcpy(b.value, p + 64, 24);
            bones.push_back(std::move(b));
        }
    }

    // Hitboxes (mstudiobbox_t = 32 bytes)
    int32_t numHitboxes = readI32(156);
    int32_t hitboxIdx = readI32(160);
    if (numHitboxes > 0 && numHitboxes < 256 && hitboxIdx > 0 &&
        size_t(hitboxIdx) + size_t(numHitboxes) * 32 <= size) {
        hitboxes.reserve(size_t(numHitboxes));
        for (int32_t i = 0; i < numHitboxes; ++i) {
            const uint8_t* p = data + hitboxIdx + size_t(i) * 32;
            MdlHitbox hb;
            std::memcpy(&hb.bone, p + 0, 4);
            std::memcpy(&hb.group, p + 4, 4);
            std::memcpy(&hb.bbMin, p + 8, 12);
            std::memcpy(&hb.bbMax, p + 20, 12);
            hitboxes.push_back(hb);
        }
    }

    // Sequences (mstudioseqdesc_t = 176 bytes)
    int32_t numSeq = readI32(164);
    int32_t seqIdx = readI32(168);
    if (numSeq > 0 && numSeq < 1024 && seqIdx > 0 &&
        size_t(seqIdx) + size_t(numSeq) * 176 <= size) {
        sequences.reserve(size_t(numSeq));
        for (int32_t i = 0; i < numSeq; ++i) {
            const uint8_t* p = data + seqIdx + size_t(i) * 176;
            MdlSequence seq;
            char lb[33]{};
            std::memcpy(lb, p, 32);
            lb[32] = '\0';
            seq.label = lb;
            std::memcpy(&seq.fps, p + 32, 4);
            std::memcpy(&seq.flags, p + 36, 4);
            std::memcpy(&seq.activity, p + 40, 4);
            std::memcpy(&seq.numFrames, p + 56, 4);
            sequences.push_back(std::move(seq));
        }
    }

    // Textures (mstudiotexture_t = 80 bytes)
    int32_t numTex = readI32(180);
    int32_t texIdx = readI32(184);
    if (numTex > 0 && numTex < 256 && texIdx > 0 &&
        size_t(texIdx) + size_t(numTex) * 80 <= size) {
        textures.reserve(size_t(numTex));
        for (int32_t i = 0; i < numTex; ++i) {
            const uint8_t* p = data + texIdx + size_t(i) * 80;
            char tn[65]{};
            std::memcpy(tn, p, 64);
            tn[64] = '\0';
            int32_t flags = 0, w = 0, h = 0, idx = 0;
            std::memcpy(&flags, p + 64, 4);
            std::memcpy(&w, p + 68, 4);
            std::memcpy(&h, p + 72, 4);
            std::memcpy(&idx, p + 76, 4);

            Texture2D tex;
            tex.name = tn;
            tex.width = w;
            tex.height = h;
            if (w > 0 && h > 0 && w <= 1024 && h <= 1024 && idx > 0) {
                size_t pixCount = size_t(w) * size_t(h);
                if (size_t(idx) + pixCount + 768 <= size) {
                    const uint8_t* pixels = data + idx;
                    const uint8_t* pal = pixels + pixCount;
                    tex.pixels.resize(pixCount);
                    for (size_t k = 0; k < pixCount; ++k) {
                        uint8_t c = pixels[k];
                        tex.pixels[k] = {pal[c * 3], pal[c * 3 + 1], pal[c * 3 + 2], 255};
                    }
                }
            }
            textures.push_back(std::move(tex));
        }
    }

    // Bodyparts (mstudiobodyparts_t = 76 bytes)
    int32_t numBP = readI32(204);
    int32_t bpIdx = readI32(208);
    if (numBP > 0 && numBP < 128 && bpIdx > 0 &&
        size_t(bpIdx) + size_t(numBP) * 76 <= size) {
        bodyParts.reserve(size_t(numBP));
        for (int32_t i = 0; i < numBP; ++i) {
            const uint8_t* p = data + bpIdx + size_t(i) * 76;
            MdlBodyPart bp;
            char bpn[65]{};
            std::memcpy(bpn, p, 64);
            bpn[64] = '\0';
            bp.name = bpn;
            std::memcpy(&bp.numModels, p + 64, 4);
            bodyParts.push_back(std::move(bp));
        }
    }

    return true;
}

} // namespace cs15
