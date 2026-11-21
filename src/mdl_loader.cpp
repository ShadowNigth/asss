#include "cs15/mdl_loader.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>

namespace cs15 {

namespace fs = std::filesystem;

namespace {

std::string toLowerStr(std::string s) {
    for (char& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

Mat3x4 anglePosToMat3x4(float rx, float ry, float rz, float px, float py, float pz) {
    // Official GoldSrc AngleQuaternion + QuaternionMatrix
    float sr = std::sin(rx * 0.5f), cr = std::cos(rx * 0.5f);
    float sp = std::sin(ry * 0.5f), cp = std::cos(ry * 0.5f);
    float sy = std::sin(rz * 0.5f), cy = std::cos(rz * 0.5f);

    float qx = sr * cp * cy - cr * sp * sy;
    float qy = cr * sp * cy + sr * cp * sy;
    float qz = cr * cp * sy - sr * sp * cy;
    float qw = cr * cp * cy + sr * sp * sy;

    Mat3x4 out;
    out.m[0][0] = 1.0f - 2.0f * qy * qy - 2.0f * qz * qz;
    out.m[0][1] = 2.0f * qx * qy - 2.0f * qw * qz;
    out.m[0][2] = 2.0f * qx * qz + 2.0f * qw * qy;
    out.m[0][3] = px;

    out.m[1][0] = 2.0f * qx * qy + 2.0f * qw * qz;
    out.m[1][1] = 1.0f - 2.0f * qx * qx - 2.0f * qz * qz;
    out.m[1][2] = 2.0f * qy * qz - 2.0f * qw * qx;
    out.m[1][3] = py;

    out.m[2][0] = 2.0f * qx * qz - 2.0f * qw * qy;
    out.m[2][1] = 2.0f * qy * qz + 2.0f * qw * qx;
    out.m[2][2] = 1.0f - 2.0f * qx * qx - 2.0f * qy * qy;
    out.m[2][3] = pz;
    return out;
}

Mat3x4 concat3x4(const Mat3x4& a, const Mat3x4& b) {
    Mat3x4 r;
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) {
            r.m[i][j] = a.m[i][0] * b.m[0][j] + a.m[i][1] * b.m[1][j] + a.m[i][2] * b.m[2][j];
        }
        r.m[i][3] = a.m[i][0] * b.m[0][3] + a.m[i][1] * b.m[1][3] + a.m[i][2] * b.m[2][3] + a.m[i][3];
    }
    return r;
}

} // namespace

bool MdlFile::load(const std::string& path) {
    std::ifstream f(path, std::ios::binary | std::ios::ate);
    if (!f.is_open()) return false;
    auto sz = f.tellg();
    if (sz < 244) return false;
    f.seekg(0, std::ios::beg);
    std::vector<uint8_t> buf(static_cast<size_t>(sz));
    f.read(reinterpret_cast<char*>(buf.data()), sz);
    if (!f) return false;

    if (!loadFromMemory(buf.data(), buf.size())) return false;

    // External texture file fallback (GoldSrc models with numtextures==0 store textures in <name>T.mdl)
    if (textures.empty()) {
        fs::path p(path);
        fs::path tPath = p.parent_path() / (p.stem().string() + "T.mdl");
        if (!fs::exists(tPath)) tPath = p.parent_path() / (p.stem().string() + "t.mdl");
        if (fs::exists(tPath)) {
            MdlFile texMdl;
            if (texMdl.load(tPath.string()) && !texMdl.textures.empty()) {
                textures = std::move(texMdl.textures);
                skinRefs = std::move(texMdl.skinRefs);
                // Re-normalize UVs with loaded texture dimensions
                for (auto& bp : bodyParts) {
                    for (auto& sm : bp.subModels) {
                        for (auto& tri : sm.tris) {
                            if (tri.texIndex >= 0 && size_t(tri.texIndex) < textures.size()) {
                                float iw = textures[size_t(tri.texIndex)].width > 0 ? 1.0f / float(textures[size_t(tri.texIndex)].width) : 1.0f;
                                float ih = textures[size_t(tri.texIndex)].height > 0 ? 1.0f / float(textures[size_t(tri.texIndex)].height) : 1.0f;
                                for (int k = 0; k < 3; ++k) {
                                    tri.uv[k].x *= iw;
                                    tri.uv[k].y *= ih;
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    return true;
}

bool MdlFile::loadFromMemory(const uint8_t* data, size_t size) {
    bones.clear();
    hitboxes.clear();
    sequences.clear();
    textures.clear();
    skinRefs.clear();
    bodyParts.clear();
    rawData_.clear();

    if (!data || size < 244) return false;
    if (std::memcmp(data, "IDST", 4) != 0) return false;

    std::memcpy(&version, data + 4, 4);
    if (version != STUDIOMDL_VERSION) return false;

    rawData_.assign(data, data + size);

    char nameBuf[65]{};
    std::memcpy(nameBuf, data + 8, 64);
    nameBuf[64] = '\0';
    name = nameBuf;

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

    // 1. Bones (mstudiobone_t = 112 bytes)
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
            std::memcpy(b.scale, p + 88, 24);
            bones.push_back(std::move(b));
        }
    }

    // 2. Hitboxes (mstudiobbox_t = 32 bytes)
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

    // 3. Sequences (mstudioseqdesc_t = 176 bytes)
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
            std::memcpy(&seq.numBlends, p + 120, 4);
            std::memcpy(&seq.animIndex, p + 124, 4);
            std::memcpy(&seq.seqGroup, p + 156, 4);
            sequences.push_back(std::move(seq));
        }
    }

    // 4. Textures (mstudiotexture_t = 80 bytes) & Skin Reference Table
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
            bool alphaMasked = (flags & 0x40) != 0; // STUDIO_NF_MASKED
            if (w > 0 && h > 0 && w <= 1024 && h <= 1024 && idx > 0) {
                size_t pixCount = size_t(w) * size_t(h);
                if (size_t(idx) + pixCount + 768 <= size) {
                    const uint8_t* pixels = data + idx;
                    const uint8_t* pal = pixels + pixCount;
                    tex.pixels.resize(pixCount);
                    for (size_t k = 0; k < pixCount; ++k) {
                        uint8_t c = pixels[k];
                        if (alphaMasked && c == 255) {
                            tex.pixels[k] = {0, 0, 0, 0};
                        } else {
                            tex.pixels[k] = {pal[c * 3], pal[c * 3 + 1], pal[c * 3 + 2], 255};
                        }
                    }
                }
            }
            textures.push_back(std::move(tex));
        }
    }

    int32_t numSkinRef = readI32(192);
    int32_t skinIdx = readI32(200);
    if (numSkinRef > 0 && numSkinRef < 512 && skinIdx > 0 &&
        size_t(skinIdx) + size_t(numSkinRef) * 2 <= size) {
        skinRefs.resize(size_t(numSkinRef));
        std::memcpy(skinRefs.data(), data + skinIdx, size_t(numSkinRef) * 2);
    }

    // 5. Bodyparts -> Submodels -> Meshes -> Unpacked Triangles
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
            int32_t base = 0, modelIdx = 0;
            std::memcpy(&bp.numModels, p + 64, 4);
            std::memcpy(&base, p + 68, 4);
            std::memcpy(&modelIdx, p + 72, 4);

            if (bp.numModels > 0 && bp.numModels < 64 && modelIdx > 0 &&
                size_t(modelIdx) + size_t(bp.numModels) * 112 <= size) {
                bp.subModels.reserve(size_t(bp.numModels));
                for (int32_t m = 0; m < bp.numModels; ++m) {
                    const uint8_t* mp = data + modelIdx + size_t(m) * 112;
                    MdlSubModel sm;
                    char mn[65]{};
                    std::memcpy(mn, mp, 64);
                    mn[64] = '\0';
                    sm.name = mn;

                    int32_t numMesh = 0, meshIdx = 0;
                    int32_t numVerts = 0, vertInfoIdx = 0, vertIdx = 0;
                    int32_t numNorms = 0, normInfoIdx = 0, normIdx = 0;
                    std::memcpy(&numMesh,     mp + 72, 4);
                    std::memcpy(&meshIdx,     mp + 76, 4);
                    std::memcpy(&numVerts,    mp + 80, 4);
                    std::memcpy(&vertInfoIdx, mp + 84, 4);
                    std::memcpy(&vertIdx,     mp + 88, 4);
                    std::memcpy(&numNorms,    mp + 92, 4);
                    std::memcpy(&normInfoIdx, mp + 96, 4);
                    std::memcpy(&normIdx,     mp + 100, 4);

                    if (numVerts > 0 && numVerts < 16384 &&
                        vertIdx > 0 && size_t(vertIdx) + size_t(numVerts) * 12 <= size &&
                        vertInfoIdx > 0 && size_t(vertInfoIdx) + size_t(numVerts) <= size) {
                        sm.verts.resize(size_t(numVerts));
                        sm.vertBones.resize(size_t(numVerts));
                        std::memcpy(sm.verts.data(), data + vertIdx, size_t(numVerts) * 12);
                        std::memcpy(sm.vertBones.data(), data + vertInfoIdx, size_t(numVerts));
                    }

                    if (numNorms > 0 && numNorms < 16384 &&
                        normIdx > 0 && size_t(normIdx) + size_t(numNorms) * 12 <= size &&
                        normInfoIdx > 0 && size_t(normInfoIdx) + size_t(numNorms) <= size) {
                        sm.norms.resize(size_t(numNorms));
                        sm.normBones.resize(size_t(numNorms));
                        std::memcpy(sm.norms.data(), data + normIdx, size_t(numNorms) * 12);
                        std::memcpy(sm.normBones.data(), data + normInfoIdx, size_t(numNorms));
                    }

                    if (numMesh > 0 && numMesh < 256 && meshIdx > 0 &&
                        size_t(meshIdx) + size_t(numMesh) * 20 <= size && !sm.verts.empty()) {
                        for (int32_t mi = 0; mi < numMesh; ++mi) {
                            const uint8_t* mep = data + meshIdx + size_t(mi) * 20;
                            int32_t numTris = 0, triIdx = 0, skinRef = 0;
                            std::memcpy(&numTris, mep + 0, 4);
                            std::memcpy(&triIdx,  mep + 4, 4);
                            std::memcpy(&skinRef, mep + 8, 4);
                            if (triIdx <= 0 || size_t(triIdx) + 2 > size) continue;

                            int16_t texId = int16_t(skinRef);
                            if (skinRef >= 0 && size_t(skinRef) < skinRefs.size()) {
                                texId = skinRefs[size_t(skinRef)];
                            }
                            float invW = 1.0f, invH = 1.0f;
                            if (texId >= 0 && size_t(texId) < textures.size()) {
                                if (textures[size_t(texId)].width > 0) invW = 1.0f / float(textures[size_t(texId)].width);
                                if (textures[size_t(texId)].height > 0) invH = 1.0f / float(textures[size_t(texId)].height);
                            }

                            size_t cur = size_t(triIdx);
                            struct RawTriVert { uint16_t v, n; Vec2 uv; };
                            std::vector<RawTriVert> run;

                            while (cur + 2 <= size) {
                                int16_t cmd = 0;
                                std::memcpy(&cmd, data + cur, 2);
                                cur += 2;
                                if (cmd == 0) break;

                                bool isFan = (cmd < 0);
                                int count = isFan ? -cmd : cmd;
                                if (count > 4096 || cur + size_t(count) * 8 > size) break;

                                run.resize(size_t(count));
                                for (int k = 0; k < count; ++k) {
                                    int16_t tv[4];
                                    std::memcpy(tv, data + cur, 8);
                                    cur += 8;
                                    uint16_t vi = uint16_t(std::max<int16_t>(0, std::min<int16_t>(tv[0], int16_t(sm.verts.size() - 1))));
                                    uint16_t ni = sm.norms.empty() ? 0 : uint16_t(std::max<int16_t>(0, std::min<int16_t>(tv[1], int16_t(sm.norms.size() - 1))));
                                    run[size_t(k)] = {vi, ni, {float(tv[2]) * invW, float(tv[3]) * invH}};
                                }

                                auto emitTri = [&](const RawTriVert& a, const RawTriVert& b, const RawTriVert& c) {
                                    MdlTri t;
                                    // GoldSrc studio triangle strips/fans are CW front-facing in OpenGL;
                                    // flip (a, c, b) to match our CCW outward-normal rasterizer convention
                                    t.v[0] = a.v; t.v[1] = c.v; t.v[2] = b.v;
                                    t.n[0] = a.n; t.n[1] = c.n; t.n[2] = b.n;
                                    t.uv[0] = a.uv; t.uv[1] = c.uv; t.uv[2] = b.uv;
                                    t.texIndex = texId;
                                    sm.tris.push_back(t);
                                };

                                if (isFan) {
                                    for (int k = 1; k + 1 < count; ++k) {
                                        emitTri(run[0], run[size_t(k)], run[size_t(k + 1)]);
                                    }
                                } else {
                                    for (int k = 0; k + 2 < count; ++k) {
                                        if ((k & 1) == 0) {
                                            emitTri(run[size_t(k)], run[size_t(k + 1)], run[size_t(k + 2)]);
                                        } else {
                                            emitTri(run[size_t(k + 1)], run[size_t(k)], run[size_t(k + 2)]);
                                        }
                                    }
                                }
                            }
                        }
                    }
                    bp.subModels.push_back(std::move(sm));
                }
            }
            bodyParts.push_back(std::move(bp));
        }
    }

    return true;
}

bool MdlFile::hasMeshes() const {
    for (const auto& bp : bodyParts) {
        for (const auto& sm : bp.subModels) {
            if (!sm.tris.empty()) return true;
        }
    }
    return false;
}

int MdlFile::findSequence(const std::string& nameOrSubstr, int fallback) const {
    if (sequences.empty()) return -1;
    std::string needle = toLowerStr(nameOrSubstr);
    // 1. Exact match first
    for (size_t i = 0; i < sequences.size(); ++i) {
        if (toLowerStr(sequences[i].label) == needle) return int(i);
    }
    // 2. Prefix / substring match
    for (size_t i = 0; i < sequences.size(); ++i) {
        if (toLowerStr(sequences[i].label).find(needle) != std::string::npos) return int(i);
    }
    return (fallback >= 0 && size_t(fallback) < sequences.size()) ? fallback : 0;
}

float MdlFile::readAnimValue(size_t animBoneOff, uint16_t channelOff, int frame,
                             float baseVal, float scale) const {
    if (channelOff == 0) return baseVal;
    size_t pos = animBoneOff + size_t(channelOff);
    size_t sz = rawData_.size();
    if (pos + 2 > sz) return baseVal;

    int k = std::max(0, frame);
    int safety = 0;
    while (pos + 2 <= sz && safety++ < 256) {
        uint8_t valid = rawData_[pos];
        uint8_t total = rawData_[pos + 1];
        if (total == 0) return baseVal;
        if (total <= k) {
            k -= total;
            pos += size_t(valid + 1) * 2;
        } else {
            size_t valOff = (valid > k)
                ? (pos + size_t(k + 1) * 2)
                : (pos + size_t(valid) * 2);
            if (valOff + 2 > sz) return baseVal;
            int16_t delta = 0;
            std::memcpy(&delta, rawData_.data() + valOff, 2);
            return baseVal + float(delta) * scale;
        }
    }
    return baseVal;
}

void MdlFile::computeBoneMatrices(int seqIndex, float frame, std::vector<Mat3x4>& outBones,
                                  const MdlFile* parentMdl,
                                  const std::vector<Mat3x4>* parentBones) const {
    outBones.resize(bones.size());
    if (bones.empty()) return;

    bool doMerge = (parentMdl && parentBones && parentBones->size() == parentMdl->bones.size());

    bool hasSeq = (seqIndex >= 0 && size_t(seqIndex) < sequences.size() &&
                   sequences[size_t(seqIndex)].seqGroup == 0 &&
                   sequences[size_t(seqIndex)].animIndex > 0);
    int numFrames = hasSeq ? std::max(1, sequences[size_t(seqIndex)].numFrames) : 1;
    int f0 = int(std::floor(frame)) % numFrames;
    if (f0 < 0) f0 += numFrames;
    size_t animBase = hasSeq ? size_t(sequences[size_t(seqIndex)].animIndex) : 0;

    for (size_t b = 0; b < bones.size(); ++b) {
        const MdlBone& bone = bones[b];

        // GoldSrc EF_BONEMERGE: if this bone name matches a bone in parentMdl, copy parent bone directly
        if (doMerge) {
            bool matched = false;
            for (size_t pb = 0; pb < parentMdl->bones.size(); ++pb) {
                if (bone.name == parentMdl->bones[pb].name) {
                    outBones[b] = (*parentBones)[pb];
                    matched = true;
                    break;
                }
            }
            if (matched) continue;
        }

        float vals[6];
        for (int j = 0; j < 6; ++j) vals[j] = bone.value[j];

        if (hasSeq) {
            size_t boneAnimOff = animBase + b * 12;
            if (boneAnimOff + 12 <= rawData_.size()) {
                uint16_t offs[6];
                std::memcpy(offs, rawData_.data() + boneAnimOff, 12);
                for (int j = 0; j < 6; ++j) {
                    if (offs[j] > 0) {
                        vals[j] = readAnimValue(boneAnimOff, offs[j], f0, bone.value[j], bone.scale[j]);
                    }
                }
            }
        }

        Mat3x4 local = anglePosToMat3x4(vals[3], vals[4], vals[5], vals[0], vals[1], vals[2]);
        if (bone.parent >= 0 && size_t(bone.parent) < b) {
            outBones[b] = concat3x4(outBones[size_t(bone.parent)], local);
        } else {
            outBones[b] = local;
        }
    }
}

} // namespace cs15
