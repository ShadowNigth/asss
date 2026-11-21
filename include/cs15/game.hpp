#pragma once

#include "cs15/bot.hpp"
#include "cs15/cvar.hpp"
#include "cs15/entities.hpp"
#include "cs15/map.hpp"
#include "cs15/math.hpp"
#include "cs15/model_manager.hpp"
#include "cs15/player.hpp"
#include "cs15/weapons.hpp"

#include <string>
#include <vector>

namespace cs15 {

enum class RoundPhase : uint8_t {
    FreezeTime = 0,
    Live = 1,
    RoundEnd = 2
};

struct KillFeedEntry {
    std::string killer;
    Team killerTeam = Team::Spectator;
    std::string victim;
    Team victimTeam = Team::Spectator;
    std::string weapon;
    bool headshot = false;
    float timeLeft = 6.0f;
};

struct SoundPacket {
    SoundEventId id = SoundEventId::None;
    uint8_t volume = 255; // 0..255
    int8_t pan = 0;       // -127 left .. +127 right
    uint8_t pitch = 100;  // 100 = 1.0x
};

struct UIState {
    bool buyMenuOpen = false;
    int buyCategory = 0; // 0 = main buy menu, 1..5, 8 = subcategories
    bool teamMenuOpen = false;
    bool scoreboardOpen = false;
    bool consoleOpen = false;
    std::string consoleInput;
    std::string centerBanner;
    float centerBannerTimer = 0.0f;
    std::string radioText;
    float radioTextTimer = 0.0f;
};

class Game {
public:
    Game();

    bool loadMap(const std::string& mapNameOrPath, const std::string& gameDir = "");
    void startNewMatch();
    void startRound(bool fullReset = false);

    // Advance entire CS 1.5 simulation by dt seconds
    void update(float dt, const InputState& localInput);

    // Player discrete actions
    void localSelectSlot(WeaponSlot slot);
    void localToggleLastWeapon();
    void localCycleWeapon(int dir);
    void localToggleNightVision();
    void localToggleBuyMenu();
    void localToggleTeamMenu();
    void localHandleMenuKey(int numKey); // 0..9
    void localJoinTeam(Team team, int modelClass = 0);
    void localExecuteConsole(const std::string& cmd);

    // Economy & Buy helpers
    bool buyWeapon(Player& p, WeaponId id);
    bool buyAmmo(Player& p, bool primary);
    bool buyEquipment(Player& p, int equipId);

    // Sound queue consumed by frontend
    std::vector<SoundPacket> drainSoundEvents();

    // Accessors
    const WorldMap& map() const { return map_; }
    WorldMap& map() { return map_; }
    const ModelManager& models() const { return models_; }
    ModelManager& models() { return models_; }
    const Console& console() const { return console_; }
    Console& console() { return console_; }
    const std::vector<Player>& players() const { return players_; }
    std::vector<Player>& players() { return players_; }
    Player* findPlayer(int id);
    const Player* findPlayer(int id) const;
    Player& localPlayer() { return players_[0]; }
    const Player& localPlayer() const { return players_[0]; }
    const Player& viewPlayer() const; // local player or spectated teammate if dead

    RoundPhase roundPhase() const { return roundPhase_; }
    float roundTimer() const { return roundTimer_; }
    int roundNumber() const { return roundNumber_; }
    int ctScore() const { return ctScore_; }
    int tScore() const { return tScore_; }

    const PlantedBomb& bomb() const { return bomb_; }
    const std::vector<HostageEntity>& hostages() const { return hostages_; }
    const std::vector<GrenadeEntity>& grenades() const { return grenades_; }
    const std::vector<SmokeCloud>& smokes() const { return smokes_; }
    const std::vector<DroppedWeapon>& droppedWeapons() const { return droppedWeapons_; }
    const std::vector<BulletTracer>& tracers() const { return tracers_; }
    const std::vector<Particle>& particles() const { return particles_; }
    const std::vector<KillFeedEntry>& killFeed() const { return killFeed_; }
    const UIState& ui() const { return ui_; }
    UIState& ui() { return ui_; }
    FastRNG& rng() { return rng_; }
    float time() const { return simTime_; }

private:
    void registerCVarsAndCommands();
    void populateBots();
    void emitSound(SoundEventId id, const Vec3& worldPos, float maxDist = 1800.0f);
    void emitGlobalSound(SoundEventId id);
    void showBanner(const std::string& msg, float duration = 3.5f);
    void showRadio(const std::string& msg, float duration = 3.0f);

    void updatePlayerWeapons(Player& p, const InputState& in, float dt);
    void fireWeapon(Player& p);
    void performKnifeAttack(Player& p, bool heavy);
    void throwGrenade(Player& p, WeaponId grenType);
    void applyDamage(Player& victim, Player* attacker, int rawDmg, float armorRatio,
                     HitZone zone, const std::string& weaponName, const Vec3& hitDir);
    void dropPlayerWeapon(Player& p, bool dropC4Only = false);
    void updateDroppedPickups(Player& p);
    void updateBombAndDefuse(float dt);
    void updateHostages(float dt);
    void updateGrenadesAndFX(float dt);
    void checkRoundWinConditions();
    void endRound(Team winner, const std::string& reason, int winBonus);

    WorldMap map_;
    ModelManager models_;
    Console console_;
    BotManager botManager_;
    FastRNG rng_;

    std::vector<Player> players_;
    std::vector<GrenadeEntity> grenades_;
    std::vector<SmokeCloud> smokes_;
    std::vector<HostageEntity> hostages_;
    std::vector<DroppedWeapon> droppedWeapons_;
    std::vector<BulletTracer> tracers_;
    std::vector<Particle> particles_;
    std::vector<KillFeedEntry> killFeed_;
    std::vector<SoundPacket> soundQueue_;

    PlantedBomb bomb_;
    UIState ui_;

    RoundPhase roundPhase_ = RoundPhase::FreezeTime;
    float roundTimer_ = 3.0f;
    float simTime_ = 0.0f;
    int roundNumber_ = 1;
    int ctScore_ = 0;
    int tScore_ = 0;
    int ctLossStreak_ = 0;
    int tLossStreak_ = 0;
    int spectateIndex_ = 0;
    std::string gameDir_;
};

} // namespace cs15
