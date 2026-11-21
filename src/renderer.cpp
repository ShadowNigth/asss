#include "cs15/renderer.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <iomanip>
#include <sstream>

namespace cs15 {

namespace {

// Crisp 5x7 bitmap font for ASCII 32..126
static const uint8_t kFont5x7[95][5] = {
    {0x00,0x00,0x00,0x00,0x00},{0x00,0x00,0x5F,0x00,0x00},{0x00,0x07,0x00,0x07,0x00},
    {0x14,0x7F,0x14,0x7F,0x14},{0x24,0x2A,0x7F,0x2A,0x12},{0x23,0x13,0x08,0x64,0x62},
    {0x36,0x49,0x55,0x22,0x50},{0x00,0x05,0x03,0x00,0x00},{0x00,0x1C,0x22,0x41,0x00},
    {0x00,0x41,0x22,0x1C,0x00},{0x14,0x08,0x3E,0x08,0x14},{0x08,0x08,0x3E,0x08,0x08},
    {0x00,0x50,0x30,0x00,0x00},{0x08,0x08,0x08,0x08,0x08},{0x00,0x60,0x60,0x00,0x00},
    {0x20,0x10,0x08,0x04,0x02},{0x3E,0x51,0x49,0x45,0x3E},{0x00,0x42,0x7F,0x40,0x00},
    {0x42,0x61,0x51,0x49,0x46},{0x21,0x41,0x45,0x4B,0x31},{0x18,0x14,0x12,0x7F,0x10},
    {0x27,0x45,0x45,0x45,0x39},{0x3C,0x4A,0x49,0x49,0x30},{0x01,0x71,0x09,0x05,0x03},
    {0x36,0x49,0x49,0x49,0x36},{0x06,0x49,0x49,0x29,0x1E},{0x00,0x36,0x36,0x00,0x00},
    {0x00,0x56,0x36,0x00,0x00},{0x08,0x14,0x22,0x41,0x00},{0x14,0x14,0x14,0x14,0x14},
    {0x00,0x41,0x22,0x14,0x08},{0x02,0x01,0x51,0x09,0x06},{0x32,0x49,0x79,0x41,0x3E},
    {0x7E,0x11,0x11,0x11,0x7E},{0x7F,0x49,0x49,0x49,0x36},{0x3E,0x41,0x41,0x41,0x22},
    {0x7F,0x41,0x41,0x22,0x1C},{0x7F,0x49,0x49,0x49,0x41},{0x7F,0x09,0x09,0x09,0x01},
    {0x3E,0x41,0x49,0x49,0x7A},{0x7F,0x08,0x08,0x08,0x7F},{0x00,0x41,0x7F,0x41,0x00},
    {0x20,0x40,0x41,0x3F,0x01},{0x7F,0x08,0x14,0x22,0x41},{0x7F,0x40,0x40,0x40,0x40},
    {0x7F,0x02,0x0C,0x02,0x7F},{0x7F,0x04,0x08,0x10,0x7F},{0x3E,0x41,0x41,0x41,0x3E},
    {0x7F,0x09,0x09,0x09,0x06},{0x3E,0x41,0x51,0x21,0x5E},{0x7F,0x09,0x19,0x29,0x46},
    {0x46,0x49,0x49,0x49,0x31},{0x01,0x01,0x7F,0x01,0x01},{0x3F,0x40,0x40,0x40,0x3F},
    {0x1F,0x20,0x40,0x20,0x1F},{0x3F,0x40,0x38,0x40,0x3F},{0x63,0x14,0x08,0x14,0x63},
    {0x07,0x08,0x70,0x08,0x07},{0x61,0x51,0x49,0x45,0x43},{0x00,0x7F,0x41,0x41,0x00},
    {0x02,0x04,0x08,0x10,0x20},{0x00,0x41,0x41,0x7F,0x00},{0x04,0x02,0x01,0x02,0x04},
    {0x40,0x40,0x40,0x40,0x40},{0x00,0x01,0x02,0x04,0x00},{0x20,0x54,0x54,0x54,0x78},
    {0x7F,0x48,0x44,0x44,0x38},{0x38,0x44,0x44,0x44,0x20},{0x38,0x44,0x44,0x48,0x7F},
    {0x38,0x54,0x54,0x54,0x18},{0x08,0x7E,0x09,0x01,0x02},{0x0C,0x52,0x52,0x52,0x3E},
    {0x7F,0x08,0x04,0x04,0x78},{0x00,0x44,0x7D,0x40,0x00},{0x20,0x40,0x44,0x3D,0x00},
    {0x7F,0x10,0x28,0x44,0x00},{0x00,0x41,0x7F,0x40,0x00},{0x7C,0x04,0x18,0x04,0x78},
    {0x7C,0x08,0x04,0x04,0x78},{0x38,0x44,0x44,0x44,0x38},{0x7C,0x14,0x14,0x14,0x08},
    {0x08,0x14,0x14,0x18,0x7C},{0x7C,0x08,0x04,0x04,0x08},{0x48,0x54,0x54,0x54,0x20},
    {0x04,0x3F,0x44,0x40,0x20},{0x3C,0x40,0x40,0x20,0x7C},{0x1C,0x20,0x40,0x20,0x1C},
    {0x3C,0x40,0x30,0x40,0x3C},{0x44,0x28,0x10,0x28,0x44},{0x0C,0x50,0x50,0x50,0x3C},
    {0x44,0x64,0x54,0x4C,0x44},{0x00,0x08,0x36,0x41,0x00},{0x00,0x00,0x7F,0x00,0x00},
    {0x00,0x41,0x36,0x08,0x00},{0x08,0x04,0x08,0x10,0x08}
};

constexpr float NEAR_Z = 2.5f;
constexpr float FOG_START = 950.0f;
constexpr float FOG_END = 3600.0f;

static inline uint8_t clampU8(int v) {
    return uint8_t(v < 0 ? 0 : (v > 255 ? 255 : v));
}

} // namespace

SoftwareRenderer::SoftwareRenderer(int width, int height) {
    resize(width, height);
}

void SoftwareRenderer::resize(int width, int height) {
    width_ = std::max(160, width);
    height_ = std::max(120, height);
    rgb_.assign(size_t(width_) * size_t(height_) * 3, 0);
    zbuf_.assign(size_t(width_) * size_t(height_), 1e30f);
    halfW_ = width_ * 0.5f;
    halfH_ = height_ * 0.5f;
}

void SoftwareRenderer::clearSky(const WorldMap& map, float pitchDeg) {
    std::fill(zbuf_.begin(), zbuf_.end(), 1e30f);

    int horizonY = int(halfH_ + std::tan(pitchDeg * DEG2RAD) * focal_);
    for (int y = 0; y < height_; ++y) {
        uint8_t r, g, b;
        if (y <= horizonY) {
            float t = clampf(float(horizonY - y) / float(height_), 0.0f, 1.0f);
            r = uint8_t(map.skyHorizon.r + (map.skyTop.r - map.skyHorizon.r) * t);
            g = uint8_t(map.skyHorizon.g + (map.skyTop.g - map.skyHorizon.g) * t);
            b = uint8_t(map.skyHorizon.b + (map.skyTop.b - map.skyHorizon.b) * t);
        } else {
            float t = clampf(float(y - horizonY) / float(height_ * 0.6f), 0.0f, 1.0f);
            r = uint8_t(map.skyHorizon.r * (1.0f - 0.35f * t));
            g = uint8_t(map.skyHorizon.g * (1.0f - 0.35f * t));
            b = uint8_t(map.skyHorizon.b * (1.0f - 0.35f * t));
        }
        uint8_t* row = rgb_.data() + size_t(y) * size_t(width_) * 3;
        for (int x = 0; x < width_; ++x) {
            row[x * 3 + 0] = r;
            row[x * 3 + 1] = g;
            row[x * 3 + 2] = b;
        }
    }
}

void SoftwareRenderer::rasterizeTexturedTri(const ScreenVert& a, const ScreenVert& c,
                                            const ScreenVert& b, const Texture2D* tex,
                                            float shade, ColorRGBA tint) {
    // Note: parameter order (a, c, b) flips CCW-in-3D (which is negative area in Y-down screen)
    // to positive area for front-facing triangles.
    const ScreenVert& v0 = a;
    const ScreenVert& v1 = b;
    const ScreenVert& v2 = c;

    // Backface cull (screen-space signed area)
    float area = (v1.x - v0.x) * (v2.y - v0.y) - (v1.y - v0.y) * (v2.x - v0.x);
    if (area <= 0.0f) return;

    int minX = std::max(0, int(std::floor(std::min({v0.x, v1.x, v2.x}))));
    int maxX = std::min(width_ - 1, int(std::ceil(std::max({v0.x, v1.x, v2.x}))));
    int minY = std::max(0, int(std::floor(std::min({v0.y, v1.y, v2.y}))));
    int maxY = std::min(height_ - 1, int(std::ceil(std::max({v0.y, v1.y, v2.y}))));
    if (minX > maxX || minY > maxY) return;

    float invArea = 1.0f / area;

    // Edge functions: area(v1,v2,p), area(v2,v0,p), area(v0,v1,p) >= 0 inside
    float e0_dx = v1.y - v2.y, e0_dy = v2.x - v1.x;
    float e1_dx = v2.y - v0.y, e1_dy = v0.x - v2.x;
    float e2_dx = v0.y - v1.y, e2_dy = v1.x - v0.x;

    float px0 = float(minX) + 0.5f;
    float py0 = float(minY) + 0.5f;

    float w0_row = (px0 - v1.x) * e0_dx + (py0 - v1.y) * e0_dy;
    float w1_row = (px0 - v2.x) * e1_dx + (py0 - v2.y) * e1_dy;
    float w2_row = (px0 - v0.x) * e2_dx + (py0 - v0.y) * e2_dy;

    const ColorRGBA* texPixels = (tex && !tex->pixels.empty()) ? tex->pixels.data() : nullptr;
    int tw = tex ? tex->width : 0;
    int th = tex ? tex->height : 0;
    bool pow2 = texPixels && ((tw & (tw - 1)) == 0) && ((th & (th - 1)) == 0);
    int twMask = tw - 1, thMask = th - 1;

    float rMul = shade * (tint.r * (1.0f / 255.0f));
    float gMul = shade * (tint.g * (1.0f / 255.0f));
    float bMul = shade * (tint.b * (1.0f / 255.0f));
    float fogInvRange = 1.0f / (FOG_END - FOG_START);

    for (int y = minY; y <= maxY; ++y) {
        float w0 = w0_row;
        float w1 = w1_row;
        float w2 = w2_row;
        size_t rowOff = size_t(y) * size_t(width_);

        for (int x = minX; x <= maxX; ++x) {
            if (w0 >= 0.0f && w1 >= 0.0f && w2 >= 0.0f) {
                float b0 = w0 * invArea;
                float b1 = w1 * invArea;
                float b2 = w2 * invArea;

                float invZ = b0 * v0.invZ + b1 * v1.invZ + b2 * v2.invZ;
                if (invZ > 1e-6f) {
                    float z = 1.0f / invZ;
                    size_t idx = rowOff + size_t(x);
                    if (z < zbuf_[idx]) {
                        float r = 180.0f, g = 180.0f, b = 180.0f;
                        if (texPixels) {
                            float u = (b0 * v0.uOverZ + b1 * v1.uOverZ + b2 * v2.uOverZ) * z;
                            float v = (b0 * v0.vOverZ + b1 * v1.vOverZ + b2 * v2.vOverZ) * z;
                            int tx, ty;
                            if (pow2) {
                                tx = int(std::floor(u * float(tw))) & twMask;
                                ty = int(std::floor(v * float(th))) & thMask;
                            } else {
                                tx = int(std::floor((u - std::floor(u)) * float(tw))) % tw;
                                ty = int(std::floor((v - std::floor(v)) * float(th))) % th;
                                if (tx < 0) tx += tw;
                                if (ty < 0) ty += th;
                            }
                            ColorRGBA tc = texPixels[size_t(ty) * size_t(tw) + size_t(tx)];
                            if (tc.a < 128) {
                                w0 += e0_dx; w1 += e1_dx; w2 += e2_dx;
                                continue;
                            }
                            r = tc.r * rMul;
                            g = tc.g * gMul;
                            b = tc.b * bMul;
                        } else {
                            r = 190.0f * rMul;
                            g = 190.0f * gMul;
                            b = 190.0f * bMul;
                        }

                        zbuf_[idx] = z;
                        if (z > FOG_START) {
                            float fog = clampf((z - FOG_START) * fogInvRange, 0.0f, 0.85f);
                            r += (fogColor_.r - r) * fog;
                            g += (fogColor_.g - g) * fog;
                            b += (fogColor_.b - b) * fog;
                        }
                        uint8_t* dst = rgb_.data() + idx * 3;
                        dst[0] = clampU8(int(r));
                        dst[1] = clampU8(int(g));
                        dst[2] = clampU8(int(b));
                    }
                }
            }
            w0 += e0_dx;
            w1 += e1_dx;
            w2 += e2_dx;
        }
        w0_row += e0_dy;
        w1_row += e1_dy;
        w2_row += e2_dy;
    }
}

void SoftwareRenderer::rasterizeSolidTri(const ScreenVert& a, const ScreenVert& c,
                                         const ScreenVert& b, ColorRGBA col) {
    const ScreenVert& v0 = a;
    const ScreenVert& v1 = b;
    const ScreenVert& v2 = c;

    float area = (v1.x - v0.x) * (v2.y - v0.y) - (v1.y - v0.y) * (v2.x - v0.x);
    if (area <= 0.0f) return;

    int minX = std::max(0, int(std::floor(std::min({v0.x, v1.x, v2.x}))));
    int maxX = std::min(width_ - 1, int(std::ceil(std::max({v0.x, v1.x, v2.x}))));
    int minY = std::max(0, int(std::floor(std::min({v0.y, v1.y, v2.y}))));
    int maxY = std::min(height_ - 1, int(std::ceil(std::max({v0.y, v1.y, v2.y}))));
    if (minX > maxX || minY > maxY) return;

    float invArea = 1.0f / area;
    float e0_dx = v1.y - v2.y, e0_dy = v2.x - v1.x;
    float e1_dx = v2.y - v0.y, e1_dy = v0.x - v2.x;
    float e2_dx = v0.y - v1.y, e2_dy = v1.x - v0.x;

    float px0 = float(minX) + 0.5f;
    float py0 = float(minY) + 0.5f;
    float w0_row = (px0 - v1.x) * e0_dx + (py0 - v1.y) * e0_dy;
    float w1_row = (px0 - v2.x) * e1_dx + (py0 - v2.y) * e1_dy;
    float w2_row = (px0 - v0.x) * e2_dx + (py0 - v0.y) * e2_dy;

    for (int y = minY; y <= maxY; ++y) {
        float w0 = w0_row, w1 = w1_row, w2 = w2_row;
        size_t rowOff = size_t(y) * size_t(width_);
        for (int x = minX; x <= maxX; ++x) {
            if (w0 >= 0.0f && w1 >= 0.0f && w2 >= 0.0f) {
                float invZ = (w0 * v0.invZ + w1 * v1.invZ + w2 * v2.invZ) * invArea;
                if (invZ > 1e-6f) {
                    float z = 1.0f / invZ;
                    size_t idx = rowOff + size_t(x);
                    if (z < zbuf_[idx]) {
                        zbuf_[idx] = z;
                        uint8_t* dst = rgb_.data() + idx * 3;
                        dst[0] = col.r;
                        dst[1] = col.g;
                        dst[2] = col.b;
                    }
                }
            }
            w0 += e0_dx; w1 += e1_dx; w2 += e2_dx;
        }
        w0_row += e0_dy; w1_row += e1_dy; w2_row += e2_dy;
    }
}

void SoftwareRenderer::drawTriangleWorld(const Vec3& p0, const Vec3& p1, const Vec3& p2,
                                         const Vec2& uv0, const Vec2& uv1, const Vec2& uv2,
                                         const Texture2D* tex, float shade, ColorRGBA tint) {
    auto toCam = [&](const Vec3& p) -> Vec3 {
        Vec3 rel = p - camPos_;
        return {rel.dot(camBasis_.right), rel.dot(camBasis_.up), rel.dot(camBasis_.forward)};
    };

    CamVert in[3] = {{toCam(p0), uv0}, {toCam(p1), uv1}, {toCam(p2), uv2}};
    if (in[0].cam.z < NEAR_Z && in[1].cam.z < NEAR_Z && in[2].cam.z < NEAR_Z) return;

    // Fast 4-plane view frustum rejection (huge speedup for 10,000+ triangle real GoldSrc BSP maps)
    float tanH = halfW_ / focal_;
    float tanV = halfH_ / focal_;
    if (in[0].cam.x < -in[0].cam.z * tanH && in[1].cam.x < -in[1].cam.z * tanH && in[2].cam.x < -in[2].cam.z * tanH) return;
    if (in[0].cam.x >  in[0].cam.z * tanH && in[1].cam.x >  in[1].cam.z * tanH && in[2].cam.x >  in[2].cam.z * tanH) return;
    if (in[0].cam.y < -in[0].cam.z * tanV && in[1].cam.y < -in[1].cam.z * tanV && in[2].cam.y < -in[2].cam.z * tanV) return;
    if (in[0].cam.y >  in[0].cam.z * tanV && in[1].cam.y >  in[1].cam.z * tanV && in[2].cam.y >  in[2].cam.z * tanV) return;

    // Sutherland-Hodgman clip against near plane z >= NEAR_Z
    CamVert clipped[4];
    int outCount = 0;
    for (int i = 0; i < 3; ++i) {
        const CamVert& a = in[i];
        const CamVert& b = in[(i + 1) % 3];
        bool aIn = a.cam.z >= NEAR_Z;
        bool bIn = b.cam.z >= NEAR_Z;
        if (aIn) clipped[outCount++] = a;
        if (aIn != bIn) {
            float t = (NEAR_Z - a.cam.z) / (b.cam.z - a.cam.z);
            clipped[outCount++] = {
                a.cam + (b.cam - a.cam) * t,
                a.uv + (b.uv - a.uv) * t
            };
        }
    }
    if (outCount < 3) return;

    auto project = [&](const CamVert& cv) -> ScreenVert {
        float invZ = 1.0f / cv.cam.z;
        return {
            halfW_ + cv.cam.x * focal_ * invZ,
            halfH_ - cv.cam.y * focal_ * invZ,
            invZ,
            cv.uv.x * invZ,
            cv.uv.y * invZ
        };
    };

    ScreenVert sv0 = project(clipped[0]);
    ScreenVert sv1 = project(clipped[1]);
    ScreenVert sv2 = project(clipped[2]);
    rasterizeTexturedTri(sv0, sv1, sv2, tex, shade, tint);
    if (outCount == 4) {
        ScreenVert sv3 = project(clipped[3]);
        rasterizeTexturedTri(sv0, sv2, sv3, tex, shade, tint);
    }
}

void SoftwareRenderer::drawSolidTriangleWorld(const Vec3& p0, const Vec3& p1, const Vec3& p2,
                                              ColorRGBA color) {
    auto toCam = [&](const Vec3& p) -> Vec3 {
        Vec3 rel = p - camPos_;
        return {rel.dot(camBasis_.right), rel.dot(camBasis_.up), rel.dot(camBasis_.forward)};
    };

    Vec3 in[3] = {toCam(p0), toCam(p1), toCam(p2)};
    if (in[0].z < NEAR_Z && in[1].z < NEAR_Z && in[2].z < NEAR_Z) return;

    Vec3 clipped[4];
    int outCount = 0;
    for (int i = 0; i < 3; ++i) {
        const Vec3& a = in[i];
        const Vec3& b = in[(i + 1) % 3];
        bool aIn = a.z >= NEAR_Z;
        bool bIn = b.z >= NEAR_Z;
        if (aIn) clipped[outCount++] = a;
        if (aIn != bIn) {
            float t = (NEAR_Z - a.z) / (b.z - a.z);
            clipped[outCount++] = a + (b - a) * t;
        }
    }
    if (outCount < 3) return;

    auto project = [&](const Vec3& cv) -> ScreenVert {
        float invZ = 1.0f / cv.z;
        return {halfW_ + cv.x * focal_ * invZ, halfH_ - cv.y * focal_ * invZ, invZ, 0, 0};
    };

    ScreenVert sv0 = project(clipped[0]);
    ScreenVert sv1 = project(clipped[1]);
    ScreenVert sv2 = project(clipped[2]);
    rasterizeSolidTri(sv0, sv1, sv2, color);
    if (outCount == 4) {
        ScreenVert sv3 = project(clipped[3]);
        rasterizeSolidTri(sv0, sv2, sv3, color);
    }
}

void SoftwareRenderer::drawOrientedBox(const Vec3& c, const Vec3& hsIn,
                                       const Vec3& axIn, const Vec3& ayIn, const Vec3& az,
                                       ColorRGBA base, bool isViewmodel) {
    // Ensure right-handed orthonormal basis so outward faces are always CCW
    Vec3 ax = axIn, ay = ayIn, hs = hsIn;
    if (ax.cross(ay).dot(az) < 0.0f) {
        std::swap(ax, ay);
        std::swap(hs.x, hs.y);
    }
    Vec3 dx = ax * hs.x;
    Vec3 dy = ay * hs.y;
    Vec3 dz = az * hs.z;

    Vec3 v[8] = {
        c - dx - dy - dz, c + dx - dy - dz, c + dx + dy - dz, c - dx + dy - dz,
        c - dx - dy + dz, c + dx - dy + dz, c + dx + dy + dz, c - dx + dy + dz
    };

    static const int faces[6][4] = {
        {4, 5, 6, 7}, // +Z
        {3, 2, 1, 0}, // -Z
        {1, 2, 6, 5}, // +X
        {3, 0, 4, 7}, // -X
        {2, 3, 7, 6}, // +Y
        {0, 1, 5, 4}  // -Y
    };
    Vec3 norms[6] = {az, -az, ax, -ax, ay, -ay};
    Vec3 sun = isViewmodel ? (camBasis_.up * 0.7f - camBasis_.forward * 0.5f + camBasis_.right * 0.3f).normalized()
                           : sunDir_.normalized();

    for (int f = 0; f < 6; ++f) {
        float ndl = std::max(0.0f, norms[f].dot(sun));
        float sh = clampf(0.46f + 0.54f * ndl, 0.35f, 1.0f);
        ColorRGBA fc{clampU8(int(base.r * sh)), clampU8(int(base.g * sh)), clampU8(int(base.b * sh)), 255};
        drawSolidTriangleWorld(v[faces[f][0]], v[faces[f][1]], v[faces[f][2]], fc);
        drawSolidTriangleWorld(v[faces[f][0]], v[faces[f][2]], v[faces[f][3]], fc);
    }
}

void SoftwareRenderer::drawLine3D(const Vec3& a, const Vec3& b, ColorRGBA col) {
    auto toCam = [&](const Vec3& p) -> Vec3 {
        Vec3 rel = p - camPos_;
        return {rel.dot(camBasis_.right), rel.dot(camBasis_.up), rel.dot(camBasis_.forward)};
    };
    Vec3 ca = toCam(a), cb = toCam(b);
    if (ca.z < NEAR_Z && cb.z < NEAR_Z) return;
    if (ca.z < NEAR_Z) ca = ca + (cb - ca) * ((NEAR_Z - ca.z) / (cb.z - ca.z));
    if (cb.z < NEAR_Z) cb = cb + (ca - cb) * ((NEAR_Z - cb.z) / (ca.z - cb.z));

    int x0 = int(halfW_ + ca.x * focal_ / ca.z);
    int y0 = int(halfH_ - ca.y * focal_ / ca.z);
    int x1 = int(halfW_ + cb.x * focal_ / cb.z);
    int y1 = int(halfH_ - cb.y * focal_ / cb.z);
    drawLine2D(x0, y0, x1, y1, col, 0.9f);
}

void SoftwareRenderer::drawBillboard(const Vec3& worldPos, float worldRadius,
                                     ColorRGBA col, float alpha) {
    Vec3 rel = worldPos - camPos_;
    float cz = rel.dot(camBasis_.forward);
    if (cz < NEAR_Z) return;
    float cx = rel.dot(camBasis_.right);
    float cy = rel.dot(camBasis_.up);

    int sx = int(halfW_ + cx * focal_ / cz);
    int sy = int(halfH_ - cy * focal_ / cz);
    int sr = std::max(1, int(worldRadius * focal_ / cz));
    sr = std::min(sr, height_);

    int x0 = std::max(0, sx - sr), x1 = std::min(width_ - 1, sx + sr);
    int y0 = std::max(0, sy - sr), y1 = std::min(height_ - 1, sy + sr);
    int r2 = sr * sr;

    for (int y = y0; y <= y1; ++y) {
        int dy = y - sy;
        size_t rowOff = size_t(y) * size_t(width_);
        for (int x = x0; x <= x1; ++x) {
            int dx = x - sx;
            int d2 = dx * dx + dy * dy;
            if (d2 <= r2) {
                size_t idx = rowOff + size_t(x);
                if (cz < zbuf_[idx]) {
                    float falloff = 1.0f - std::sqrt(float(d2)) / float(sr + 1);
                    putPixelBlend(x, y, col, alpha * falloff);
                }
            }
        }
    }
}

void SoftwareRenderer::drawWorld(const Game& game) {
    const auto& map = game.map();
    for (const auto& tri : map.triangles) {
        // Quick back-face cull in 3D before projecting!
        if ((tri.v0 - camPos_).dot(tri.normal) >= 0.0f) continue;

        const Texture2D* tex = (tri.texId >= 0 && size_t(tri.texId) < map.textures.size())
                               ? &map.textures[size_t(tri.texId)] : nullptr;
        drawTriangleWorld(tri.v0, tri.v1, tri.v2, tri.uv0, tri.uv1, tri.uv2,
                          tex, tri.shade, tri.tint);
    }
}

void SoftwareRenderer::drawStudioModel(const MdlFile& mdl, int seqIndex, float frame,
                                       const Vec3& origin, const Vec3& axisFwd,
                                       const Vec3& axisLeft, const Vec3& axisUp,
                                       bool isViewmodel, int bodyMask,
                                       const MdlFile* parentMdl,
                                       const std::vector<Mat3x4>* parentBones,
                                       std::vector<Mat3x4>* outBones) {
    if (mdl.bones.empty() || mdl.bodyParts.empty()) return;

    std::vector<Mat3x4> bones;
    mdl.computeBoneMatrices(seqIndex, frame, bones, parentMdl, parentBones);
    if (outBones) *outBones = bones;

    Vec3 lightDir = isViewmodel
        ? (camBasis_.up * 0.65f - camBasis_.forward * 0.55f + camBasis_.right * 0.30f).normalized()
        : sunDir_.normalized();

    auto toWorld = [&](const Vec3& p) -> Vec3 {
        return origin + axisFwd * p.x + axisLeft * p.y + axisUp * p.z;
    };

    std::vector<Vec3> xformVerts;

    for (size_t bpi = 0; bpi < mdl.bodyParts.size(); ++bpi) {
        const auto& bp = mdl.bodyParts[bpi];
        if (bp.subModels.empty()) continue;

        // Bodypart 0 = main body; bodypart 1 (e.g. backpack/defuse kit) controlled by bodyMask bit
        size_t subIdx = 0;
        if (bpi == 1 && bp.subModels.size() > 1) {
            subIdx = (bodyMask & 2) ? 1 : 0;
        }
        const auto& sm = bp.subModels[subIdx];
        if (sm.verts.empty() || sm.tris.empty()) continue;

        xformVerts.resize(sm.verts.size());
        for (size_t vi = 0; vi < sm.verts.size(); ++vi) {
            uint8_t bi = sm.vertBones[vi];
            Vec3 mv = (bi < bones.size()) ? bones[bi].transformPoint(sm.verts[vi]) : sm.verts[vi];
            xformVerts[vi] = toWorld(mv);
        }

        for (const auto& tri : sm.tris) {
            const Vec3& p0 = xformVerts[tri.v[0]];
            const Vec3& p1 = xformVerts[tri.v[1]];
            const Vec3& p2 = xformVerts[tri.v[2]];

            // Geometric face normal in world space for fast 3D backface cull & lighting
            Vec3 fn = (p1 - p0).cross(p2 - p0);
            float fnLenSq = fn.lengthSq();
            if (fnLenSq < 1e-8f) continue;
            if ((p0 - camPos_).dot(fn) >= 0.0f) continue;

            Vec3 n = fn / std::sqrt(fnLenSq);
            float ndl = std::max(0.0f, n.dot(lightDir));
            float shade = clampf((isViewmodel ? 0.56f : 0.48f) + 0.50f * ndl, 0.36f, 1.0f);

            const Texture2D* tex = (tri.texIndex >= 0 && size_t(tri.texIndex) < mdl.textures.size())
                                   ? &mdl.textures[size_t(tri.texIndex)] : nullptr;
            drawTriangleWorld(p0, p1, p2, tri.uv[0], tri.uv[1], tri.uv[2],
                              tex, shade, {255, 255, 255, 255});
        }
    }
}

void SoftwareRenderer::drawPlayersAndEntities(const Game& game) {
    const Player& viewer = game.viewPlayer();

    // Draw all other players (real CS 1.5 StudioMDL agent + p_*.mdl weapon when available, else procedural 3D)
    for (const auto& p : game.players()) {
        if (p.id == viewer.id) continue;
        if (p.team == Team::Spectator) continue;
        if (!p.alive && p.deathTimer > 6.0f) continue;

        // Fast behind-camera cull
        if ((p.pos + Vec3{0, 0, 36.0f} - camPos_).dot(camBasis_.forward) < -56.0f) continue;

        float yr = p.yaw * DEG2RAD;
        Vec3 fwd{std::cos(yr), std::sin(yr), 0.0f};
        Vec3 rgt{std::sin(yr), -std::cos(yr), 0.0f};
        Vec3 left{-std::sin(yr), std::cos(yr), 0.0f};
        Vec3 up{0.0f, 0.0f, 1.0f};

        if (const MdlFile* pm = game.models().playerModel(p.team, p.modelClass, p.isVIP)) {
            int seqIdx = 1;
            float animFrame = 0.0f;
            if (!p.alive) {
                seqIdx = pm->findSequence("death1", pm->findSequence("die", 1));
                const auto& seq = pm->sequences[size_t(seqIdx)];
                animFrame = std::min(float(std::max(1, seq.numFrames) - 1), p.deathTimer * std::max(10.0f, seq.fps));
            } else if (!p.onGround) {
                seqIdx = pm->findSequence("jump", 1);
                const auto& seq = pm->sequences[size_t(seqIdx)];
                animFrame = std::fmod(game.time() * std::max(10.0f, seq.fps), float(std::max(1, seq.numFrames)));
            } else if (p.crouching) {
                seqIdx = (p.vel.length2D() > 18.0f)
                    ? pm->findSequence("crouchrun", pm->findSequence("crouch", 2))
                    : pm->findSequence("crouch_idle", pm->findSequence("crouch", 2));
                const auto& seq = pm->sequences[size_t(seqIdx)];
                animFrame = std::fmod(game.time() * std::max(10.0f, seq.fps), float(std::max(1, seq.numFrames)));
            } else if (p.vel.length2D() > 125.0f) {
                seqIdx = pm->findSequence("run", 4);
                const auto& seq = pm->sequences[size_t(seqIdx)];
                animFrame = std::fmod(game.time() * std::max(15.0f, seq.fps), float(std::max(1, seq.numFrames)));
            } else if (p.vel.length2D() > 18.0f) {
                seqIdx = pm->findSequence("walk", 3);
                const auto& seq = pm->sequences[size_t(seqIdx)];
                animFrame = std::fmod(game.time() * std::max(15.0f, seq.fps), float(std::max(1, seq.numFrames)));
            } else {
                seqIdx = pm->findSequence("idle1", 1);
                const auto& seq = pm->sequences[size_t(seqIdx)];
                animFrame = std::fmod(game.time() * std::max(10.0f, seq.fps), float(std::max(1, seq.numFrames)));
            }

            float zOff = p.crouching ? 22.0f : 36.7f;
            int bodyMask = (p.hasDefuseKit || p.hasC4) ? 3 : 1;
            std::vector<Mat3x4> agentBones;
            drawStudioModel(*pm, seqIdx, animFrame, p.pos + Vec3{0, 0, zOff},
                            fwd, left, up, false, bodyMask, nullptr, nullptr, &agentBones);

            // Render real 3rd-person weapon (p_*.mdl) bone-merged into the agent's hands!
            if (p.alive) {
                if (const MdlFile* pWep = game.models().worldWeaponModel(p.activeWeaponId())) {
                    drawStudioModel(*pWep, 0, 0.0f, p.pos + Vec3{0, 0, zOff},
                                    fwd, left, up, false, 1, pm, &agentBones, nullptr);
                }
            }
            continue;
        }

        // Procedural fallback when .mdl assets are not installed
        ColorRGBA uniform, vest, skin{218, 178, 146, 255}, headGear;
        if (p.isVIP) {
            uniform = {230, 232, 236, 255};
            vest = {45, 58, 92, 255};
            headGear = {65, 50, 38, 255};
        } else if (p.team == Team::CounterTerrorist) {
            uniform = {44, 62, 92, 255};
            vest    = {34, 42, 52, 255};
            headGear = {38, 52, 68, 255};
        } else {
            uniform = {112, 102, 74, 255};
            vest    = {68, 62, 48, 255};
            headGear = {145, 42, 34, 255};
        }

        if (!p.alive) {
            drawOrientedBox(p.pos + Vec3{0, 0, 7}, {26, 12, 6}, fwd, rgt, up, uniform);
            drawOrientedBox(p.pos + fwd * 30.0f + Vec3{0, 0, 6}, {7, 7, 6}, fwd, rgt, up, headGear);
            continue;
        }

        float scaleH = p.height / PLAYER_STAND_HEIGHT;
        float swing = std::sin(p.walkCycle) * 7.0f * clampf(p.vel.length2D() / 160.0f, 0.0f, 1.0f);

        drawOrientedBox(p.pos + rgt * -6.0f + fwd * swing + Vec3{0, 0, 15.0f * scaleH},
                        {5.0f, 4.8f, 15.0f * scaleH}, fwd, rgt, up, uniform);
        drawOrientedBox(p.pos + rgt * 6.0f - fwd * swing + Vec3{0, 0, 15.0f * scaleH},
                        {5.0f, 4.8f, 15.0f * scaleH}, fwd, rgt, up, uniform);
        drawOrientedBox(p.pos + Vec3{0, 0, 42.0f * scaleH},
                        {8.5f, 12.5f, 14.0f * scaleH}, fwd, rgt, up, vest);
        drawOrientedBox(p.pos + rgt * -14.0f + fwd * 4.0f + Vec3{0, 0, 43.0f * scaleH},
                        {8.0f, 3.8f, 4.2f}, fwd, rgt, up, uniform);
        drawOrientedBox(p.pos + rgt * 14.0f + fwd * 6.0f + Vec3{0, 0, 43.0f * scaleH},
                        {9.0f, 3.8f, 4.2f}, fwd, rgt, up, uniform);
        drawOrientedBox(p.pos + Vec3{0, 0, 63.0f * scaleH},
                        {6.5f, 6.2f, 6.8f}, fwd, rgt, up, skin);
        drawOrientedBox(p.pos + Vec3{0, 0, 67.5f * scaleH},
                        {7.2f, 6.8f, 3.6f}, fwd, rgt, up, headGear);
        drawOrientedBox(p.pos + fwd * 18.0f + rgt * 5.0f + Vec3{0, 0, 45.0f * scaleH},
                        {14.0f, 2.0f, 2.5f}, fwd, rgt, up, {42, 44, 48, 255});
    }

    // Draw Hostages (real hostage.mdl when loaded!)
    for (const auto& h : game.hostages()) {
        if (!h.alive || h.rescued) continue;
        float yr = h.yaw * DEG2RAD;
        Vec3 fwd{std::cos(yr), std::sin(yr), 0.0f};
        Vec3 rgt{std::sin(yr), -std::cos(yr), 0.0f};
        Vec3 left{-std::sin(yr), std::cos(yr), 0.0f};
        Vec3 up{0, 0, 1};
        if (const MdlFile* hm = game.models().hostageModel()) {
            int seqIdx = (h.followingPlayerId >= 0) ? hm->findSequence("walk", 0) : hm->findSequence("idle", 0);
            const auto& seq = hm->sequences[size_t(std::max(0, seqIdx))];
            float frame = std::fmod(game.time() * std::max(10.0f, seq.fps), float(std::max(1, seq.numFrames)));
            drawStudioModel(*hm, seqIdx, frame, h.pos + Vec3{0, 0, 2.0f}, fwd, left, up, false);
        } else {
            drawOrientedBox(h.pos + Vec3{0, 0, 16}, {7, 9, 16}, fwd, rgt, up, {72, 74, 82, 255});
            drawOrientedBox(h.pos + Vec3{0, 0, 44}, {8, 11, 14}, fwd, rgt, up, {218, 138, 48, 255});
            drawOrientedBox(h.pos + Vec3{0, 0, 63}, {6, 6, 6.5f}, fwd, rgt, up, {225, 185, 152, 255});
        }
    }

    // Draw Planted C4 (with blinking red LED!)
    if (game.bomb().planted && !game.bomb().exploded) {
        Vec3 bp = game.bomb().pos;
        if (const MdlFile* c4m = game.models().worldWeaponModel(WeaponId::C4)) {
            drawStudioModel(*c4m, 0, 0.0f, bp + Vec3{0, 0, 2.0f}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}, false);
        } else {
            drawOrientedBox(bp + Vec3{0, 0, 3}, {7, 5, 3}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {135, 125, 92, 255});
        }
        bool blink = std::fmod(game.time() * 4.0f, 1.0f) < 0.4f;
        if (blink) {
            drawBillboard(bp + Vec3{0, 0, 7}, 9.0f, {255, 35, 25, 255}, 0.95f);
        }
    }

    // Draw Dropped Weapons
    for (const auto& dw : game.droppedWeapons()) {
        if (const MdlFile* wm = game.models().worldWeaponModel(dw.id)) {
            drawStudioModel(*wm, 0, 0.0f, dw.pos, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}, false);
        } else {
            ColorRGBA col = dw.isC4 ? ColorRGBA{220, 60, 40, 255} : ColorRGBA{55, 58, 64, 255};
            drawOrientedBox(dw.pos, {12, 3, 3}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}, col);
        }
    }

    // Draw Flying Grenades
    for (const auto& g : game.grenades()) {
        ColorRGBA gc = (g.type == WeaponId::HEGrenade) ? ColorRGBA{75, 105, 62, 255}
                     : (g.type == WeaponId::Flashbang ? ColorRGBA{175, 182, 195, 255}
                                                      : ColorRGBA{120, 125, 130, 255});
        drawOrientedBox(g.pos, {3.5f, 3.5f, 4.5f}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}, gc);
    }

    // Draw Tracers
    for (const auto& tr : game.tracers()) {
        drawLine3D(tr.start, tr.end, tr.color);
    }

    // Draw Particles
    for (const auto& pt : game.particles()) {
        float a = clampf(pt.life / pt.maxLife, 0.0f, 1.0f);
        drawBillboard(pt.pos, pt.size, pt.color, a);
    }

    // Draw Volumetric Smoke Clouds
    for (const auto& sm : game.smokes()) {
        float grow = clampf(sm.age * 1.4f, 0.2f, 1.0f);
        float fade = clampf(sm.life * 0.4f, 0.0f, 0.88f);
        drawBillboard(sm.pos, sm.radius * grow, {188, 192, 196, 255}, fade);
        drawBillboard(sm.pos + Vec3{36, 24, 18}, sm.radius * 0.72f * grow, {178, 182, 186, 255}, fade * 0.85f);
        drawBillboard(sm.pos + Vec3{-32, -26, 22}, sm.radius * 0.70f * grow, {195, 198, 202, 255}, fade * 0.85f);
    }
}

void SoftwareRenderer::drawViewmodel(const Game& game) {
    const Player& p = game.viewPlayer();
    if (!p.alive || p.zoomLevel > 0) return;

    WeaponId wid = p.activeWeaponId();
    if (wid == WeaponId::None) return;

    // Clear Z-buffer for foreground weapon pass so weapon never clips into walls
    std::fill(zbuf_.begin(), zbuf_.end(), 1e30f);

    float spd = clampf(p.vel.length2D() / 220.0f, 0.0f, 1.0f);
    float bobX = std::sin(p.walkCycle) * 0.55f * spd;
    float bobY = std::fabs(std::cos(p.walkCycle)) * 0.45f * spd;
    float kick = p.viewKickBack * 2.2f;
    float reloadDip = p.reloading ? std::sin(p.reloadTimer * 4.5f) * 2.5f - 2.2f : 0.0f;

    Vec3 f = camBasis_.forward;
    Vec3 r = camBasis_.right;
    Vec3 u = camBasis_.up;

    // Render authentic CS 1.5 GoldSrc v_<weapon>.mdl viewmodel with full skeletal animation when loaded!
    if (const MdlFile* vm = game.models().viewModel(wid)) {
        const auto* wi = p.activeWeaponInst();
        bool hasSil = getWeaponSpec(wid).hasSilencer;
        bool sil = wi && wi->silenced;

        auto pickSeq = [&]() -> int {
            if (hasSil) {
                if (p.vmAnim == ViewAnim::SilencerAdd) return vm->findSequence("add_silencer", 0);
                if (p.vmAnim == ViewAnim::SilencerRemove) return vm->findSequence("detach_silencer", 0);
                if (p.vmAnim == ViewAnim::Reload) return sil ? vm->findSequence("reload", 0) : vm->findSequence("reload_unsil", vm->findSequence("reload", 0));
                if (p.vmAnim == ViewAnim::Shoot) return sil ? vm->findSequence("shoot1", 1) : vm->findSequence("shoot1_unsil", vm->findSequence("shoot1", 1));
                if (p.vmAnim == ViewAnim::Draw) return sil ? vm->findSequence("draw", 0) : vm->findSequence("draw_unsil", vm->findSequence("draw", 0));
                return sil ? vm->findSequence("idle", 0) : vm->findSequence("idle_unsil", vm->findSequence("idle", 0));
            }
            if (p.vmAnim == ViewAnim::Reload) return vm->findSequence("reload", 0);
            if (p.vmAnim == ViewAnim::Shoot) {
                int s = vm->findSequence("shoot1", -1);
                if (s < 0) s = vm->findSequence("fire", -1);
                if (s < 0) s = vm->findSequence("midslash1", 0);
                return s;
            }
            if (p.vmAnim == ViewAnim::Draw) return vm->findSequence("draw", 0);
            return vm->findSequence("idle1", vm->findSequence("idle", 0));
        };

        int seqIdx = pickSeq();
        float animFrame = 0.0f;
        if (seqIdx >= 0 && size_t(seqIdx) < vm->sequences.size()) {
            const auto& seq = vm->sequences[size_t(seqIdx)];
            float rawFrame = p.vmAnimTime * std::max(12.0f, seq.fps);
            if (p.vmAnim != ViewAnim::Idle && rawFrame >= float(std::max(1, seq.numFrames))) {
                // Transition smoothly back to idle once one-shot animation completes
                seqIdx = hasSil
                    ? (sil ? vm->findSequence("idle", 0) : vm->findSequence("idle_unsil", vm->findSequence("idle", 0)))
                    : vm->findSequence("idle1", vm->findSequence("idle", 0));
                const auto& idleSeq = vm->sequences[size_t(std::max(0, seqIdx))];
                animFrame = std::fmod(game.time() * std::max(10.0f, idleSeq.fps), float(std::max(1, idleSeq.numFrames)));
            } else {
                animFrame = std::fmod(rawFrame, float(std::max(1, seq.numFrames)));
            }
        }

        // GoldSrc viewmodel space: +X forward, +Y left (-right), +Z up
        Vec3 vmOrigin = camPos_ + f * (2.2f - kick * 0.35f) + r * (bobX * 0.65f) + u * (-bobY * 0.65f - 0.5f);
        drawStudioModel(*vm, seqIdx, animFrame, vmOrigin, f, -r, u, true);

        if (p.muzzleFlashTimer > 0.0f) {
            Vec3 muzzle = camPos_ + f * 20.0f + r * 4.5f - u * 3.0f;
            drawBillboard(muzzle, 3.8f, {255, 225, 110, 255}, 0.90f);
            drawBillboard(muzzle, 2.0f, {255, 255, 225, 255}, 0.96f);
        }
        return;
    }

    Vec3 base = camPos_ + f * (13.5f - kick) + r * (5.2f + bobX) + u * (-5.2f - bobY + reloadDip);
    ColorRGBA metal{58, 62, 68, 255};
    ColorRGBA darkMetal{36, 38, 42, 255};
    ColorRGBA wood{138, 86, 44, 255};
    ColorRGBA glove{46, 52, 44, 255};

    // Supporting hand/glove
    drawOrientedBox(base - f * 2.5f - u * 1.6f, {2.0f, 1.8f, 1.6f}, f, r, u, glove, true);

    if (wid == WeaponId::Knife) {
        drawOrientedBox(base + f * 3.0f, {3.8f, 0.25f, 0.85f}, f, r, u, {195, 202, 212, 255}, true);
        drawOrientedBox(base - f * 1.2f, {1.8f, 0.55f, 0.75f}, f, r, u, darkMetal, true);
    } else if (wid == WeaponId::C4) {
        drawOrientedBox(base + f * 1.0f, {2.8f, 2.2f, 1.2f}, f, r, u, {148, 136, 100, 255}, true);
        ColorRGBA led = (std::fmod(game.time() * 5.0f, 1.0f) < 0.5f) ? ColorRGBA{255, 40, 30, 255} : ColorRGBA{90, 20, 20, 255};
        drawOrientedBox(base + f * 1.4f + u * 1.3f, {0.5f, 0.5f, 0.3f}, f, r, u, led, true);
    } else if (wid == WeaponId::HEGrenade || wid == WeaponId::Flashbang || wid == WeaponId::SmokeGrenade) {
        ColorRGBA gc = (wid == WeaponId::HEGrenade) ? ColorRGBA{75, 110, 62, 255}
                     : (wid == WeaponId::Flashbang ? ColorRGBA{175, 185, 198, 255}
                                                   : ColorRGBA{115, 120, 128, 255});
        drawOrientedBox(base + f * 1.5f, {1.5f, 1.5f, 2.1f}, f, r, u, gc, true);
    } else if (wid == WeaponId::AK47) {
        // Iconic AK-47 wood handguard + receiver + curved magazine + barrel
        drawOrientedBox(base + f * 1.0f, {4.5f, 0.85f, 1.15f}, f, r, u, darkMetal, true);
        drawOrientedBox(base + f * 6.2f, {3.0f, 0.78f, 0.95f}, f, r, u, wood, true);
        drawOrientedBox(base + f * 10.8f, {3.2f, 0.35f, 0.40f}, f, r, u, metal, true);
        drawOrientedBox(base + f * 3.8f - u * 2.2f, {1.1f, 0.55f, 2.0f}, f, r, u, {125, 72, 36, 255}, true);
    } else if (wid == WeaponId::M4A1) {
        // M4A1 receiver + carry handle + rail + barrel (+ optional silencer!)
        drawOrientedBox(base + f * 1.0f, {4.6f, 0.85f, 1.2f}, f, r, u, darkMetal, true);
        drawOrientedBox(base + f * 1.2f + u * 1.5f, {2.8f, 0.45f, 0.45f}, f, r, u, darkMetal, true);
        drawOrientedBox(base + f * 6.8f, {3.2f, 0.65f, 0.72f}, f, r, u, metal, true);
        bool sil = p.activeWeaponInst() && p.activeWeaponInst()->silenced;
        drawOrientedBox(base + f * (sil ? 12.2f : 10.6f), {sil ? 3.8f : 2.6f, sil ? 0.58f : 0.32f, sil ? 0.58f : 0.32f},
                        f, r, u, sil ? ColorRGBA{42, 44, 48, 255} : metal, true);
    } else if (wid == WeaponId::AWP || wid == WeaponId::Scout) {
        ColorRGBA body = (wid == WeaponId::AWP) ? ColorRGBA{62, 86, 56, 255} : ColorRGBA{92, 96, 102, 255};
        drawOrientedBox(base + f * 1.5f, {5.5f, 0.85f, 1.1f}, f, r, u, body, true);
        drawOrientedBox(base + f * 2.0f + u * 1.7f, {3.2f, 0.55f, 0.55f}, f, r, u, darkMetal, true);
        drawOrientedBox(base + f * 10.5f, {5.0f, 0.36f, 0.36f}, f, r, u, darkMetal, true);
    } else if (getWeaponSpec(wid).slot == WeaponSlot::Secondary) {
        // Pistol slide + frame (+ silencer on USP)
        ColorRGBA slide = (wid == WeaponId::Deagle) ? ColorRGBA{175, 180, 188, 255} : metal;
        drawOrientedBox(base + f * 2.2f, {3.2f, 0.62f, 0.85f}, f, r, u, slide, true);
        drawOrientedBox(base + f * 0.4f - u * 1.3f, {0.9f, 0.52f, 1.3f}, f, r, u, darkMetal, true);
        if (p.activeWeaponInst() && p.activeWeaponInst()->silenced) {
            drawOrientedBox(base + f * 7.2f, {2.6f, 0.42f, 0.42f}, f, r, u, darkMetal, true);
        }
    } else {
        // SMG / Shotgun / M249
        drawOrientedBox(base + f * 2.0f, {5.0f, 0.85f, 1.1f}, f, r, u, metal, true);
        drawOrientedBox(base + f * 8.5f, {3.2f, 0.42f, 0.46f}, f, r, u, darkMetal, true);
    }

    // Muzzle flash burst!
    if (p.muzzleFlashTimer > 0.0f) {
        Vec3 muzzle = base + f * 12.5f + u * 0.5f;
        drawBillboard(muzzle, 3.6f, {255, 225, 110, 255}, 0.92f);
        drawBillboard(muzzle, 1.8f, {255, 255, 225, 255}, 0.98f);
    }
}

void SoftwareRenderer::drawPostFX(const Game& game) {
    const Player& p = game.viewPlayer();

    // Nightvision green phosphor tint
    if (p.nightVisionOn && p.alive) {
        for (int y = 0; y < height_; ++y) {
            uint8_t* row = rgb_.data() + size_t(y) * size_t(width_) * 3;
            float scan = (y & 1) ? 0.88f : 1.08f;
            for (int x = 0; x < width_; ++x) {
                int lum = (row[x * 3] * 30 + row[x * 3 + 1] * 59 + row[x * 3 + 2] * 11) / 100;
                int g = std::min(255, int((lum + 45) * 1.35f * scan));
                row[x * 3 + 0] = uint8_t(g / 6);
                row[x * 3 + 1] = uint8_t(g);
                row[x * 3 + 2] = uint8_t(g / 5);
            }
        }
    }

    // Sniper scope overlay (AWP / Scout / G3SG1 / SG550)
    const auto& spec = getWeaponSpec(p.activeWeaponId());
    if (p.alive && p.zoomLevel > 0 && spec.zoomLevels == 2) {
        int cx = width_ / 2;
        int cy = height_ / 2;
        int rad = int(height_ * 0.44f);
        int r2 = rad * rad;
        for (int y = 0; y < height_; ++y) {
            int dy = y - cy;
            uint8_t* row = rgb_.data() + size_t(y) * size_t(width_) * 3;
            for (int x = 0; x < width_; ++x) {
                int dx = x - cx;
                if (dx * dx + dy * dy > r2) {
                    row[x * 3 + 0] = 0;
                    row[x * 3 + 1] = 0;
                    row[x * 3 + 2] = 0;
                }
            }
        }
        // Scope crosshair lines & mil-dots
        drawLine2D(cx - rad, cy, cx + rad, cy, {10, 10, 10, 255}, 1.0f);
        drawLine2D(cx, cy - rad, cx, cy + rad, {10, 10, 10, 255}, 1.0f);
        for (int i = -4; i <= 4; ++i) {
            if (i == 0) continue;
            drawLine2D(cx + i * 24, cy - 3, cx + i * 24, cy + 3, {15, 15, 15, 255}, 1.0f);
            drawLine2D(cx - 3, cy + i * 24, cx + 3, cy + i * 24, {15, 15, 15, 255}, 1.0f);
        }
        putPixelBlend(cx, cy, {255, 40, 40, 255}, 1.0f);
    }

    // Damage red vignette
    if (p.damageFlash > 0.01f) {
        float a = p.damageFlash * 0.42f;
        fillRect(0, 0, width_, height_, {220, 15, 15, 255}, a);
    }

    // Flashbang whiteout
    if (p.flashBlind > 0.01f) {
        float a = clampf(p.flashBlind, 0.0f, 1.0f);
        fillRect(0, 0, width_, height_, {250, 252, 255, 255}, a);
    }
}

void SoftwareRenderer::putPixelBlend(int x, int y, ColorRGBA col, float alpha) {
    if (x < 0 || x >= width_ || y < 0 || y >= height_) return;
    uint8_t* dst = rgb_.data() + (size_t(y) * size_t(width_) + size_t(x)) * 3;
    if (alpha >= 0.99f) {
        dst[0] = col.r; dst[1] = col.g; dst[2] = col.b;
    } else {
        float inv = 1.0f - alpha;
        dst[0] = uint8_t(dst[0] * inv + col.r * alpha);
        dst[1] = uint8_t(dst[1] * inv + col.g * alpha);
        dst[2] = uint8_t(dst[2] * inv + col.b * alpha);
    }
}

void SoftwareRenderer::fillRect(int x, int y, int w, int h, ColorRGBA col, float alpha) {
    int x0 = std::max(0, x), y0 = std::max(0, y);
    int x1 = std::min(width_, x + w), y1 = std::min(height_, y + h);
    for (int py = y0; py < y1; ++py) {
        for (int px = x0; px < x1; ++px) {
            putPixelBlend(px, py, col, alpha);
        }
    }
}

void SoftwareRenderer::strokeRect(int x, int y, int w, int h, ColorRGBA col, float alpha) {
    drawLine2D(x, y, x + w - 1, y, col, alpha);
    drawLine2D(x, y + h - 1, x + w - 1, y + h - 1, col, alpha);
    drawLine2D(x, y, x, y + h - 1, col, alpha);
    drawLine2D(x + w - 1, y, x + w - 1, y + h - 1, col, alpha);
}

void SoftwareRenderer::drawLine2D(int x0, int y0, int x1, int y1, ColorRGBA col, float alpha) {
    int dx = std::abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -std::abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    int steps = 0;
    while (steps++ < width_ + height_ + 4) {
        putPixelBlend(x0, y0, col, alpha);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

void SoftwareRenderer::drawCircle(int cx, int cy, int r, ColorRGBA col, float alpha, bool filled) {
    int r2 = r * r;
    int inner2 = (r - 1) * (r - 1);
    for (int dy = -r; dy <= r; ++dy) {
        for (int dx = -r; dx <= r; ++dx) {
            int d2 = dx * dx + dy * dy;
            if (filled ? (d2 <= r2) : (d2 <= r2 && d2 >= inner2)) {
                putPixelBlend(cx + dx, cy + dy, col, alpha);
            }
        }
    }
}

void SoftwareRenderer::drawChar(int x, int y, char c, ColorRGBA col, int scale) {
    if (c < 32 || c > 126) c = '?';
    const uint8_t* glyph = kFont5x7[c - 32];
    for (int colIdx = 0; colIdx < 5; ++colIdx) {
        uint8_t bits = glyph[colIdx];
        for (int rowIdx = 0; rowIdx < 7; ++rowIdx) {
            if (bits & (1u << rowIdx)) {
                for (int sy = 0; sy < scale; ++sy)
                    for (int sx = 0; sx < scale; ++sx)
                        putPixelBlend(x + colIdx * scale + sx, y + rowIdx * scale + sy, col, 1.0f);
            }
        }
    }
}

void SoftwareRenderer::drawText(int x, int y, const std::string& text, ColorRGBA col, int scale) {
    int cx = x;
    for (char c : text) {
        drawChar(cx, y, c, col, scale);
        cx += 6 * scale;
    }
}

void SoftwareRenderer::drawTextShadow(int x, int y, const std::string& text, ColorRGBA col, int scale) {
    drawText(x + 1, y + 1, text, {0, 0, 0, 255}, scale);
    drawText(x, y, text, col, scale);
}

void SoftwareRenderer::drawRadar(const Game& game) {
    const Player& vp = game.viewPlayer();
    int rad = 42;
    int cx = 12 + rad;
    int cy = 12 + rad;
    drawCircle(cx, cy, rad, {10, 32, 18, 255}, 0.62f, true);
    drawCircle(cx, cy, rad, {70, 215, 110, 255}, 0.85f, false);
    drawLine2D(cx - rad + 2, cy, cx + rad - 2, cy, {50, 150, 80, 255}, 0.4f);
    drawLine2D(cx, cy - rad + 2, cx, cy + rad - 2, {50, 150, 80, 255}, 0.4f);

    float yr = vp.yaw * DEG2RAD;
    float cosY = std::cos(yr), sinY = std::sin(yr);
    float scale = float(rad - 6) / 1400.0f;

    auto projectRadar = [&](const Vec3& wp, int& rx, int& ry) {
        float dx = wp.x - vp.pos.x;
        float dy = wp.y - vp.pos.y;
        // Forward = up (-ry), Right = right (+rx)
        float fwd = dx * cosY + dy * sinY;
        float rgt = dx * sinY - dy * cosY;
        float px = rgt * scale;
        float py = -fwd * scale;
        float len = std::hypot(px, py);
        if (len > float(rad - 4)) {
            px *= float(rad - 4) / len;
            py *= float(rad - 4) / len;
        }
        rx = cx + int(px);
        ry = cy + int(py);
    };

    // Bomb sites A / B
    for (const auto& bs : game.map().bombSites) {
        int rx, ry;
        projectRadar(bs.center, rx, ry);
        drawText(rx - 2, ry - 3, bs.label, {255, 185, 40, 255}, 1);
    }

    // Teammates
    for (const auto& p : game.players()) {
        if (!p.alive || p.id == vp.id || p.team != vp.team) continue;
        int rx, ry;
        projectRadar(p.pos, rx, ry);
        fillRect(rx - 2, ry - 2, 4, 4, p.isVIP ? ColorRGBA{255, 255, 80, 255} : ColorRGBA{80, 235, 255, 255}, 1.0f);
    }

    // Planted bomb
    if (game.bomb().planted && !game.bomb().exploded && !game.bomb().defused) {
        int rx, ry;
        projectRadar(game.bomb().pos, rx, ry);
        ColorRGBA bc = (std::fmod(game.time() * 4.0f, 1.0f) < 0.5f) ? ColorRGBA{255, 40, 30, 255} : ColorRGBA{255, 200, 40, 255};
        fillRect(rx - 2, ry - 2, 5, 5, bc, 1.0f);
    }

    // Hostages on cs_ maps
    for (const auto& h : game.hostages()) {
        if (!h.alive || h.rescued) continue;
        int rx, ry;
        projectRadar(h.pos, rx, ry);
        fillRect(rx - 1, ry - 1, 3, 3, {255, 220, 60, 255}, 1.0f);
    }

    // Self dot in center
    fillRect(cx - 2, cy - 2, 4, 4, {255, 255, 255, 255}, 1.0f);
}

void SoftwareRenderer::drawBuyMenu(const Game& game) {
    const Player& p = game.localPlayer();
    int x = 16, y = 104, w = 236, h = 196;
    fillRect(x, y, w, h, {8, 12, 16, 255}, 0.80f);
    strokeRect(x, y, w, h, {255, 175, 40, 255}, 0.9f);

    ColorRGBA amber{255, 185, 45, 255};
    ColorRGBA dim{140, 140, 140, 255};
    ColorRGBA white{235, 235, 235, 255};

    if (game.ui().buyCategory == 0) {
        drawTextShadow(x + 8, y + 8, "BUY EQUIPMENT (CS 1.5)", amber, 1);
        const char* cats[] = {
            "1. Pistols",
            "2. Shotguns",
            "3. Sub-Machine Guns",
            "4. Rifles",
            "5. Machine Guns",
            "6. Primary Ammo ($60)",
            "7. Secondary Ammo ($40)",
            "8. Equipment",
            "0. Exit"
        };
        for (int i = 0; i < 9; ++i) {
            drawTextShadow(x + 12, y + 26 + i * 17, cats[i], white, 1);
        }
    } else {
        drawTextShadow(x + 8, y + 8, "SELECT ITEM (0=BACK)", amber, 1);
        auto items = getBuyCategoryItems(game.ui().buyCategory, p.team);
        int row = 0;
        for (const auto& it : items) {
            bool canAfford = p.money >= it.price;
            std::string line = std::to_string(it.slot) + ". " + it.label;
            std::string pr = "$" + std::to_string(it.price);
            drawTextShadow(x + 10, y + 26 + row * 18, line, canAfford ? white : dim, 1);
            drawTextShadow(x + w - 42, y + 26 + row * 18, pr, canAfford ? ColorRGBA{85, 235, 95, 255} : dim, 1);
            row++;
        }
    }
}

void SoftwareRenderer::drawTeamMenu(const Game& game) {
    (void)game;
    int w = 240, h = 132;
    int x = (width_ - w) / 2, y = (height_ - h) / 2;
    fillRect(x, y, w, h, {8, 12, 18, 255}, 0.86f);
    strokeRect(x, y, w, h, {255, 175, 40, 255}, 0.95f);

    drawTextShadow(x + 12, y + 10, "SELECT TEAM (CS 1.5)", {255, 185, 45, 255}, 1);
    drawTextShadow(x + 16, y + 34, "1. Terrorist Force", {255, 110, 90, 255}, 1);
    drawTextShadow(x + 16, y + 54, "2. Counter-Terrorist Force", {110, 175, 255, 255}, 1);
    drawTextShadow(x + 16, y + 74, "5. Auto-Assign", {235, 235, 235, 255}, 1);
    drawTextShadow(x + 16, y + 102, "0. Cancel", {170, 170, 170, 255}, 1);
}

void SoftwareRenderer::drawScoreboard(const Game& game) {
    int w = std::min(width_ - 40, 480);
    int h = std::min(height_ - 40, 270);
    int x = (width_ - w) / 2;
    int y = (height_ - h) / 2;
    fillRect(x, y, w, h, {6, 10, 14, 255}, 0.84f);
    strokeRect(x, y, w, h, {255, 175, 40, 255}, 0.9f);

    drawTextShadow(x + 10, y + 8, "COUNTER-STRIKE 1.5 - " + game.map().name, {255, 185, 45, 255}, 1);
    drawTextShadow(x + w - 138, y + 8, "K   D    $     PING", {200, 200, 200, 255}, 1);

    int cy = y + 24;
    auto drawTeamBlock = [&](Team team, const std::string& title, int score, ColorRGBA col) {
        fillRect(x + 6, cy, w - 12, 13, col, 0.22f);
        drawTextShadow(x + 10, cy + 3, title + "  (Score: " + std::to_string(score) + ")", col, 1);
        cy += 16;
        for (const auto& p : game.players()) {
            if (p.team != team) continue;
            if (cy > y + h - 16) break;
            std::string tag = p.name;
            if (!p.alive) tag += " [DEAD]";
            else if (p.isVIP) tag += " [VIP]";
            else if (p.hasC4 && game.localPlayer().team == Team::Terrorist) tag += " [C4]";
            drawTextShadow(x + 14, cy, tag, p.isHuman ? ColorRGBA{255, 240, 120, 255} : col, 1);

            char stats[64];
            std::snprintf(stats, sizeof(stats), "%2d  %2d  $%-5d %3d",
                          p.kills, p.deaths, p.money, p.ping);
            drawTextShadow(x + w - 144, cy, stats, {230, 230, 230, 255}, 1);
            cy += 12;
        }
        cy += 6;
    };

    drawTeamBlock(Team::CounterTerrorist, "COUNTER-TERRORISTS", game.ctScore(), {120, 185, 255, 255});
    drawTeamBlock(Team::Terrorist, "TERRORISTS", game.tScore(), {255, 125, 105, 255});
}

void SoftwareRenderer::drawConsole(const Game& game) {
    int h = height_ / 2;
    fillRect(0, 0, width_, h, {12, 16, 12, 255}, 0.88f);
    drawLine2D(0, h, width_ - 1, h, {80, 220, 90, 255}, 1.0f);
    drawTextShadow(8, 6, "CS 1.5 DEVELOPER CONSOLE (ESC or ` to close)", {255, 185, 45, 255}, 1);

    const auto& lines = game.console().lines();
    int maxLines = (h - 38) / 11;
    int start = std::max(0, int(lines.size()) - maxLines);
    int cy = 20;
    for (int i = start; i < int(lines.size()); ++i) {
        drawText(8, cy, lines[size_t(i)], {200, 235, 200, 255}, 1);
        cy += 11;
    }
    fillRect(6, h - 18, width_ - 12, 14, {22, 30, 22, 255}, 0.95f);
    drawText(10, h - 14, "] " + game.ui().consoleInput + "_", {255, 240, 130, 255}, 1);
}

void SoftwareRenderer::drawHUD(const Game& game) {
    const Player& vp = game.viewPlayer();
    ColorRGBA amber{255, 178, 36, 255};
    ColorRGBA green{64, 240, 88, 255};

    // 1. Radar
    drawRadar(game);

    // 2. Top-Center Score & Round Timer
    {
        int bw = 200, bh = 24;
        int bx = (width_ - bw) / 2, by = 6;
        fillRect(bx, by, bw, bh, {8, 12, 16, 255}, 0.65f);
        strokeRect(bx, by, bw, bh, amber, 0.55f);

        int secs = std::max(0, int(std::ceil(game.bomb().planted ? game.bomb().timer : game.roundTimer())));
        char tbuf[32];
        std::snprintf(tbuf, sizeof(tbuf), "%d:%02d", secs / 60, secs % 60);

        drawTextShadow(bx + 10, by + 7, "CT " + std::to_string(game.ctScore()), {115, 185, 255, 255}, 1);
        ColorRGBA tcol = game.bomb().planted ? ColorRGBA{255, 65, 50, 255}
                       : (game.roundPhase() == RoundPhase::FreezeTime ? ColorRGBA{120, 235, 255, 255} : amber);
        drawTextShadow(bx + bw / 2 - 14, by + 7, tbuf, tcol, 1);
        drawTextShadow(bx + bw - 44, by + 7, "T " + std::to_string(game.tScore()), {255, 120, 95, 255}, 1);
    }

    // 3. Kill Feed (top-right)
    int ky = 10;
    for (const auto& kf : game.killFeed()) {
        std::string line = kf.killer + " [" + kf.weapon + (kf.headshot ? " HS" : "") + "] " + kf.victim;
        int lw = int(line.size()) * 6;
        int kx = width_ - lw - 12;
        fillRect(kx - 4, ky - 2, lw + 8, 11, {0, 0, 0, 255}, 0.45f);
        ColorRGBA kc = (kf.killerTeam == Team::CounterTerrorist) ? ColorRGBA{120, 190, 255, 255}
                     : (kf.killerTeam == Team::Terrorist ? ColorRGBA{255, 130, 100, 255} : ColorRGBA{220, 220, 220, 255});
        drawTextShadow(kx, ky, line, kc, 1);
        ky += 13;
    }

    // 4. Dynamic Classic CS 1.5 Green Crosshair
    if (vp.alive && vp.zoomLevel == 0 && !game.ui().buyMenuOpen && !game.ui().teamMenuOpen) {
        int cx = width_ / 2, cy = height_ / 2;
        int gap = 4 + int(vp.vel.length2D() * 0.03f) + int(vp.accuracyPenalty * 10.0f);
        gap = std::min(gap, 24);
        int len = 7;
        drawLine2D(cx - gap - len, cy, cx - gap, cy, green, 0.92f);
        drawLine2D(cx + gap, cy, cx + gap + len, cy, green, 0.92f);
        drawLine2D(cx, cy - gap - len, cx, cy - gap, green, 0.92f);
        drawLine2D(cx, cy + gap, cx, cy + gap + len, green, 0.92f);
    }

    // 5. Bottom-Left Health & Armor
    {
        int by = height_ - 32;
        fillRect(10, by, 148, 24, {8, 12, 16, 255}, 0.58f);
        ColorRGBA hpCol = (vp.health <= 25) ? ColorRGBA{255, 65, 55, 255} : amber;
        drawTextShadow(18, by + 5, "+ " + std::to_string(vp.health), hpCol, 2);
        std::string armStr = (vp.hasHelmet ? "H " : "A ") + std::to_string(vp.armor);
        drawTextShadow(92, by + 5, armStr, amber, 2);
    }

    // 6. Bottom-Right Money & Ammo
    {
        int bw = 188, bx = width_ - bw - 10, by = height_ - 46;
        fillRect(bx, by, bw, 38, {8, 12, 16, 255}, 0.58f);

        // Money line
        drawTextShadow(bx + 8, by + 4, "$ " + std::to_string(vp.money), green, 1);
        if (vp.inBuyZone) drawTextShadow(bx + 92, by + 4, "[BUY: B]", {110, 235, 130, 255}, 1);
        else if (vp.hasDefuseKit) drawTextShadow(bx + 110, by + 4, "[KIT]", {120, 210, 255, 255}, 1);
        else if (vp.hasC4) drawTextShadow(bx + 116, by + 4, "[C4]", {255, 90, 60, 255}, 1);

        // Weapon name + ammo
        const auto& spec = getWeaponSpec(vp.activeWeaponId());
        std::string wlbl = spec.codeName;
        if (const auto* wi = vp.activeWeaponInst()) {
            if (wi->silenced) wlbl += " [SIL]";
            if (wi->burstMode) wlbl += " [BURST]";
            if (vp.reloading) wlbl = "RELOADING...";
            char abuf[32];
            if (spec.clipSize > 0) std::snprintf(abuf, sizeof(abuf), "%d | %d", wi->clip, wi->reserve);
            else std::snprintf(abuf, sizeof(abuf), "--");
            drawTextShadow(bx + 8, by + 18, abuf, amber, 2);
        } else {
            drawTextShadow(bx + 8, by + 18, wlbl, amber, 1);
        }
        drawTextShadow(bx + 104, by + 24, wlbl, {210, 210, 210, 255}, 1);
    }

    // 7. Plant / Defuse Progress Bar
    if (vp.planting || vp.defusing) {
        float prog = vp.planting ? vp.plantProgress : vp.defuseProgress;
        int pw = 180, ph = 14;
        int px = (width_ - pw) / 2, py = height_ / 2 + 44;
        fillRect(px, py, pw, ph, {10, 10, 10, 255}, 0.78f);
        fillRect(px + 2, py + 2, int((pw - 4) * clampf(prog, 0.0f, 1.0f)), ph - 4, amber, 0.95f);
        strokeRect(px, py, pw, ph, amber, 0.9f);
        drawTextShadow(px + 28, py - 12, vp.planting ? "PLANTING C4..." : "DEFUSING BOMB...", amber, 1);
    }

    // 8. Center Banner & Radio Text
    if (game.ui().centerBannerTimer > 0.0f && !game.ui().centerBanner.empty()) {
        int bw = int(game.ui().centerBanner.size()) * 6 + 16;
        int bx = (width_ - bw) / 2;
        fillRect(bx, 46, bw, 16, {0, 0, 0, 255}, 0.62f);
        drawTextShadow(bx + 8, 50, game.ui().centerBanner, {255, 225, 95, 255}, 1);
    }
    if (game.ui().radioTextTimer > 0.0f && !game.ui().radioText.empty()) {
        drawTextShadow(14, height_ - 52, game.ui().radioText, {165, 245, 165, 255}, 1);
    }
    if (!game.localPlayer().alive) {
        std::string spMsg = "SPECTATING: " + vp.name + " (" + std::to_string(vp.health) + " HP)";
        int sw = int(spMsg.size()) * 6 + 12;
        fillRect((width_ - sw) / 2, height_ - 68, sw, 14, {0, 0, 0, 255}, 0.68f);
        drawTextShadow((width_ - sw) / 2 + 6, height_ - 65, spMsg, {255, 225, 120, 255}, 1);
    }

    // 9. Overlays
    if (game.ui().buyMenuOpen) drawBuyMenu(game);
    if (game.ui().teamMenuOpen) drawTeamMenu(game);
    if (game.ui().scoreboardOpen) drawScoreboard(game);
    if (game.ui().consoleOpen) drawConsole(game);
}

void SoftwareRenderer::render(const Game& game) {
    const Player& vp = game.viewPlayer();
    camPos_ = vp.eyePos();
    camBasis_ = anglesToBasis(vp.yaw + vp.recoilKickYaw * 0.45f,
                              clampf(vp.pitch + vp.recoilKickPitch * 0.65f, -86.0f, 86.0f));
    float fov = vp.currentFOV();
    focal_ = (float(width_) * 0.5f) / std::tan(fov * 0.5f * DEG2RAD);
    fogColor_ = game.map().fogColor;
    sunDir_ = game.map().sunDir;

    clearSky(game.map(), vp.pitch);
    drawWorld(game);
    drawPlayersAndEntities(game);
    drawViewmodel(game);
    drawPostFX(game);
    drawHUD(game);
}

std::string SoftwareRenderer::toAnsiAscii(int cols, int rows) const {
    static const char* kRamp = " .:-=+*#%@";
    std::ostringstream oss;
    oss << "\x1b[H";
    for (int r = 0; r < rows; ++r) {
        int py = (r * height_) / rows;
        for (int c = 0; c < cols; ++c) {
            int px = (c * width_) / cols;
            const uint8_t* p = rgb_.data() + (size_t(py) * size_t(width_) + size_t(px)) * 3;
            int lum = (p[0] * 30 + p[1] * 59 + p[2] * 11) / 100;
            int idx = (lum * 9) / 255;
            oss << "\x1b[38;2;" << int(p[0]) << ";" << int(p[1]) << ";" << int(p[2]) << "m"
                << kRamp[idx];
        }
        oss << "\x1b[0m\n";
    }
    return oss.str();
}

} // namespace cs15
