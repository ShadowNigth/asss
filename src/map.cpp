#include "cs15/map.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <functional>
#include <queue>
#include <sstream>

namespace cs15 {

namespace fs = std::filesystem;

static uint32_t hash2D(int x, int y, uint32_t seed) {
    uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u + seed * 1442695041u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

static Texture2D makeTex(const std::string& name, int size,
                         std::function<ColorRGBA(int, int)> gen) {
    Texture2D t;
    t.name = name;
    t.width = size;
    t.height = size;
    t.pixels.resize(size_t(size) * size_t(size));
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            t.pixels[size_t(y) * size_t(size) + size_t(x)] = gen(x, y);
        }
    }
    return t;
}

static uint8_t clampByte(int v) {
    return uint8_t(v < 0 ? 0 : (v > 255 ? 255 : v));
}

WorldMap::WorldMap() {
    initProceduralTextures();
    loadBuiltin("de_dust2");
}

void WorldMap::initProceduralTextures() {
    textures.clear();
    textures.resize(TEX_COUNT);

    // 0: Sandstone wall (de_dust2)
    textures[TEX_SAND_WALL] = makeTex("sand_wall", 64, [](int x, int y) {
        int n = int(hash2D(x, y, 1) % 24) - 12;
        int row = y / 16;
        int off = (row & 1) ? 16 : 0;
        bool mortar = (y % 16 == 0) || ((x + off) % 32 == 0);
        int baseR = mortar ? 155 : 206;
        int baseG = mortar ? 132 : 178;
        int baseB = mortar ? 96 : 128;
        int grime = (y > 48) ? -(y - 48) : 0;
        return ColorRGBA{clampByte(baseR + n + grime), clampByte(baseG + n + grime), clampByte(baseB + n + grime), 255};
    });

    // 1: Sandy floor (de_dust2)
    textures[TEX_SAND_FLOOR] = makeTex("sand_floor", 64, [](int x, int y) {
        int n = int(hash2D(x, y, 2) % 28) - 14;
        int wave = int(std::sin((x + y * 0.5f) * 0.25f) * 6.0f);
        return ColorRGBA{clampByte(196 + n + wave), clampByte(168 + n + wave), clampByte(116 + n + wave), 255};
    });

    // 2: Wooden supply crate (iconic CS crate!)
    textures[TEX_CRATE_WOOD] = makeTex("crate_wood", 64, [](int x, int y) {
        int n = int(hash2D(x / 2, y, 3) % 18) - 9;
        bool border = (x < 5 || x >= 59 || y < 5 || y >= 59);
        bool diag = std::abs(x - y) < 4 || std::abs((63 - x) - y) < 4;
        bool plank = (y % 12 == 0);
        int r = 158, g = 114, b = 64;
        if (border || diag) { r = 132; g = 92; b = 48; }
        if (plank && !border && !diag) { r -= 32; g -= 24; b -= 16; }
        return ColorRGBA{clampByte(r + n), clampByte(g + n), clampByte(b + n), 255};
    });

    // 3: Double door wood/metal
    textures[TEX_DOOR_METAL] = makeTex("door_metal", 64, [](int x, int y) {
        int n = int(hash2D(x, y / 2, 4) % 16) - 8;
        bool seam = (x % 16 == 0) || (y == 10 || y == 52);
        int r = seam ? 62 : 108;
        int g = seam ? 48 : 80;
        int b = seam ? 36 : 54;
        return ColorRGBA{clampByte(r + n), clampByte(g + n), clampByte(b + n), 255};
    });

    // 4: Concrete
    textures[TEX_CONCRETE] = makeTex("concrete", 64, [](int x, int y) {
        int n = int(hash2D(x, y, 5) % 24) - 12;
        bool seam = (x == 0 || y == 0 || y == 32);
        int v = seam ? 105 : 138;
        return ColorRGBA{clampByte(v + n), clampByte(v + n), clampByte(v - 4 + n), 255};
    });

    // 5: Dark tunnel stone
    textures[TEX_DARK_STONE] = makeTex("dark_stone", 64, [](int x, int y) {
        int n = int(hash2D(x, y, 6) % 22) - 11;
        int row = y / 16;
        int off = (row & 1) ? 16 : 0;
        bool mortar = (y % 16 == 0) || ((x + off) % 32 == 0);
        int v = mortar ? 68 : 102;
        return ColorRGBA{clampByte(v + n), clampByte(v - 4 + n), clampByte(v - 10 + n), 255};
    });

    // 6: Bombsite A marker
    textures[TEX_SITE_A] = makeTex("site_a", 64, [](int x, int y) {
        int n = int(hash2D(x, y, 7) % 18) - 9;
        // Draw red spray-painted "A"
        bool isA = false;
        if (y >= 12 && y <= 52) {
            float t = float(y - 12) / 40.0f;
            float leftX = 32.0f - t * 18.0f;
            float rightX = 32.0f + t * 18.0f;
            if (std::fabs(x - leftX) < 3.5f || std::fabs(x - rightX) < 3.5f) isA = true;
            if (y >= 34 && y <= 40 && x >= leftX && x <= rightX) isA = true;
        }
        bool ring = std::fabs(std::hypot(x - 32.0f, y - 32.0f) - 27.0f) < 2.2f;
        if (isA || ring) return ColorRGBA{clampByte(195 + n), clampByte(35 + n / 2), clampByte(30 + n / 2), 255};
        return ColorRGBA{clampByte(196 + n), clampByte(170 + n), clampByte(120 + n), 255};
    });

    // 7: Bombsite B marker
    textures[TEX_SITE_B] = makeTex("site_b", 64, [](int x, int y) {
        int n = int(hash2D(x, y, 8) % 18) - 9;
        bool isB = false;
        if (y >= 12 && y <= 52) {
            if (x >= 18 && x <= 24) isB = true;
            if ((y <= 17 || (y >= 29 && y <= 34) || y >= 47) && x >= 18 && x <= 40) isB = true;
            if (x >= 38 && x <= 44 && ((y >= 14 && y <= 31) || (y >= 33 && y <= 50))) isB = true;
        }
        bool ring = std::fabs(std::hypot(x - 32.0f, y - 32.0f) - 27.0f) < 2.2f;
        if (isB || ring) return ColorRGBA{clampByte(195 + n), clampByte(35 + n / 2), clampByte(30 + n / 2), 255};
        return ColorRGBA{clampByte(196 + n), clampByte(170 + n), clampByte(120 + n), 255};
    });

    // 8: Office drywall
    textures[TEX_OFFICE_WALL] = makeTex("office_wall", 64, [](int x, int y) {
        int n = int(hash2D(x, y, 9) % 10) - 5;
        bool trim = (y < 6 || y > 58);
        int r = trim ? 110 : 210;
        int g = trim ? 96 : 206;
        int b = trim ? 84 : 196;
        return ColorRGBA{clampByte(r + n), clampByte(g + n), clampByte(b + n), 255};
    });

    // 9: Office carpet
    textures[TEX_OFFICE_FLOOR] = makeTex("office_floor", 64, [](int x, int y) {
        int n = int(hash2D(x, y, 10) % 16) - 8;
        bool grid = (x % 16 == 0 || y % 16 == 0);
        int r = grid ? 62 : 76;
        int g = grid ? 82 : 98;
        int b = grid ? 105 : 122;
        return ColorRGBA{clampByte(r + n), clampByte(g + n), clampByte(b + n), 255};
    });

    // 10: Snow (cs_office exterior)
    textures[TEX_SNOW] = makeTex("snow", 64, [](int x, int y) {
        int n = int(hash2D(x, y, 11) % 16) - 8;
        return ColorRGBA{clampByte(226 + n), clampByte(234 + n), clampByte(242 + n), 255};
    });

    // 11: Aztec temple mossy stone
    textures[TEX_AZTEC_STONE] = makeTex("aztec_stone", 64, [](int x, int y) {
        int n = int(hash2D(x, y, 12) % 24) - 12;
        int row = y / 16;
        int off = (row & 1) ? 16 : 0;
        bool mortar = (y % 16 == 0) || ((x + off) % 32 == 0);
        bool moss = (hash2D(x / 4, y / 4, 99) % 7 == 0) && y < 24;
        int r = mortar ? 68 : (moss ? 78 : 126);
        int g = mortar ? 74 : (moss ? 112 : 122);
        int b = mortar ? 64 : (moss ? 64 : 104);
        return ColorRGBA{clampByte(r + n), clampByte(g + n), clampByte(b + n), 255};
    });

    // 12: Water
    textures[TEX_WATER] = makeTex("water", 64, [](int x, int y) {
        int wave = int(std::sin(x * 0.35f + y * 0.2f) * 14.0f);
        return ColorRGBA{clampByte(40 + wave / 2), clampByte(95 + wave), clampByte(130 + wave), 255};
    });

    // 13: Metal deck (as_oilrig)
    textures[TEX_METAL_DECK] = makeTex("metal_deck", 64, [](int x, int y) {
        int n = int(hash2D(x, y, 13) % 14) - 7;
        bool plate = (x % 32 == 0 || y % 32 == 0);
        bool tread = ((x + y) % 8 == 0 && (x % 4 < 2));
        int v = plate ? 62 : (tread ? 112 : 88);
        return ColorRGBA{clampByte(v + n), clampByte(v + 4 + n), clampByte(v + 10 + n), 255};
    });

    // 14: Helipad H
    textures[TEX_HELIPAD] = makeTex("helipad", 64, [](int x, int y) {
        int n = int(hash2D(x, y, 14) % 12) - 6;
        bool isH = (y >= 14 && y <= 50) &&
                   ((x >= 16 && x <= 22) || (x >= 42 && x <= 48) ||
                    (y >= 29 && y <= 35 && x >= 16 && x <= 48));
        bool ring = std::fabs(std::hypot(x - 32.0f, y - 32.0f) - 28.0f) < 2.4f;
        if (isH || ring) return ColorRGBA{clampByte(230 + n), clampByte(195 + n), clampByte(40 + n), 255};
        return ColorRGBA{clampByte(72 + n), clampByte(76 + n), clampByte(82 + n), 255};
    });
}

std::vector<std::string> WorldMap::builtinMapNames() {
    return {"de_dust2", "cs_office", "de_aztec", "as_oilrig"};
}

void WorldMap::clearMap() {
    boxes.clear();
    triangles.clear();
    ctSpawns.clear();
    tSpawns.clear();
    ctBuyZones.clear();
    tBuyZones.clear();
    bombSites.clear();
    hostageSpawns.clear();
    hostageRescueZones.clear();
    vipEscapeZones.clear();
    waypoints.clear();
    bspData.reset();
    isRealBsp = false;
    if (textures.size() > TEX_COUNT) {
        textures.resize(TEX_COUNT);
    }
}

void WorldMap::addBox(const Vec3& mn, const Vec3& mx, int texId, int topTexId,
                      bool penetrable, float uvScale, ColorRGBA tint) {
    WorldBox b;
    b.bounds = {{std::min(mn.x, mx.x), std::min(mn.y, mx.y), std::min(mn.z, mx.z)},
                {std::max(mn.x, mx.x), std::max(mn.y, mx.y), std::max(mn.z, mx.z)}};
    b.texId = texId;
    b.topTexId = topTexId;
    b.penetrable = penetrable;
    b.uvScale = uvScale;
    b.tint = tint;
    boxes.push_back(b);
}

void WorldMap::addStairs(const Vec3& mn, const Vec3& mx, int steps, int dirAxis, int dirSign, int texId) {
    float dz = (mx.z - mn.z) / float(steps);
    float span = (dirAxis == 0) ? (mx.x - mn.x) : (mx.y - mn.y);
    float ds = span / float(steps);

    for (int i = 0; i < steps; ++i) {
        Vec3 a = mn;
        Vec3 b = mx;
        b.z = mn.z + dz * float(i + 1);
        if (dirAxis == 0) {
            if (dirSign > 0) {
                a.x = mn.x + ds * float(i);
                b.x = mx.x;
            } else {
                a.x = mn.x;
                b.x = mx.x - ds * float(i);
            }
        } else {
            if (dirSign > 0) {
                a.y = mn.y + ds * float(i);
                b.y = mx.y;
            } else {
                a.y = mn.y;
                b.y = mx.y - ds * float(i);
            }
        }
        addBox(a, b, texId);
    }
}

void WorldMap::buildTrianglesFromBoxes() {
    triangles.clear();
    triangles.reserve(boxes.size() * 12);
    Vec3 sun = sunDir.normalized();

    auto emitQuad = [&](const Vec3& p0, const Vec3& p1, const Vec3& p2, const Vec3& p3,
                        const Vec3& n, int texId, float uvScale, ColorRGBA tint) {
        float ndl = std::max(0.0f, n.dot(sun));
        // Pleasant GoldSrc directional + hemisphere fill light
        float hemi = 0.50f + 0.14f * n.z;
        float shade = clampf(hemi + 0.45f * ndl, 0.34f, 1.0f);

        auto uvOf = [&](const Vec3& p) -> Vec2 {
            if (std::fabs(n.z) > 0.5f) return {p.x * uvScale, p.y * uvScale};
            if (std::fabs(n.x) > 0.5f) return {p.y * uvScale, -p.z * uvScale};
            return {p.x * uvScale, -p.z * uvScale};
        };

        Vec2 u0 = uvOf(p0), u1 = uvOf(p1), u2 = uvOf(p2), u3 = uvOf(p3);

        auto pushTri = [&](const Vec3& a, const Vec3& b, const Vec3& c,
                           const Vec2& ua, const Vec2& ub, const Vec2& uc) {
            WorldTri t;
            t.v0 = a; t.v1 = b; t.v2 = c;
            t.uv0 = ua; t.uv1 = ub; t.uv2 = uc;
            t.normal = n;
            t.texId = texId;
            t.shade = shade;
            t.tint = tint;
            t.bounds = {a, a};
            t.bounds.expand(b);
            t.bounds.expand(c);
            triangles.push_back(t);
        };

        pushTri(p0, p1, p2, u0, u1, u2);
        pushTri(p0, p2, p3, u0, u2, u3);
    };

    for (const auto& b : boxes) {
        const Vec3& mn = b.bounds.min;
        const Vec3& mx = b.bounds.max;
        int topTex = (b.topTexId >= 0) ? b.topTexId : b.texId;

        // +Z (Top)
        emitQuad({mn.x, mn.y, mx.z}, {mx.x, mn.y, mx.z}, {mx.x, mx.y, mx.z}, {mn.x, mx.y, mx.z},
                 {0, 0, 1}, topTex, b.uvScale, b.tint);
        // -Z (Bottom)
        emitQuad({mn.x, mx.y, mn.z}, {mx.x, mx.y, mn.z}, {mx.x, mn.y, mn.z}, {mn.x, mn.y, mn.z},
                 {0, 0, -1}, b.texId, b.uvScale, b.tint);
        // +X (East)
        emitQuad({mx.x, mn.y, mn.z}, {mx.x, mx.y, mn.z}, {mx.x, mx.y, mx.z}, {mx.x, mn.y, mx.z},
                 {1, 0, 0}, b.texId, b.uvScale, b.tint);
        // -X (West)
        emitQuad({mn.x, mx.y, mn.z}, {mn.x, mn.y, mn.z}, {mn.x, mn.y, mx.z}, {mn.x, mx.y, mx.z},
                 {-1, 0, 0}, b.texId, b.uvScale, b.tint);
        // +Y (North)
        emitQuad({mx.x, mx.y, mn.z}, {mn.x, mx.y, mn.z}, {mn.x, mx.y, mx.z}, {mx.x, mx.y, mx.z},
                 {0, 1, 0}, b.texId, b.uvScale, b.tint);
        // -Y (South)
        emitQuad({mn.x, mn.y, mn.z}, {mx.x, mn.y, mn.z}, {mx.x, mn.y, mx.z}, {mn.x, mn.y, mx.z},
                 {0, -1, 0}, b.texId, b.uvScale, b.tint);
    }

    worldBounds = {{-100, -100, -100}, {100, 100, 100}};
    for (const auto& b : boxes) {
        worldBounds.expand(b.bounds.min);
        worldBounds.expand(b.bounds.max);
    }
}

void WorldMap::linkWaypointsAuto(float maxDist) {
    for (size_t i = 0; i < waypoints.size(); ++i) {
        for (size_t j = i + 1; j < waypoints.size(); ++j) {
            float d = dist3D(waypoints[i].pos, waypoints[j].pos);
            float dz = std::fabs(waypoints[i].pos.z - waypoints[j].pos.z);
            if (d <= maxDist && dz <= 96.0f) {
                Vec3 a = waypoints[i].pos + Vec3{0, 0, 40};
                Vec3 b = waypoints[j].pos + Vec3{0, 0, 40};
                if (hasLineOfSight(a, b)) {
                    waypoints[i].neighbors.push_back(int(j));
                    waypoints[j].neighbors.push_back(int(i));
                }
            }
        }
    }
}

// =========================================================================
// BUILT-IN MAP 1: de_dust2 (Iconic Counter-Strike 1.5 layout!)
// Coordinates (GoldSrc units):
//   X: -1200 (West / B Site & Tunnels) to +1200 (East / Long A & A Site)
//   Y: -1200 (South / T Spawn)         to +1200 (North / CT Spawn & Sites)
//   Z: 0 (Ground), 64 (Elevated A Site & T Spawn terrace)
// =========================================================================
void WorldMap::buildDust2() {
    name = "de_dust2";
    mode = GameMode::BombDefusal;
    skyTop = {68, 128, 198, 255};
    skyHorizon = {232, 212, 168, 255};
    fogColor = {216, 196, 152, 255};
    sunDir = {0.55f, 0.32f, 0.77f};

    // Main sandy floor
    addBox({-1300, -1300, -32}, {1300, 1300, 0}, TEX_SAND_FLOOR, TEX_SAND_FLOOR, false, 1.0f / 128.0f);

    // Outer perimeter walls (height 320)
    addBox({-1300, -1300, 0}, {1300, -1240, 320}, TEX_SAND_WALL); // South wall
    addBox({-1300, 1240, 0}, {1300, 1300, 320}, TEX_SAND_WALL);   // North wall
    addBox({-1300, -1240, 0}, {-1240, 1240, 320}, TEX_SAND_WALL); // West wall
    addBox({1240, -1240, 0}, {1300, 1240, 320}, TEX_SAND_WALL);   // East wall

    // --- T SPAWN TERRACE (South, slightly elevated z=48) ---
    addBox({-520, -1240, 0}, {520, -880, 48}, TEX_SAND_WALL, TEX_SAND_FLOOR);
    // Ramps down from T Spawn to Mid / Long / Tunnels
    addStairs({-180, -880, 0}, {180, -760, 48}, 4, 1, -1, TEX_SAND_FLOOR);
    addStairs({520, -1120, 0}, {660, -900, 48}, 4, 0, -1, TEX_SAND_FLOOR);
    addStairs({-660, -1120, 0}, {-520, -900, 48}, 4, 0, 1, TEX_SAND_FLOOR);

    // --- MID CORRIDOR & WALLS ---
    // West Mid divider (separates Mid from B Tunnels & B Site)
    addBox({-420, -680, 0}, {-340, -120, 260}, TEX_SAND_WALL);
    addBox({-420, 60, 0}, {-340, 620, 260}, TEX_SAND_WALL); // doorway gap at Y: -120..60 (Lower B Tunnel!)

    // East Mid divider (separates Mid from Long A)
    addBox({340, -700, 0}, {420, -140, 260}, TEX_SAND_WALL);
    addBox({340, 80, 0}, {420, 620, 260}, TEX_SAND_WALL); // doorway gap at Y: -140..80 (Short/Catwalk entry!)

    // Iconic Mid Double Doors (at Y = 340, X = -340..340 with narrow sniper gap in center!)
    addBox({-340, 320, 0}, {-70, 360, 240}, TEX_SAND_WALL);
    addBox({70, 320, 0}, {340, 360, 240}, TEX_SAND_WALL);
    // Actual wooden double doors angled/offset leaving a classic playable middle gap
    addBox({-130, 305, 0}, {-28, 325, 165}, TEX_DOOR_METAL, TEX_DOOR_METAL, true);
    addBox({28, 355, 0}, {130, 375, 165}, TEX_DOOR_METAL, TEX_DOOR_METAL, true);
    // Archway lintel above Mid doors
    addBox({-340, 320, 180}, {340, 360, 260}, TEX_SAND_WALL);

    // Xbox crate in Mid!
    addBox({-110, -40, 0}, {-10, 60, 68}, TEX_CRATE_WOOD, TEX_CRATE_WOOD, true);
    addBox({80, -240, 0}, {160, -160, 56}, TEX_CRATE_WOOD, TEX_CRATE_WOOD, true);

    // --- LONG A (East side, X: 420..1240) ---
    // Long Doors wall at Y = -420
    addBox({420, -440, 0}, {760, -390, 260}, TEX_SAND_WALL);
    addBox({940, -440, 0}, {1240, -390, 260}, TEX_SAND_WALL);
    addBox({760, -440, 175}, {940, -390, 260}, TEX_SAND_WALL); // Doorway lintel
    // Long A Cover boxes (Goose / Car / Pit cover)
    addBox({980, -100, 0}, {1080, 20, 72}, TEX_CRATE_WOOD, TEX_CRATE_WOOD, true);
    addBox({640, 140, 0}, {740, 240, 68}, TEX_CRATE_WOOD, TEX_CRATE_WOOD, true);

    // --- BOMBSITE A (Northeast elevated platform, X: 480..1200, Y: 540..1180, Z = 64) ---
    addBox({520, 620, 0}, {1240, 1240, 64}, TEX_SAND_WALL, TEX_SAND_FLOOR);
    // Bombsite A painted decal slab
    addBox({780, 820, 63}, {980, 1020, 66}, TEX_SITE_A, TEX_SITE_A, false, 1.0f / 200.0f);
    // A Ramp (from Long A up to A Site)
    addStairs({880, 440, 0}, {1160, 620, 64}, 5, 1, 1, TEX_SAND_FLOOR);
    // Catwalk / Short A stairs (from Mid/CT up to A Site)
    addStairs({420, 660, 0}, {520, 860, 64}, 5, 0, 1, TEX_SAND_FLOOR);
    // Classic A Site Crate Stacks!
    addBox({700, 860, 64}, {780, 940, 136}, TEX_CRATE_WOOD, TEX_CRATE_WOOD, true);
    addBox({980, 940, 64}, {1070, 1030, 136}, TEX_CRATE_WOOD, TEX_CRATE_WOOD, true);
    addBox({980, 1030, 64}, {1060, 1110, 112}, TEX_CRATE_WOOD, TEX_CRATE_WOOD, true);

    // --- B TUNNELS (West covered passage, X: -1240..-420, Y: -680..360) ---
    // Roof over Upper B Tunnels for classic dark tunnel feel
    addBox({-1240, -680, 196}, {-420, 180, 232}, TEX_DARK_STONE);
    // Divider wall inside B Tunnels with entrance & exit
    addBox({-1240, 180, 0}, {-920, 230, 260}, TEX_DARK_STONE);
    addBox({-680, 180, 0}, {-420, 230, 260}, TEX_DARK_STONE);
    addBox({-920, 180, 175}, {-680, 230, 260}, TEX_DARK_STONE); // B Tunnel exit archway
    // Pillars / Crates in tunnels
    addBox({-880, -340, 0}, {-790, -250, 196}, TEX_DARK_STONE);
    addBox({-1060, -100, 0}, {-980, -20, 64}, TEX_CRATE_WOOD, TEX_CRATE_WOOD, true);

    // --- BOMBSITE B (Northwest courtyard, X: -1240..-420, Y: 230..1240) ---
    // Wall separating B Site from CT Spawn (with B Doors & Window)
    addBox({-420, 620, 0}, {-370, 820, 260}, TEX_SAND_WALL);
    addBox({-420, 1000, 0}, {-370, 1240, 260}, TEX_SAND_WALL);
    addBox({-420, 820, 175}, {-370, 1000, 260}, TEX_SAND_WALL); // B Door lintel
    // Bombsite B painted marker
    addBox({-960, 740, -1}, {-760, 940, 2}, TEX_SITE_B, TEX_SITE_B, false, 1.0f / 200.0f);
    // Classic B Site Platform & Double Stack Crates!
    addBox({-1240, 960, 0}, {-880, 1240, 48}, TEX_SAND_WALL, TEX_SAND_FLOOR);
    addStairs({-880, 1020, 0}, {-780, 1180, 48}, 4, 0, -1, TEX_SAND_FLOOR);
    addBox({-980, 560, 0}, {-890, 650, 76}, TEX_CRATE_WOOD, TEX_CRATE_WOOD, true);
    addBox({-700, 760, 0}, {-620, 840, 72}, TEX_CRATE_WOOD, TEX_CRATE_WOOD, true);
    addBox({-1080, 780, 0}, {-1000, 860, 72}, TEX_CRATE_WOOD, TEX_CRATE_WOOD, true);

    // --- CT SPAWN COVER (North Center, X: -360..420, Y: 720..1240) ---
    addBox({-140, 880, 0}, {-60, 960, 68}, TEX_CRATE_WOOD, TEX_CRATE_WOOD, true);
    addBox({160, 960, 0}, {250, 1040, 68}, TEX_CRATE_WOOD, TEX_CRATE_WOOD, true);

    // Spawns
    for (int i = 0; i < 6; ++i) {
        float ox = -200.0f + float(i) * 80.0f;
        tSpawns.push_back({{ox, -1060.0f, 52.0f}, 90.0f});
        ctSpawns.push_back({{ox, 1080.0f, 4.0f}, -90.0f});
    }

    // Buy Zones
    tBuyZones.push_back({{-520, -1240, 0}, {520, -820, 256}});
    ctBuyZones.push_back({{-360, 820, 0}, {460, 1240, 256}});

    // Bomb Sites
    bombSites.push_back({"A", {{640, 720, 50}, {1160, 1180, 220}}, {880, 920, 70}});
    bombSites.push_back({"B", {{-1180, 560, -10}, {-560, 1180, 180}}, {-860, 840, 8}});

    // Tactical Bot Waypoints
    waypoints = {
        {{0, -1040, 52}, {}, "t_spawn"},       // 0
        {{0, -640, 4}, {}, "t_mid"},           // 1
        {{0, -160, 4}, {}, "mid_south"},       // 2
        {{0, 200, 4}, {}, "mid_doors_s"},      // 3
        {{0, 480, 4}, {}, "mid_doors_n"},      // 4
        {{0, 920, 4}, {}, "ct_spawn"},         // 5
        {{780, -960, 4}, {}, "t_long_entry"},  // 6
        {{850, -420, 4}, {}, "long_doors"},    // 7
        {{850, 40, 4}, {}, "long_a"},          // 8
        {{1000, 380, 4}, {}, "a_ramp_bot"},    // 9
        {{1000, 680, 68}, {}, "a_ramp_top"},   // 10
        {{880, 920, 68}, {}, "site_a"},        // 11
        {{580, 760, 68}, {}, "a_short_top"},   // 12
        {{320, 760, 4}, {}, "ct_short"},       // 13
        {{280, -30, 4}, {}, "mid_to_long"},    // 14
        {{-780, -960, 4}, {}, "t_tunnel_in"},  // 15
        {{-780, -520, 4}, {}, "b_tunnel_s"},   // 16
        {{-780, -60, 4}, {}, "b_tunnel_n"},    // 17
        {{-800, 220, 4}, {}, "b_tunnel_out"},  // 18
        {{-840, 840, 4}, {}, "site_b"},        // 19
        {{-380, 910, 4}, {}, "b_door"},        // 20
        {{-380, -30, 4}, {}, "lower_tunnel"},  // 21
    };

    buildTrianglesFromBoxes();
    linkWaypointsAuto(560.0f);
    // Ensure key connections across stairs/doors
    auto connect = [&](int a, int b) {
        auto add = [&](int u, int v) {
            if (std::find(waypoints[u].neighbors.begin(), waypoints[u].neighbors.end(), v) == waypoints[u].neighbors.end())
                waypoints[u].neighbors.push_back(v);
        };
        add(a, b); add(b, a);
    };
    connect(0, 1); connect(0, 6); connect(0, 15);
    connect(1, 2); connect(2, 3); connect(3, 4); connect(4, 5);
    connect(2, 14); connect(14, 8); connect(2, 21); connect(21, 17);
    connect(6, 7); connect(7, 8); connect(8, 9); connect(9, 10); connect(10, 11);
    connect(11, 12); connect(12, 13); connect(13, 5); connect(13, 4);
    connect(15, 16); connect(16, 17); connect(17, 18); connect(18, 19);
    connect(19, 20); connect(20, 5); connect(20, 4);
}

// =========================================================================
// BUILT-IN MAP 2: cs_office (Classic CS 1.5 Hostage Rescue!)
// =========================================================================
void WorldMap::buildOffice() {
    name = "cs_office";
    mode = GameMode::HostageRescue;
    skyTop = {110, 132, 160, 255};
    skyHorizon = {210, 218, 228, 255};
    fogColor = {196, 204, 214, 255};
    sunDir = {0.4f, 0.45f, 0.8f};

    // Exterior snow courtyard (South Y: -1100..-200)
    addBox({-1000, -1100, -32}, {1000, -200, 0}, TEX_SNOW, TEX_SNOW, false, 1.0f / 128.0f);
    // Interior office floor (North Y: -200..1100)
    addBox({-1000, -200, -32}, {1000, 1100, 0}, TEX_OFFICE_FLOOR, TEX_OFFICE_FLOOR, false, 1.0f / 96.0f);
    // Office ceiling over interior
    addBox({-1000, -200, 208}, {1000, 1100, 232}, TEX_OFFICE_WALL);

    // Outer perimeter
    addBox({-1000, -1100, 0}, {1000, -1050, 260}, TEX_CONCRETE);
    addBox({-1000, 1050, 0}, {1000, 1100, 260}, TEX_OFFICE_WALL);
    addBox({-1000, -1050, 0}, {-950, 1050, 260}, TEX_OFFICE_WALL);
    addBox({950, -1050, 0}, {1000, 1050, 260}, TEX_OFFICE_WALL);

    // Building facade at Y = -200 (2 entrances: Main Front Lobby West + Garage East)
    addBox({-950, -220, 0}, {-620, -180, 232}, TEX_CONCRETE);
    addBox({-380, -220, 0}, {380, -180, 232}, TEX_CONCRETE);
    addBox({620, -220, 0}, {950, -180, 232}, TEX_CONCRETE);
    addBox({-620, -220, 168}, {-380, -180, 232}, TEX_CONCRETE);
    addBox({380, -220, 168}, {620, -180, 232}, TEX_CONCRETE);

    // Exterior snow courtyard cover (Truck / Snowbank crates)
    addBox({-200, -680, 0}, {160, -540, 88}, TEX_CRATE_WOOD, TEX_CRATE_WOOD, true);
    addBox({-640, -540, 0}, {-540, -440, 64}, TEX_CRATE_WOOD, TEX_CRATE_WOOD, true);

    // Interior office partitions: Central Paper Room / Long Hall / Conference Room
    addBox({-180, 40, 0}, {180, 80, 208}, TEX_OFFICE_WALL);
    addBox({-180, 80, 0}, {-140, 480, 208}, TEX_OFFICE_WALL);
    addBox({140, 80, 0}, {180, 480, 208}, TEX_OFFICE_WALL);
    // North divider before Hostage Room (two wide doorways left & right)
    addBox({-480, 560, 0}, {480, 600, 208}, TEX_OFFICE_WALL);

    // Office desks / file cabinets / projector crates
    addBox({-720, 140, 0}, {-560, 220, 52}, TEX_CRATE_WOOD, TEX_CRATE_WOOD, true);
    addBox({540, 160, 0}, {700, 240, 52}, TEX_CRATE_WOOD, TEX_CRATE_WOOD, true);
    addBox({-100, 260, 0}, {100, 340, 56}, TEX_CRATE_WOOD, TEX_CRATE_WOOD, true);
    addBox({-240, 800, 0}, {-140, 880, 56}, TEX_CRATE_WOOD, TEX_CRATE_WOOD, true);
    addBox({180, 800, 0}, {280, 880, 56}, TEX_CRATE_WOOD, TEX_CRATE_WOOD, true);

    // Spawns
    for (int i = 0; i < 6; ++i) {
        float ox = -250.0f + float(i) * 100.0f;
        ctSpawns.push_back({{ox, -900.0f, 4.0f}, 90.0f});
        tSpawns.push_back({{ox, 940.0f, 4.0f}, -90.0f});
    }

    ctBuyZones.push_back({{-600, -1040, 0}, {600, -700, 220}});
    tBuyZones.push_back({{-600, 740, 0}, {600, 1040, 220}});

    // Hostages & Rescue Zone
    hostageSpawns = {
        {-120, 720, 4},
        {0, 720, 4},
        {120, 720, 4},
        {0, 840, 4}
    };
    hostageRescueZones.push_back({{-460, -1040, 0}, {460, -760, 200}});

    waypoints = {
        {{0, -880, 4}, {}, "rescue"},
        {{-500, -560, 4}, {}, "ct_west"},
        {{500, -560, 4}, {}, "ct_east"},
        {{-500, -180, 4}, {}, "main_door"},
        {{500, -180, 4}, {}, "garage_door"},
        {{-500, 240, 4}, {}, "west_hall"},
        {{500, 240, 4}, {}, "east_hall"},
        {{-720, 580, 4}, {}, "nw_hall"},
        {{720, 580, 4}, {}, "ne_hall"},
        {{0, 740, 4}, {}, "hostage"},
        {{0, 920, 4}, {}, "t_spawn"}
    };

    buildTrianglesFromBoxes();
    linkWaypointsAuto(600.0f);
}

// =========================================================================
// BUILT-IN MAP 3: de_aztec (Temple, Bridge & Water!)
// =========================================================================
void WorldMap::buildAztec() {
    name = "de_aztec";
    mode = GameMode::BombDefusal;
    skyTop = {76, 102, 114, 255};
    skyHorizon = {152, 168, 162, 255};
    fogColor = {144, 158, 152, 255};
    sunDir = {0.35f, 0.50f, 0.79f};

    // Water channel floor (Z = -64) across center X: -300..300
    addBox({-1200, -1100, -96}, {1200, 1100, -64}, TEX_WATER, TEX_WATER, false, 1.0f / 96.0f);

    // West Terrace (T Side, X: -1200..-240, Z = 0)
    addBox({-1200, -1100, -64}, {-240, 1100, 0}, TEX_AZTEC_STONE, TEX_AZTEC_STONE, false, 1.0f / 112.0f);
    // East Terrace (CT Side & Sites, X: 240..1200, Z = 0)
    addBox({240, -1100, -64}, {1200, 1100, 0}, TEX_AZTEC_STONE, TEX_AZTEC_STONE, false, 1.0f / 112.0f);

    // Iconic Aztec Wooden Bridge spanning the water (Y: -120..120)
    addBox({-260, -110, -16}, {260, 110, 0}, TEX_CRATE_WOOD, TEX_CRATE_WOOD, true);
    // Second Stone Crossing (North Double Doors)
    addBox({-260, 560, -64}, {260, 860, 0}, TEX_AZTEC_STONE);
    // Ramps into water valley (South & North)
    addStairs({-240, -760, -64}, {-60, -540, 0}, 5, 0, -1, TEX_AZTEC_STONE);
    addStairs({60, -760, -64}, {240, -540, 0}, 5, 0, 1, TEX_AZTEC_STONE);

    // Perimeter temple walls
    addBox({-1200, -1100, -64}, {1200, -1040, 320}, TEX_AZTEC_STONE);
    addBox({-1200, 1040, -64}, {1200, 1100, 320}, TEX_AZTEC_STONE);
    addBox({-1200, -1040, -64}, {-1140, 1040, 320}, TEX_AZTEC_STONE);
    addBox({1140, -1040, -64}, {1200, 1040, 320}, TEX_AZTEC_STONE);

    // Temple pillars & Aztec Double Doors
    addBox({-340, 520, 0}, {-280, 620, 240}, TEX_AZTEC_STONE);
    addBox({-340, 800, 0}, {-280, 920, 240}, TEX_AZTEC_STONE);
    addBox({-340, 620, 175}, {-280, 800, 240}, TEX_AZTEC_STONE);
    addBox({540, -240, 0}, {620, 240, 200}, TEX_AZTEC_STONE);

    // Crates & Bombsite markers
    addBox({680, 600, -1}, {880, 800, 2}, TEX_SITE_A, TEX_SITE_A, false, 1.0f / 200.0f);
    addBox({680, -760, -1}, {880, -560, 2}, TEX_SITE_B, TEX_SITE_B, false, 1.0f / 200.0f);
    addBox({620, 520, 0}, {700, 600, 72}, TEX_CRATE_WOOD, TEX_CRATE_WOOD, true);
    addBox({840, -520, 0}, {920, -440, 72}, TEX_CRATE_WOOD, TEX_CRATE_WOOD, true);
    addBox({-660, -140, 0}, {-580, -60, 72}, TEX_CRATE_WOOD, TEX_CRATE_WOOD, true);

    for (int i = 0; i < 6; ++i) {
        float oy = -250.0f + float(i) * 100.0f;
        tSpawns.push_back({{-960.0f, oy, 4.0f}, 0.0f});
        ctSpawns.push_back({{960.0f, oy, 4.0f}, 180.0f});
    }

    tBuyZones.push_back({{-1120, -450, 0}, {-720, 450, 240}});
    ctBuyZones.push_back({{720, -450, 0}, {1120, 450, 240}});
    bombSites.push_back({"A", {{560, 460, -10}, {1040, 960, 180}}, {780, 700, 8}});
    bombSites.push_back({"B", {{560, -920, -10}, {1040, -420, 180}}, {780, -660, 8}});

    waypoints = {
        {{-920, 0, 4}, {}, "t_spawn"},
        {{-420, 0, 4}, {}, "bridge_w"},
        {{0, 0, 4}, {}, "bridge_mid"},
        {{420, 0, 4}, {}, "bridge_e"},
        {{-420, 700, 4}, {}, "doors_w"},
        {{0, 700, 4}, {}, "doors_mid"},
        {{780, 700, 4}, {}, "site_a"},
        {{780, -660, 4}, {}, "site_b"},
        {{-420, -650, 4}, {}, "water_w"},
        {{0, -650, -60}, {}, "water_mid"},
        {{420, -650, 4}, {}, "water_e"},
        {{920, 0, 4}, {}, "ct_spawn"}
    };

    buildTrianglesFromBoxes();
    linkWaypointsAuto(600.0f);
}

// =========================================================================
// BUILT-IN MAP 4: as_oilrig (Classic CS 1.5 VIP Assassination!)
// =========================================================================
void WorldMap::buildOilrig() {
    name = "as_oilrig";
    mode = GameMode::Assassination;
    skyTop = {48, 86, 138, 255};
    skyHorizon = {220, 148, 98, 255};
    fogColor = {178, 136, 108, 255};
    sunDir = {-0.6f, 0.3f, 0.74f};

    // Main steel deck
    addBox({-960, -1100, -32}, {960, 1100, 0}, TEX_METAL_DECK, TEX_METAL_DECK, false, 1.0f / 96.0f);
    // Helipad Escape Zone (North)
    addBox({-220, 680, -1}, {220, 1020, 4}, TEX_HELIPAD, TEX_HELIPAD, false, 1.0f / 340.0f);

    // Outer steel railings/walls
    addBox({-960, -1100, 0}, {960, -1060, 220}, TEX_METAL_DECK);
    addBox({-960, 1060, 0}, {960, 1100, 220}, TEX_METAL_DECK);
    addBox({-960, -1060, 0}, {-920, 1060, 220}, TEX_METAL_DECK);
    addBox({920, -1060, 0}, {960, 1060, 220}, TEX_METAL_DECK);

    // Rig superstructures & containers
    addBox({-420, -360, 0}, {-140, 220, 180}, TEX_CONCRETE);
    addBox({140, -360, 0}, {420, 220, 180}, TEX_CONCRETE);
    addBox({-720, 240, 0}, {-540, 420, 84}, TEX_CRATE_WOOD, TEX_CRATE_WOOD, true);
    addBox({540, 240, 0}, {720, 420, 84}, TEX_CRATE_WOOD, TEX_CRATE_WOOD, true);
    addBox({-120, 380, 0}, {120, 460, 68}, TEX_CRATE_WOOD, TEX_CRATE_WOOD, true);

    for (int i = 0; i < 6; ++i) {
        float ox = -220.0f + float(i) * 88.0f;
        ctSpawns.push_back({{ox, -900.0f, 4.0f}, 90.0f});
        tSpawns.push_back({{ox, 560.0f, 4.0f}, -90.0f});
    }

    ctBuyZones.push_back({{-500, -1040, 0}, {500, -700, 200}});
    tBuyZones.push_back({{-500, 460, 0}, {500, 740, 200}});
    vipEscapeZones.push_back({{-240, 660, 0}, {240, 1040, 200}});

    waypoints = {
        {{0, -880, 4}, {}, "ct_spawn"},
        {{0, -440, 4}, {}, "mid_s"},
        {{0, 0, 4}, {}, "mid"},
        {{-660, -120, 4}, {}, "west_deck"},
        {{660, -120, 4}, {}, "east_deck"},
        {{-420, 480, 4}, {}, "nw_deck"},
        {{420, 480, 4}, {}, "ne_deck"},
        {{0, 850, 8}, {}, "vip_escape"}
    };

    buildTrianglesFromBoxes();
    linkWaypointsAuto(600.0f);
}

bool WorldMap::loadBuiltin(const std::string& mapName) {
    clearMap();
    std::string low = mapName;
    for (char& c : low) c = char(std::tolower(static_cast<unsigned char>(c)));

    if (low == "de_dust2" || low == "dust2") {
        buildDust2();
        return true;
    }
    if (low == "cs_office" || low == "office") {
        buildOffice();
        return true;
    }
    if (low == "de_aztec" || low == "aztec") {
        buildAztec();
        return true;
    }
    if (low == "as_oilrig" || low == "oilrig") {
        buildOilrig();
        return true;
    }
    return false;
}

bool WorldMap::loadFromBsp(const std::string& bspPath, const std::string& gameDir) {
    auto bsp = std::make_unique<BspFile>();
    if (!bsp->load(bspPath)) return false;

    clearMap();
    isRealBsp = true;
    fs::path p(bspPath);
    name = p.stem().string();
    std::string low = name;
    for (char& c : low) c = char(std::tolower(static_cast<unsigned char>(c)));
    if (low.rfind("cs_", 0) == 0) mode = GameMode::HostageRescue;
    else if (low.rfind("as_", 0) == 0) mode = GameMode::Assassination;
    else if (low.rfind("de_", 0) == 0) mode = GameMode::BombDefusal;
    else mode = GameMode::Deathmatch;

    // Load external WADs referenced by worldspawn or in gameDir
    std::vector<WadArchive> loadedWads;
    std::string searchDir = gameDir.empty() ? p.parent_path().parent_path().string() : gameDir;
    if (!searchDir.empty() && fs::exists(searchDir)) {
        for (const auto& entry : fs::directory_iterator(searchDir)) {
            if (!entry.is_regular_file()) continue;
            std::string ext = entry.path().extension().string();
            for (char& c : ext) c = char(std::tolower(static_cast<unsigned char>(c)));
            if (ext == ".wad") {
                WadArchive wad;
                if (wad.load(entry.path().string())) {
                    loadedWads.push_back(std::move(wad));
                }
            }
        }
    }

    // Map BSP texture index -> textures vector index
    std::vector<int> bspTexMap(bsp->textures.size(), TEX_CONCRETE);
    for (size_t i = 0; i < bsp->textures.size(); ++i) {
        const auto& mt = bsp->textures[i];
        if (mt.embedded && !mt.texture.pixels.empty()) {
            bspTexMap[i] = int(textures.size());
            textures.push_back(mt.texture);
        } else {
            bool found = false;
            for (const auto& wad : loadedWads) {
                if (const Texture2D* wt = wad.findTexture(mt.name)) {
                    bspTexMap[i] = int(textures.size());
                    textures.push_back(*wt);
                    found = true;
                    break;
                }
            }
            if (!found) {
                if (mt.name.find("crate") != std::string::npos || mt.name.find("wood") != std::string::npos)
                    bspTexMap[i] = TEX_CRATE_WOOD;
                else if (mt.name.find("sand") != std::string::npos || mt.name.find("dust") != std::string::npos)
                    bspTexMap[i] = TEX_SAND_WALL;
                else if (mt.name.find("water") != std::string::npos || mt.name.find("!") == 0)
                    bspTexMap[i] = TEX_WATER;
                else
                    bspTexMap[i] = TEX_CONCRETE;
            }
        }
    }

    // Build triangles from worldspawn faces (model 0)
    Vec3 sun = sunDir.normalized();
    if (!bsp->models.empty()) {
        const BspModel& world = bsp->models[0];
        worldBounds = {world.mins, world.maxs};
        int startFace = std::max(0, world.firstFace);
        int endFace = std::min(int(bsp->faces.size()), world.firstFace + world.numFaces);

        for (int fi = startFace; fi < endFace; ++fi) {
            const BspFace& face = bsp->faces[size_t(fi)];
            if (face.numEdges < 3) continue;
            if (face.texInfo >= bsp->texInfos.size()) continue;
            const BspTexInfo& ti = bsp->texInfos[face.texInfo];

            int texId = TEX_CONCRETE;
            float tw = 64.0f, th = 64.0f;
            bool skipSky = false;
            if (ti.mipTexIndex < bsp->textures.size()) {
                const std::string& tn = bsp->textures[ti.mipTexIndex].name;
                if (tn == "sky" || tn == "aaatrigger" || tn == "clip" || tn == "hint" || tn == "null" || tn == "origin") {
                    skipSky = true;
                }
                texId = bspTexMap[ti.mipTexIndex];
                if (bsp->textures[ti.mipTexIndex].width > 0) tw = float(bsp->textures[ti.mipTexIndex].width);
                if (bsp->textures[ti.mipTexIndex].height > 0) th = float(bsp->textures[ti.mipTexIndex].height);
            }
            if (skipSky) continue;

            std::vector<Vec3> poly;
            poly.reserve(face.numEdges);
            for (uint16_t e = 0; e < face.numEdges; ++e) {
                size_t seIdx = size_t(face.firstEdge) + size_t(e);
                if (seIdx >= bsp->surfEdges.size()) break;
                int32_t se = bsp->surfEdges[seIdx];
                uint16_t vIdx = (se >= 0)
                    ? bsp->edges[size_t(se)].v[0]
                    : bsp->edges[size_t(-se)].v[1];
                if (vIdx < bsp->vertices.size()) poly.push_back(bsp->vertices[vIdx]);
            }
            if (poly.size() < 3) continue;

            Vec3 n{0, 0, 1};
            if (face.planeIndex < bsp->planes.size()) {
                n = bsp->planes[face.planeIndex].normal;
                if (face.side) n = -n;
            }
            float shade = clampf(0.45f + 0.12f * n.z + 0.43f * std::max(0.0f, n.dot(sun)), 0.30f, 1.0f);

            // Sample average lightmap tint if available
            ColorRGBA tint{255, 255, 255, 255};
            if (face.lightOffset >= 0 && size_t(face.lightOffset) + 3 <= bsp->lighting.size()) {
                tint.r = clampByte(int(bsp->lighting[size_t(face.lightOffset)]) + 80);
                tint.g = clampByte(int(bsp->lighting[size_t(face.lightOffset) + 1]) + 80);
                tint.b = clampByte(int(bsp->lighting[size_t(face.lightOffset) + 2]) + 80);
            }

            auto uvOf = [&](const Vec3& v) -> Vec2 {
                return {(v.dot(ti.vecS) + ti.shiftS) / tw, (v.dot(ti.vecT) + ti.shiftT) / th};
            };

            for (size_t k = 1; k + 1 < poly.size(); ++k) {
                WorldTri t;
                t.v0 = poly[0];
                t.v1 = poly[k + 1]; // Flip winding to match our CCW front-face convention
                t.v2 = poly[k];
                t.uv0 = uvOf(t.v0);
                t.uv1 = uvOf(t.v1);
                t.uv2 = uvOf(t.v2);
                t.normal = n;
                t.texId = texId;
                t.shade = shade;
                t.tint = tint;
                t.bounds = {t.v0, t.v0};
                t.bounds.expand(t.v1);
                t.bounds.expand(t.v2);
                triangles.push_back(t);
            }
        }
    }

    // Parse GoldSrc entities (spawns, bomb sites, buy zones, hostages, VIP escape)
    int siteIdx = 0;
    for (const auto& ent : bsp->entities) {
        std::string cls = ent.get("classname");
        auto getBrushBounds = [&]() -> AABB {
            std::string m = ent.get("model");
            if (!m.empty() && m[0] == '*') {
                int mi = std::atoi(m.c_str() + 1);
                if (mi >= 0 && size_t(mi) < bsp->models.size()) {
                    const auto& bm = bsp->models[size_t(mi)];
                    return {bm.mins + bm.origin, bm.maxs + bm.origin};
                }
            }
            Vec3 o = ent.getOrigin();
            return {o - Vec3{128, 128, 64}, o + Vec3{128, 128, 64}};
        };

        if (cls == "info_player_start") {
            ctSpawns.push_back({ent.getOrigin() + Vec3{0, 0, 8}, ent.getYaw()});
            waypoints.push_back({ent.getOrigin() + Vec3{0, 0, 8}, {}, "ct_spawn"});
        } else if (cls == "info_player_deathmatch") {
            tSpawns.push_back({ent.getOrigin() + Vec3{0, 0, 8}, ent.getYaw()});
            waypoints.push_back({ent.getOrigin() + Vec3{0, 0, 8}, {}, "t_spawn"});
        } else if (cls == "func_bomb_target" || cls == "info_bomb_target") {
            AABB z = getBrushBounds();
            std::string lbl = (siteIdx++ == 0) ? "A" : "B";
            bombSites.push_back({lbl, z, z.center()});
            waypoints.push_back({z.center(), {}, lbl == "A" ? "site_a" : "site_b"});
        } else if (cls == "func_buyzone") {
            AABB z = getBrushBounds();
            int team = std::atoi(ent.get("team", "0").c_str());
            if (team == 1) tBuyZones.push_back(z);
            else if (team == 2) ctBuyZones.push_back(z);
            else { tBuyZones.push_back(z); ctBuyZones.push_back(z); }
        } else if (cls == "hostage_entity") {
            Vec3 o = ent.getOrigin();
            hostageSpawns.push_back(o);
            waypoints.push_back({o, {}, "hostage"});
        } else if (cls == "func_hostage_rescue") {
            AABB z = getBrushBounds();
            hostageRescueZones.push_back(z);
            waypoints.push_back({z.center(), {}, "rescue"});
        } else if (cls == "func_vip_safetyzone") {
            AABB z = getBrushBounds();
            vipEscapeZones.push_back(z);
            waypoints.push_back({z.center(), {}, "vip_escape"});
        }
    }

    if (ctSpawns.empty()) ctSpawns.push_back({{0, 128, 32}, -90.0f});
    if (tSpawns.empty()) tSpawns.push_back({{0, -128, 32}, 90.0f});
    if (ctBuyZones.empty()) ctBuyZones.push_back({ctSpawns[0].pos - Vec3{300, 300, 128}, ctSpawns[0].pos + Vec3{300, 300, 128}});
    if (tBuyZones.empty()) tBuyZones.push_back({tSpawns[0].pos - Vec3{300, 300, 128}, tSpawns[0].pos + Vec3{300, 300, 128}});

    bspData = std::move(bsp);
    linkWaypointsAuto(720.0f);
    return true;
}

RayHit WorldMap::traceRay(const Vec3& origin, const Vec3& dir, float maxDist, int ignoreBox) const {
    RayHit best;
    best.dist = maxDist;

    if (isRealBsp && bspData) {
        float frac = 1.0f;
        Vec3 n;
        if (bspData->traceRay(origin, origin + dir * maxDist, frac, n)) {
            best.hit = true;
            best.dist = frac * maxDist;
            best.point = origin + dir * best.dist;
            best.normal = n;
        }
        return best;
    }

    for (size_t i = 0; i < boxes.size(); ++i) {
        if (int(i) == ignoreBox) continue;
        float t = 0.0f;
        Vec3 n;
        if (boxes[i].bounds.intersectRay(origin, dir, best.dist, t, n)) {
            best.hit = true;
            best.dist = t;
            best.point = origin + dir * t;
            best.normal = n;
            best.penetrable = boxes[i].penetrable;
            best.boxIndex = int(i);
        }
    }
    return best;
}

bool WorldMap::hasLineOfSight(const Vec3& a, const Vec3& b) const {
    Vec3 d = b - a;
    float len = d.length();
    if (len < 1e-3f) return true;
    RayHit h = traceRay(a, d / len, len - 1.0f);
    return !h.hit;
}

bool WorldMap::overlapsSolid(const AABB& box) const {
    if (isRealBsp && bspData) {
        // Sample 8 corners + center against BSP hull 0
        Vec3 c = box.center();
        if (bspData->pointContents(c, 0) == -2) return true;
        for (int ix = 0; ix < 2; ++ix)
            for (int iy = 0; iy < 2; ++iy)
                for (int iz = 0; iz < 2; ++iz) {
                    Vec3 p{ix ? box.max.x : box.min.x,
                           iy ? box.max.y : box.min.y,
                           iz ? box.max.z : box.min.z};
                    if (bspData->pointContents(p, 0) == -2) return true;
                }
        return false;
    }
    for (const auto& b : boxes) {
        if (b.bounds.intersects(box)) return true;
    }
    return false;
}

float WorldMap::findFloorZ(const Vec3& pos, float maxDrop) const {
    RayHit h = traceRay(pos + Vec3{0, 0, 16}, {0, 0, -1}, maxDrop + 16.0f);
    if (h.hit) return h.point.z;
    return pos.z;
}

int WorldMap::findNearestWaypoint(const Vec3& pos) const {
    int best = -1;
    float bestD = 1e30f;
    for (size_t i = 0; i < waypoints.size(); ++i) {
        float d = dist3D(pos, waypoints[i].pos);
        if (d < bestD) {
            bestD = d;
            best = int(i);
        }
    }
    return best;
}

int WorldMap::findNextWaypoint(int fromWp, int toWp) const {
    if (fromWp < 0 || toWp < 0 || fromWp == toWp) return toWp;
    if (size_t(fromWp) >= waypoints.size() || size_t(toWp) >= waypoints.size()) return -1;

    std::vector<int> prev(waypoints.size(), -1);
    std::queue<int> q;
    q.push(fromWp);
    prev[size_t(fromWp)] = fromWp;

    while (!q.empty()) {
        int cur = q.front();
        q.pop();
        if (cur == toWp) break;
        for (int nb : waypoints[size_t(cur)].neighbors) {
            if (prev[size_t(nb)] == -1) {
                prev[size_t(nb)] = cur;
                q.push(nb);
            }
        }
    }

    if (prev[size_t(toWp)] == -1) return toWp;
    int step = toWp;
    while (prev[size_t(step)] != fromWp && prev[size_t(step)] != step) {
        step = prev[size_t(step)];
    }
    return step;
}

} // namespace cs15
