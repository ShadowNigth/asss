#pragma once

#include "cs15/map.hpp"
#include "cs15/math.hpp"
#include "cs15/weapons.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace cs15 {

// Player movement constants (GoldSrc / CS 1.5 authentic values)
constexpr float PLAYER_HALF_WIDTH    = 16.0f;
constexpr float PLAYER_STAND_HEIGHT  = 72.0f;
constexpr float PLAYER_CROUCH_HEIGHT = 44.0f;
constexpr float PLAYER_EYE_STAND     = 62.0f;
constexpr float PLAYER_EYE_CROUCH    = 36.0f;
constexpr float PLAYER_STEP_HEIGHT   = 18.0f;
constexpr float PLAYER_JUMP_SPEED    = 268.328f; // sqrt(2 * 800 * 45)

enum class HitZone : uint8_t {
    None = 0,
    Head,
    Chest,
    Stomach,
    Limb
};

enum class ViewAnim : uint8_t {
    Idle = 0,
    Draw,
    Shoot,
    Reload,
    SilencerAdd,
    SilencerRemove
};

struct InputState {
    bool forward = false;
    bool backward = false;
    bool left = false;
    bool right = false;
    bool jump = false;
    bool crouch = false;
    bool walk = false;
    bool fire = false;
    bool firePressed = false;
    bool altFire = false;
    bool altFirePressed = false;
    bool reload = false;
    bool use = false;
    bool drop = false;
    float yawDelta = 0.0f;
    float pitchDelta = 0.0f;
};

struct WeaponInstance {
    WeaponId id = WeaponId::None;
    int clip = 0;
    int reserve = 0;
    bool silenced = false;
    bool burstMode = false;
};

struct Player {
    int id = 0;
    std::string name = "Player";
    bool isBot = false;
    bool isHuman = false;
    Team team = Team::CounterTerrorist;
    int modelClass = 0; // 0..3 classic CS 1.5 classes
    bool isVIP = false;

    bool alive = true;
    int health = 100;
    int armor = 0;
    bool hasHelmet = false;
    bool hasDefuseKit = false;
    bool hasNightVision = false;
    bool nightVisionOn = false;
    int money = 800;

    int kills = 0;
    int deaths = 0;
    int ping = 12;

    // Transform & Physics
    Vec3 pos{0, 0, 0};      // Feet center
    Vec3 vel{0, 0, 0};
    float yaw = 0.0f;
    float pitch = 0.0f;
    bool onGround = false;
    bool crouching = false;
    bool noclip = false;
    bool godMode = false;
    float height = PLAYER_STAND_HEIGHT;
    float eyeHeight = PLAYER_EYE_STAND;
    float stepSoundTimer = 0.0f;
    float walkCycle = 0.0f;
    float stamina = 0.0f; // CS 1.5 jump/landing slowdown

    // Inventory
    WeaponInstance primary;
    WeaponInstance secondary;
    WeaponInstance knife;
    int heCount = 0;
    int flashCount = 0;
    int smokeCount = 0;
    WeaponId activeGrenade = WeaponId::HEGrenade;
    bool hasC4 = false;

    WeaponSlot activeSlot = WeaponSlot::Secondary;
    WeaponSlot lastSlot = WeaponSlot::Knife;

    // Weapon runtime state
    float nextAttackTime = 0.0f;
    float reloadTimer = 0.0f;
    bool reloading = false;
    int zoomLevel = 0;
    float recoilKickPitch = 0.0f;
    float recoilKickYaw = 0.0f;
    float accuracyPenalty = 0.0f;
    int shotsFired = 0;
    float muzzleFlashTimer = 0.0f;
    float viewKickBack = 0.0f;
    ViewAnim vmAnim = ViewAnim::Draw;
    float vmAnimTime = 0.0f;

    // Actions & Status Effects
    float flashBlind = 0.0f;      // 0..1 whiteout
    float damageFlash = 0.0f;     // 0..1 red hit flash
    float damageDirYaw = 0.0f;
    bool planting = false;
    float plantProgress = 0.0f;
    bool defusing = false;
    float defuseProgress = 0.0f;
    float deathTimer = 0.0f;
    bool inBuyZone = false;
    bool inBombSite = false;

    Vec3 eyePos() const { return {pos.x, pos.y, pos.z + eyeHeight}; }
    AABB boundingBox() const {
        return {{pos.x - PLAYER_HALF_WIDTH, pos.y - PLAYER_HALF_WIDTH, pos.z},
                {pos.x + PLAYER_HALF_WIDTH, pos.y + PLAYER_HALF_WIDTH, pos.z + height}};
    }

    WeaponId activeWeaponId() const;
    WeaponInstance* activeWeaponInst();
    const WeaponInstance* activeWeaponInst() const;
    float currentMaxSpeed() const;
    float currentFOV() const;

    void resetForRound(const SpawnPoint& sp, bool fullReset);
    void giveWeapon(WeaponId id);
    void selectSlot(WeaponSlot slot);
    void toggleLastSlot();
    void cycleSlot(int dir);

    // GoldSrc PM_Move physics step
    bool moveStep(const WorldMap& map, const InputState& in, float dt,
                  float gravity, bool frozen);

    // Multi-zone hitbox ray intersection
    bool raycastHitbox(const Vec3& origin, const Vec3& dir, float maxDist,
                       float& tOut, HitZone& zoneOut) const;
};

} // namespace cs15
