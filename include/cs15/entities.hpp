#pragma once

#include "cs15/map.hpp"
#include "cs15/math.hpp"
#include "cs15/weapons.hpp"

#include <string>
#include <vector>

namespace cs15 {

struct GrenadeEntity {
    WeaponId type = WeaponId::HEGrenade;
    int ownerId = -1;
    Team ownerTeam = Team::Terrorist;
    Vec3 pos;
    Vec3 vel;
    float fuse = 1.6f;
    bool active = true;
};

struct SmokeCloud {
    Vec3 pos;
    float radius = 140.0f;
    float life = 14.0f;
    float age = 0.0f;
};

struct PlantedBomb {
    bool planted = false;
    bool exploded = false;
    bool defused = false;
    Vec3 pos;
    std::string siteLabel = "A";
    float timer = 45.0f;
    float beepTimer = 1.0f;
    int planterId = -1;
};

struct HostageEntity {
    int id = 0;
    Vec3 pos;
    float yaw = 0.0f;
    bool alive = true;
    bool rescued = false;
    int health = 100;
    int followingPlayerId = -1;
    float walkCycle = 0.0f;
};

struct DroppedWeapon {
    WeaponId id = WeaponId::None;
    int clip = 0;
    int reserve = 0;
    bool silenced = false;
    Vec3 pos;
    bool isC4 = false;
};

struct BulletTracer {
    Vec3 start;
    Vec3 end;
    float life = 0.08f;
    float maxLife = 0.08f;
    ColorRGBA color{255, 232, 160, 255};
};

struct Particle {
    Vec3 pos;
    Vec3 vel;
    float life = 0.4f;
    float maxLife = 0.4f;
    float size = 4.0f;
    ColorRGBA color{220, 180, 100, 255};
};

void stepGrenadePhysics(GrenadeEntity& g, const WorldMap& map, float dt, float gravity);

} // namespace cs15
