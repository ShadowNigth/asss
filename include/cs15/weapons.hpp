#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace cs15 {

enum class Team : uint8_t {
    Spectator = 0,
    Terrorist = 1,
    CounterTerrorist = 2
};

enum class WeaponSlot : uint8_t {
    Primary   = 1,
    Secondary = 2,
    Knife     = 3,
    Grenade   = 4,
    C4        = 5
};

enum class WeaponId : uint8_t {
    None = 0,
    Knife,
    // Pistols (Menu 1)
    Glock18,
    USP,
    P228,
    Deagle,
    FiveSeven,
    Elite,
    // Shotguns (Menu 2)
    M3,
    XM1014,
    // SMGs (Menu 3)
    TMP,
    MAC10,
    MP5,
    UMP45,
    P90,
    // Rifles (Menu 4)
    AK47,
    M4A1,
    Scout,
    SG552,
    AUG,
    AWP,
    G3SG1,
    SG550,
    // Machine Gun (Menu 5)
    M249,
    // Grenades (Slot 4)
    HEGrenade,
    Flashbang,
    SmokeGrenade,
    // Objective (Slot 5)
    C4,
    COUNT
};

enum class SoundEventId : uint8_t {
    None = 0,
    FirePistol,
    FireSilenced,
    FireDeagle,
    FireShotgun,
    FireSMG,
    FireAK47,
    FireM4A1,
    FireAWP,
    FireM249,
    KnifeSlash,
    KnifeHit,
    Reload,
    DryFire,
    HeadshotDink,
    HitFlesh,
    Footstep,
    C4Beep,
    C4Plant,
    C4Defuse,
    C4Explode,
    HEExplode,
    FlashBang,
    SmokePop,
    BuyItem,
    ZoomClick,
    RadioGo,
    RadioBombPlanted,
    RadioBombDefused,
    RadioCTWin,
    RadioTWin,
    RadioHostageRescued
};

struct WeaponSpec {
    WeaponId id = WeaponId::None;
    const char* codeName = "";
    const char* displayName = "";
    WeaponSlot slot = WeaponSlot::Primary;
    Team teamOnly = Team::Spectator; // Spectator means both teams can buy

    int price = 0;
    int damage = 0;
    float armorRatio = 1.0f;       // CS 1.5 armor penetration (e.g. 1.55 for AK, 1.95 for AWP)
    float rangeModifier = 0.98f;   // Damage retention per 500 units
    int pellets = 1;               // >1 for shotguns
    float cycleTime = 0.1f;        // Seconds between shots
    float reloadTime = 2.5f;       // Seconds to reload
    bool shellReload = false;      // True for M3 / XM1014
    bool automatic = true;

    int clipSize = 0;
    int maxReserve = 0;
    float maxSpeed = 250.0f;       // Player run speed while holding weapon (CS 1.5 units/sec)

    float baseSpread = 0.01f;      // Base angular spread (radians)
    float moveSpread = 0.04f;      // Extra spread when running
    float jumpSpread = 0.12f;      // Extra spread in air
    float recoilPitch = 1.2f;      // Upward kick per shot (degrees)
    float recoilYaw = 0.35f;       // Horizontal kick per shot (degrees)

    bool hasSilencer = false;      // USP, M4A1
    bool hasBurst = false;         // Glock18
    int zoomLevels = 0;            // 1 = AUG/SG552, 2 = Scout/AWP/G3SG1/SG550
    float wallPenetration = 0.0f;  // 0 = none, 0.5..0.85 = bullet retention through thin walls

    int buyCategory = 0;           // 1..5
    int buySlot = 0;               // 1..6
    SoundEventId fireSound = SoundEventId::FirePistol;
};

const WeaponSpec& getWeaponSpec(WeaponId id);
WeaponId findWeaponByName(const std::string& name);

struct BuyMenuItem {
    int slot = 0;
    std::string label;
    int price = 0;
    WeaponId weapon = WeaponId::None;
    int equipId = 0; // 1=Kevlar, 2=Kevlar+Helm, 3=Flash, 4=HE, 5=Smoke, 6=Defuser, 7=NVG
};

std::vector<BuyMenuItem> getBuyCategoryItems(int category, Team team);

} // namespace cs15
