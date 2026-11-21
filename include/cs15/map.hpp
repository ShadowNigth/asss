#pragma once

#include "cs15/bsp_loader.hpp"
#include "cs15/math.hpp"
#include "cs15/wad_loader.hpp"

#include <memory>
#include <string>
#include <vector>

namespace cs15 {

enum class GameMode : uint8_t {
    BombDefusal = 0,   // de_
    HostageRescue = 1, // cs_
    Assassination = 2, // as_
    Deathmatch = 3     // fy_ / other
};

enum BuiltinTexId : int {
    TEX_SAND_WALL = 0,
    TEX_SAND_FLOOR,
    TEX_CRATE_WOOD,
    TEX_DOOR_METAL,
    TEX_CONCRETE,
    TEX_DARK_STONE,
    TEX_SITE_A,
    TEX_SITE_B,
    TEX_OFFICE_WALL,
    TEX_OFFICE_FLOOR,
    TEX_SNOW,
    TEX_AZTEC_STONE,
    TEX_WATER,
    TEX_METAL_DECK,
    TEX_HELIPAD,
    TEX_COUNT
};

struct WorldBox {
    AABB bounds;
    int texId = TEX_SAND_WALL;
    int topTexId = -1; // -1 = use texId
    float uvScale = 1.0f / 96.0f;
    bool penetrable = false; // crates/doors allow rifle wallbang
    ColorRGBA tint{255, 255, 255, 255};
};

struct WorldTri {
    Vec3 v0, v1, v2;
    Vec2 uv0, uv1, uv2;
    Vec3 normal;
    int texId = 0;
    float shade = 1.0f; // precomputed directional + ambient lighting
    ColorRGBA tint{255, 255, 255, 255};
    AABB bounds;
};

struct SpawnPoint {
    Vec3 pos;
    float yaw = 0.0f;
};

struct BombSite {
    std::string label; // "A" or "B"
    AABB zone;
    Vec3 center;
};

struct Waypoint {
    Vec3 pos;
    std::vector<int> neighbors;
    std::string tag;
};

struct RayHit {
    bool hit = false;
    float dist = 0.0f;
    Vec3 point;
    Vec3 normal;
    bool penetrable = false;
    int boxIndex = -1;
};

class WorldMap {
public:
    WorldMap();

    bool loadBuiltin(const std::string& mapName);
    bool loadFromBsp(const std::string& bspPath, const std::string& gameDir = "");

    static std::vector<std::string> builtinMapNames();

    // Raycast against world geometry
    RayHit traceRay(const Vec3& origin, const Vec3& dir, float maxDist, int ignoreBox = -1) const;
    bool hasLineOfSight(const Vec3& a, const Vec3& b) const;

    // Collision helpers
    bool overlapsSolid(const AABB& box) const;
    float findFloorZ(const Vec3& pos, float maxDrop = 256.0f) const;

    // Navigation helper (BFS shortest next waypoint)
    int findNearestWaypoint(const Vec3& pos) const;
    int findNextWaypoint(int fromWp, int toWp) const;

    std::string name;
    GameMode mode = GameMode::BombDefusal;
    bool isRealBsp = false;

    ColorRGBA skyTop{65, 115, 185, 255};
    ColorRGBA skyHorizon{215, 195, 160, 255};
    ColorRGBA fogColor{200, 182, 148, 255};
    Vec3 sunDir{0.55f, 0.35f, 0.76f};
    AABB worldBounds{{-2048, -2048, -256}, {2048, 2048, 1024}};

    std::vector<Texture2D> textures;
    std::vector<WorldBox> boxes;
    std::vector<WorldTri> triangles;

    std::vector<SpawnPoint> ctSpawns;
    std::vector<SpawnPoint> tSpawns;
    std::vector<AABB> ctBuyZones;
    std::vector<AABB> tBuyZones;
    std::vector<BombSite> bombSites;
    std::vector<Vec3> hostageSpawns;
    std::vector<AABB> hostageRescueZones;
    std::vector<AABB> vipEscapeZones;
    std::vector<Waypoint> waypoints;

    std::unique_ptr<BspFile> bspData;

private:
    void initProceduralTextures();
    void clearMap();
    void addBox(const Vec3& mn, const Vec3& mx, int texId, int topTexId = -1,
                bool penetrable = false, float uvScale = 1.0f / 96.0f,
                ColorRGBA tint = {255, 255, 255, 255});
    void addStairs(const Vec3& mn, const Vec3& mx, int steps, int dirAxis, int dirSign, int texId);
    void buildTrianglesFromBoxes();
    void linkWaypointsAuto(float maxDist = 480.0f);

    void buildDust2();
    void buildOffice();
    void buildAztec();
    void buildOilrig();
};

} // namespace cs15
