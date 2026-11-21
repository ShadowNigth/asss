#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>

namespace cs15 {

constexpr float PI = 3.14159265358979323846f;
constexpr float DEG2RAD = PI / 180.0f;
constexpr float RAD2DEG = 180.0f / PI;
constexpr float EPSILON = 1e-5f;

struct Vec2 {
    float x = 0.0f, y = 0.0f;

    constexpr Vec2() = default;
    constexpr Vec2(float x_, float y_) : x(x_), y(y_) {}

    Vec2 operator+(const Vec2& o) const { return {x + o.x, y + o.y}; }
    Vec2 operator-(const Vec2& o) const { return {x - o.x, y - o.y}; }
    Vec2 operator*(float s) const { return {x * s, y * s}; }
    float dot(const Vec2& o) const { return x * o.x + y * o.y; }
    float length() const { return std::sqrt(x * x + y * y); }
};

struct Vec3 {
    float x = 0.0f, y = 0.0f, z = 0.0f;

    constexpr Vec3() = default;
    constexpr Vec3(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}

    Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
    Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
    Vec3 operator-() const { return {-x, -y, -z}; }
    Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
    Vec3 operator/(float s) const { return {x / s, y / s, z / s}; }

    Vec3& operator+=(const Vec3& o) { x += o.x; y += o.y; z += o.z; return *this; }
    Vec3& operator-=(const Vec3& o) { x -= o.x; y -= o.y; z -= o.z; return *this; }
    Vec3& operator*=(float s) { x *= s; y *= s; z *= s; return *this; }

    float dot(const Vec3& o) const { return x * o.x + y * o.y + z * o.z; }
    Vec3 cross(const Vec3& o) const {
        return {
            y * o.z - z * o.y,
            z * o.x - x * o.z,
            x * o.y - y * o.x
        };
    }

    float lengthSq() const { return x * x + y * y + z * z; }
    float length() const { return std::sqrt(lengthSq()); }
    float length2D() const { return std::sqrt(x * x + y * y); }

    Vec3 normalized() const {
        float l = length();
        if (l > EPSILON) return {x / l, y / l, z / l};
        return {0.0f, 0.0f, 0.0f};
    }

    float& operator[](int i) { return i == 0 ? x : (i == 1 ? y : z); }
    float operator[](int i) const { return i == 0 ? x : (i == 1 ? y : z); }
};

inline Vec3 operator*(float s, const Vec3& v) { return {v.x * s, v.y * s, v.z * s}; }

inline float dist3D(const Vec3& a, const Vec3& b) { return (a - b).length(); }
inline float dist2D(const Vec3& a, const Vec3& b) {
    float dx = a.x - b.x;
    float dy = a.y - b.y;
    return std::sqrt(dx * dx + dy * dy);
}

inline Vec3 lerp(const Vec3& a, const Vec3& b, float t) {
    return a + (b - a) * t;
}

inline float clampf(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

inline float wrapAngleDeg(float deg) {
    while (deg > 180.0f) deg -= 360.0f;
    while (deg < -180.0f) deg += 360.0f;
    return deg;
}

// GoldSrc Z-up coordinate system:
// yaw = 0 -> +X, yaw = 90 -> +Y, pitch > 0 -> looking up (+Z)
struct CameraBasis {
    Vec3 forward;
    Vec3 right;
    Vec3 up;
};

inline CameraBasis anglesToBasis(float yawDeg, float pitchDeg) {
    float yr = yawDeg * DEG2RAD;
    float pr = pitchDeg * DEG2RAD;
    float cy = std::cos(yr), sy = std::sin(yr);
    float cp = std::cos(pr), sp = std::sin(pr);

    CameraBasis b;
    b.forward = {cp * cy, cp * sy, sp};
    b.right   = {sy, -cy, 0.0f};
    b.up      = b.right.cross(b.forward).normalized();
    return b;
}

inline void vectorToAngles(const Vec3& dir, float& yawDeg, float& pitchDeg) {
    float xy = std::sqrt(dir.x * dir.x + dir.y * dir.y);
    yawDeg = std::atan2(dir.y, dir.x) * RAD2DEG;
    pitchDeg = std::atan2(dir.z, xy) * RAD2DEG;
}

struct AABB {
    Vec3 min{0.0f, 0.0f, 0.0f};
    Vec3 max{0.0f, 0.0f, 0.0f};

    constexpr AABB() = default;
    constexpr AABB(const Vec3& mn, const Vec3& mx) : min(mn), max(mx) {}

    Vec3 center() const { return (min + max) * 0.5f; }
    Vec3 extents() const { return (max - min) * 0.5f; }
    Vec3 size() const { return max - min; }

    bool contains(const Vec3& p) const {
        return p.x >= min.x && p.x <= max.x &&
               p.y >= min.y && p.y <= max.y &&
               p.z >= min.z && p.z <= max.z;
    }

    bool intersects(const AABB& o) const {
        return min.x < o.max.x && max.x > o.min.x &&
               min.y < o.max.y && max.y > o.min.y &&
               min.z < o.max.z && max.z > o.min.z;
    }

    void expand(const Vec3& p) {
        min.x = std::min(min.x, p.x);
        min.y = std::min(min.y, p.y);
        min.z = std::min(min.z, p.z);
        max.x = std::max(max.x, p.x);
        max.y = std::max(max.y, p.y);
        max.z = std::max(max.z, p.z);
    }

    bool intersectRay(const Vec3& origin, const Vec3& dir, float maxDist,
                      float& tOut, Vec3& normalOut) const {
        float tmin = 0.0f;
        float tmax = maxDist;
        Vec3 hitNormal{0.0f, 0.0f, 0.0f};

        for (int axis = 0; axis < 3; ++axis) {
            float d = dir[axis];
            float o = origin[axis];
            if (std::fabs(d) < 1e-7f) {
                if (o < min[axis] || o > max[axis]) return false;
            } else {
                float invD = 1.0f / d;
                float t1 = (min[axis] - o) * invD;
                float t2 = (max[axis] - o) * invD;
                float nSign = -1.0f;
                if (t1 > t2) {
                    std::swap(t1, t2);
                    nSign = 1.0f;
                }
                if (t1 > tmin) {
                    tmin = t1;
                    hitNormal = {0.0f, 0.0f, 0.0f};
                    hitNormal[axis] = nSign;
                }
                if (t2 < tmax) {
                    tmax = t2;
                }
                if (tmin > tmax) return false;
            }
        }
        tOut = tmin;
        normalOut = hitNormal;
        return tmin >= 0.0f && tmin <= maxDist;
    }
};

struct ColorRGBA {
    uint8_t r = 255, g = 255, b = 255, a = 255;
    constexpr ColorRGBA() = default;
    constexpr ColorRGBA(uint8_t r_, uint8_t g_, uint8_t b_, uint8_t a_ = 255)
        : r(r_), g(g_), b(b_), a(a_) {}
};

// Fast deterministic PRNG (xorshift32) for consistent ballistics & bots
struct FastRNG {
    uint32_t state = 0x1337C515u;

    void seed(uint32_t s) { state = s ? s : 0x1337C515u; }

    uint32_t nextU32() {
        uint32_t x = state;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        state = x;
        return x;
    }

    float nextFloat() {
        return (nextU32() & 0x00FFFFFFu) / float(0x01000000u);
    }

    float range(float lo, float hi) {
        return lo + nextFloat() * (hi - lo);
    }

    int rangeInt(int lo, int hi) {
        if (hi <= lo) return lo;
        return lo + int(nextU32() % uint32_t(hi - lo + 1));
    }
};

} // namespace cs15
