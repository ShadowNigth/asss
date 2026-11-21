#include "cs15/weapons.hpp"

#include <algorithm>
#include <cctype>

namespace cs15 {

static const WeaponSpec kWeaponSpecs[static_cast<size_t>(WeaponId::COUNT)] = {
    // None
    {WeaponId::None, "none", "None", WeaponSlot::Knife, Team::Spectator,
     0, 0, 1.0f, 1.0f, 1, 1.0f, 0.0f, false, false, 0, 0, 250.0f,
     0.0f, 0.0f, 0.0f, 0.0f, 0.0f, false, false, 0, 0.0f, 0, 0, SoundEventId::None},

    // Knife
    {WeaponId::Knife, "knife", "Combat Knife", WeaponSlot::Knife, Team::Spectator,
     0, 20, 1.7f, 1.0f, 1, 0.40f, 0.0f, false, true, 0, 0, 250.0f,
     0.0f, 0.0f, 0.0f, 0.0f, 0.0f, false, false, 0, 0.0f, 0, 0, SoundEventId::KnifeSlash},

    // Pistols (Menu 1)
    {WeaponId::Glock18, "glock18", "9x19mm Sidearm", WeaponSlot::Secondary, Team::Spectator,
     400, 25, 1.05f, 0.75f, 1, 0.15f, 2.2f, false, false, 20, 120, 250.0f,
     0.012f, 0.024f, 0.08f, 1.0f, 0.35f, false, true, 0, 0.0f, 1, 1, SoundEventId::FirePistol},

    {WeaponId::USP, "usp", "K&M .45 Tactical", WeaponSlot::Secondary, Team::Spectator,
     500, 34, 1.0f, 0.79f, 1, 0.15f, 2.7f, false, false, 12, 100, 250.0f,
     0.010f, 0.024f, 0.08f, 1.2f, 0.35f, true, false, 0, 0.0f, 1, 2, SoundEventId::FirePistol},

    {WeaponId::P228, "p228", "228 Compact", WeaponSlot::Secondary, Team::Spectator,
     600, 32, 1.25f, 0.80f, 1, 0.15f, 2.7f, false, false, 13, 52, 250.0f,
     0.011f, 0.025f, 0.08f, 1.3f, 0.40f, false, false, 0, 0.0f, 1, 3, SoundEventId::FirePistol},

    {WeaponId::Deagle, "deagle", "Night Hawk .50C", WeaponSlot::Secondary, Team::Spectator,
     650, 54, 1.50f, 0.81f, 1, 0.225f, 2.2f, false, false, 7, 35, 250.0f,
     0.008f, 0.040f, 0.12f, 2.8f, 0.70f, false, false, 0, 0.60f, 1, 4, SoundEventId::FireDeagle},

    {WeaponId::FiveSeven, "fiveseven", "ES Five-Seven", WeaponSlot::Secondary, Team::CounterTerrorist,
     750, 25, 1.50f, 0.885f, 1, 0.15f, 2.7f, false, false, 20, 100, 250.0f,
     0.010f, 0.022f, 0.08f, 1.1f, 0.30f, false, false, 0, 0.35f, 1, 5, SoundEventId::FirePistol},

    {WeaponId::Elite, "elite", ".40 Dual Elites", WeaponSlot::Secondary, Team::Terrorist,
     1000, 36, 1.05f, 0.75f, 1, 0.12f, 4.5f, false, false, 30, 120, 250.0f,
     0.014f, 0.028f, 0.09f, 1.3f, 0.55f, false, false, 0, 0.0f, 1, 5, SoundEventId::FirePistol},

    // Shotguns (Menu 2)
    {WeaponId::M3, "m3", "Leone 12 Gauge Super", WeaponSlot::Primary, Team::Spectator,
     1700, 22, 1.0f, 0.70f, 9, 0.875f, 0.55f, true, false, 8, 32, 230.0f,
     0.068f, 0.020f, 0.06f, 4.5f, 1.0f, false, false, 0, 0.0f, 2, 1, SoundEventId::FireShotgun},

    {WeaponId::XM1014, "xm1014", "Leone YG1265 Auto", WeaponSlot::Primary, Team::Spectator,
     3000, 20, 1.0f, 0.70f, 6, 0.25f, 0.45f, true, true, 7, 32, 240.0f,
     0.072f, 0.025f, 0.07f, 3.2f, 0.9f, false, false, 0, 0.0f, 2, 2, SoundEventId::FireShotgun},

    // SMGs (Menu 3)
    {WeaponId::TMP, "tmp", "Schmidt Machine Pistol", WeaponSlot::Primary, Team::CounterTerrorist,
     1250, 20, 1.0f, 0.85f, 1, 0.07f, 2.1f, false, true, 30, 120, 250.0f,
     0.018f, 0.020f, 0.06f, 0.8f, 0.45f, false, false, 0, 0.0f, 3, 1, SoundEventId::FireSilenced},

    {WeaponId::MAC10, "mac10", "Ingram MAC-10", WeaponSlot::Primary, Team::Terrorist,
     1400, 29, 0.95f, 0.82f, 1, 0.07f, 3.1f, false, true, 30, 100, 250.0f,
     0.022f, 0.025f, 0.07f, 1.1f, 0.65f, false, false, 0, 0.0f, 3, 1, SoundEventId::FireSMG},

    {WeaponId::MP5, "mp5", "K&M Sub-Machine Gun", WeaponSlot::Primary, Team::Spectator,
     1500, 26, 1.0f, 0.84f, 1, 0.075f, 2.6f, false, true, 30, 120, 250.0f,
     0.014f, 0.020f, 0.06f, 0.9f, 0.45f, false, false, 0, 0.0f, 3, 2, SoundEventId::FireSMG},

    {WeaponId::UMP45, "ump45", "K&M UMP45", WeaponSlot::Primary, Team::Spectator,
     1700, 30, 1.0f, 0.82f, 1, 0.10f, 3.5f, false, true, 25, 100, 250.0f,
     0.015f, 0.022f, 0.07f, 1.2f, 0.50f, false, false, 0, 0.0f, 3, 3, SoundEventId::FireSMG},

    {WeaponId::P90, "p90", "ES C90", WeaponSlot::Primary, Team::Spectator,
     2350, 21, 1.50f, 0.885f, 1, 0.066f, 3.3f, false, true, 50, 100, 245.0f,
     0.018f, 0.022f, 0.06f, 0.85f, 0.55f, false, false, 0, 0.30f, 3, 4, SoundEventId::FireSMG},

    // Rifles (Menu 4)
    {WeaponId::AK47, "ak47", "CV-47 (AK-47)", WeaponSlot::Primary, Team::Terrorist,
     2500, 36, 1.55f, 0.98f, 1, 0.0955f, 2.45f, false, true, 30, 90, 221.0f,
     0.006f, 0.055f, 0.16f, 2.1f, 0.85f, false, false, 0, 0.72f, 4, 1, SoundEventId::FireAK47},

    {WeaponId::M4A1, "m4a1", "Maverick M4A1 Carbine", WeaponSlot::Primary, Team::CounterTerrorist,
     3100, 33, 1.40f, 0.97f, 1, 0.0875f, 3.05f, false, true, 30, 90, 230.0f,
     0.005f, 0.048f, 0.14f, 1.65f, 0.65f, true, false, 0, 0.68f, 4, 3, SoundEventId::FireM4A1},

    {WeaponId::Scout, "scout", "Schmidt Scout", WeaponSlot::Primary, Team::Spectator,
     2750, 75, 1.70f, 0.98f, 1, 1.25f, 2.0f, false, false, 10, 90, 260.0f,
     0.002f, 0.050f, 0.09f, 3.0f, 0.40f, false, false, 2, 0.75f, 4, 2, SoundEventId::FireAWP},

    {WeaponId::SG552, "sg552", "Krieg 552 Commando", WeaponSlot::Primary, Team::Terrorist,
     3500, 33, 1.40f, 0.955f, 1, 0.0825f, 3.1f, false, true, 30, 90, 235.0f,
     0.006f, 0.050f, 0.15f, 1.85f, 0.75f, false, false, 1, 0.68f, 4, 2, SoundEventId::FireAK47},

    {WeaponId::AUG, "aug", "Bullpup (Steyr AUG)", WeaponSlot::Primary, Team::CounterTerrorist,
     3500, 32, 1.40f, 0.96f, 1, 0.0825f, 3.3f, false, true, 30, 90, 240.0f,
     0.005f, 0.048f, 0.14f, 1.70f, 0.65f, false, false, 1, 0.68f, 4, 4, SoundEventId::FireM4A1},

    {WeaponId::AWP, "awp", "Magnum Sniper Rifle", WeaponSlot::Primary, Team::Spectator,
     4750, 115, 1.95f, 0.99f, 1, 1.45f, 2.9f, false, false, 10, 30, 210.0f,
     0.001f, 0.095f, 0.22f, 5.5f, 0.60f, false, false, 2, 0.85f, 4, 6, SoundEventId::FireAWP},

    {WeaponId::G3SG1, "g3sg1", "D3/AU-1 Auto-Sniper", WeaponSlot::Primary, Team::Terrorist,
     5000, 80, 1.65f, 0.98f, 1, 0.25f, 3.5f, false, true, 20, 90, 210.0f,
     0.004f, 0.070f, 0.18f, 2.4f, 0.55f, false, false, 2, 0.78f, 4, 5, SoundEventId::FireAWP},

    {WeaponId::SG550, "sg550", "Krieg 550 Commando", WeaponSlot::Primary, Team::CounterTerrorist,
     4200, 70, 1.45f, 0.98f, 1, 0.25f, 3.3f, false, true, 30, 90, 210.0f,
     0.004f, 0.068f, 0.17f, 2.1f, 0.50f, false, false, 2, 0.75f, 4, 5, SoundEventId::FireAWP},

    // Machine Gun (Menu 5)
    {WeaponId::M249, "m249", "ES M249 Para", WeaponSlot::Primary, Team::Spectator,
     5750, 32, 1.50f, 0.97f, 1, 0.08f, 4.7f, false, true, 100, 200, 220.0f,
     0.012f, 0.060f, 0.18f, 2.0f, 1.05f, false, false, 0, 0.72f, 5, 1, SoundEventId::FireM249},

    // Grenades
    {WeaponId::HEGrenade, "hegrenade", "HE Grenade", WeaponSlot::Grenade, Team::Spectator,
     300, 98, 1.0f, 1.0f, 1, 1.0f, 0.0f, false, false, 1, 0, 250.0f,
     0.0f, 0.0f, 0.0f, 0.0f, 0.0f, false, false, 0, 0.0f, 8, 4, SoundEventId::None},

    {WeaponId::Flashbang, "flashbang", "Flashbang", WeaponSlot::Grenade, Team::Spectator,
     200, 0, 1.0f, 1.0f, 1, 1.0f, 0.0f, false, false, 1, 0, 250.0f,
     0.0f, 0.0f, 0.0f, 0.0f, 0.0f, false, false, 0, 0.0f, 8, 3, SoundEventId::None},

    {WeaponId::SmokeGrenade, "smokegrenade", "Smoke Grenade", WeaponSlot::Grenade, Team::Spectator,
     300, 0, 1.0f, 1.0f, 1, 1.0f, 0.0f, false, false, 1, 0, 250.0f,
     0.0f, 0.0f, 0.0f, 0.0f, 0.0f, false, false, 0, 0.0f, 8, 5, SoundEventId::None},

    // C4
    {WeaponId::C4, "c4", "C4 Explosive", WeaponSlot::C4, Team::Terrorist,
     0, 500, 1.0f, 1.0f, 1, 1.0f, 0.0f, false, false, 1, 0, 250.0f,
     0.0f, 0.0f, 0.0f, 0.0f, 0.0f, false, false, 0, 0.0f, 0, 0, SoundEventId::C4Plant},
};

const WeaponSpec& getWeaponSpec(WeaponId id) {
    size_t idx = static_cast<size_t>(id);
    if (idx >= static_cast<size_t>(WeaponId::COUNT)) idx = 0;
    return kWeaponSpecs[idx];
}

WeaponId findWeaponByName(const std::string& name) {
    std::string low = name;
    for (char& c : low) c = char(std::tolower(static_cast<unsigned char>(c)));
    if (low.rfind("weapon_", 0) == 0) low = low.substr(7);
    if (low == "ak" || low == "cv47") return WeaponId::AK47;
    if (low == "m4" || low == "colt") return WeaponId::M4A1;
    if (low == "glock") return WeaponId::Glock18;
    if (low == "mp5n" || low == "mp5navy") return WeaponId::MP5;
    if (low == "he") return WeaponId::HEGrenade;
    if (low == "flash") return WeaponId::Flashbang;
    if (low == "smoke") return WeaponId::SmokeGrenade;

    for (size_t i = 1; i < static_cast<size_t>(WeaponId::COUNT); ++i) {
        if (low == kWeaponSpecs[i].codeName) return kWeaponSpecs[i].id;
    }
    return WeaponId::None;
}

std::vector<BuyMenuItem> getBuyCategoryItems(int category, Team team) {
    std::vector<BuyMenuItem> items;
    if (category == 8) {
        items.push_back({1, "Kevlar Vest", 650, WeaponId::None, 1});
        items.push_back({2, "Kevlar + Helmet", 1000, WeaponId::None, 2});
        items.push_back({3, "Flashbang", 200, WeaponId::Flashbang, 3});
        items.push_back({4, "HE Grenade", 300, WeaponId::HEGrenade, 4});
        items.push_back({5, "Smoke Grenade", 300, WeaponId::SmokeGrenade, 5});
        if (team == Team::CounterTerrorist) {
            items.push_back({6, "Defusal Kit", 200, WeaponId::None, 6});
        }
        items.push_back({7, "NightVision", 1250, WeaponId::None, 7});
        return items;
    }

    int slotNum = 1;
    for (size_t i = 1; i < static_cast<size_t>(WeaponId::COUNT); ++i) {
        const auto& w = kWeaponSpecs[i];
        if (w.buyCategory != category) continue;
        if (w.teamOnly != Team::Spectator && w.teamOnly != team) continue;
        items.push_back({slotNum++, w.displayName, w.price, w.id, 0});
    }
    return items;
}

} // namespace cs15
