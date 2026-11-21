#include "cs15/game.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <sstream>

namespace cs15 {

namespace fs = std::filesystem;

static const char* kBotNames[] = {
    "[POD]Viper", "[POD]Ghost", "[POD]Kobra", "[POD]Phoenix", "[POD]Hawk",
    "[POD]Sarge", "[POD]Reaper", "[POD]Nova", "[POD]Blitz", "[POD]Frost",
    "[POD]Shadow", "[POD]Razor", "[POD]Delta", "[POD]Wolf"
};

Game::Game() {
    registerCVarsAndCommands();

    // Create local human player (slot 0)
    Player human;
    human.id = 0;
    human.name = "Player";
    human.isHuman = true;
    human.isBot = false;
    human.team = Team::CounterTerrorist;
    human.modelClass = 0;
    human.money = console_.getInt("mp_startmoney", 800);
    players_.push_back(human);

    loadMap("de_dust2");
}

void Game::registerCVarsAndCommands() {
    console_.registerCVar("hostname", "Counter-Strike 1.5 C++ Server", "Server hostname");
    console_.registerCVar("sv_gravity", "800", "World gravity");
    console_.registerCVar("sv_maxspeed", "320", "Max player speed");
    console_.registerCVar("mp_startmoney", "800", "Starting money");
    console_.registerCVar("mp_freezetime", "3", "Round freeze time in seconds");
    console_.registerCVar("mp_roundtime", "115", "Round duration in seconds");
    console_.registerCVar("mp_c4timer", "45", "C4 detonation timer");
    console_.registerCVar("mp_friendlyfire", "0", "Allow friendly fire");
    console_.registerCVar("bot_quota", "9", "Number of AI bots");
    console_.registerCVar("sensitivity", "1.0", "Mouse sensitivity");

    console_.registerCommand("help", [this](const auto&) {
        console_.print("CS 1.5 Console Commands:");
        console_.print("  map <de_dust2|cs_office|de_aztec|as_oilrig|path.bsp>");
        console_.print("  give <ak47|m4a1|awp|deagle|mp5|he|flash|smoke|...>");
        console_.print("  team <ct|t>, bot_quota <N>, bot_kill, restart, god, noclip, status");
    }, "Show console help");

    console_.registerCommand("map", [this](const auto& args) {
        if (args.size() < 2) {
            console_.print("Current map: " + map_.name + " (built-in: de_dust2, cs_office, de_aztec, as_oilrig)");
            return;
        }
        if (loadMap(args[1], gameDir_)) {
            console_.print("Loaded map: " + map_.name);
        } else {
            console_.print("Failed to load map: " + args[1]);
        }
    }, "Change map");

    console_.registerCommand("give", [this](const auto& args) {
        if (args.size() < 2) { console_.print("Usage: give <weapon>"); return; }
        WeaponId wid = findWeaponByName(args[1]);
        if (wid == WeaponId::None) {
            console_.print("Unknown weapon: " + args[1]);
            return;
        }
        localPlayer().giveWeapon(wid);
        console_.print(std::string("Gave ") + getWeaponSpec(wid).displayName);
    }, "Give weapon to player");

    console_.registerCommand("team", [this](const auto& args) {
        if (args.size() < 2) return;
        if (args[1] == "t" || args[1] == "1") localJoinTeam(Team::Terrorist);
        else if (args[1] == "ct" || args[1] == "2") localJoinTeam(Team::CounterTerrorist);
    }, "Switch team (ct/t)");

    console_.registerCommand("restart", [this](const auto&) {
        startNewMatch();
        console_.print("Match restarted!");
    }, "Restart match");

    console_.registerCommand("sv_restartround", [this](const auto&) {
        startNewMatch();
    }, "Restart round");

    console_.registerCommand("bot_kill", [this](const auto&) {
        for (auto& p : players_) {
            if (p.isBot && p.alive) { p.alive = false; p.health = 0; }
        }
        console_.print("All bots slayed.");
    }, "Kill all bots");

    console_.registerCommand("god", [this](const auto&) {
        localPlayer().godMode = !localPlayer().godMode;
        console_.print(std::string("God mode: ") + (localPlayer().godMode ? "ON" : "OFF"));
    }, "Toggle god mode");

    console_.registerCommand("noclip", [this](const auto&) {
        localPlayer().noclip = !localPlayer().noclip;
        console_.print(std::string("Noclip: ") + (localPlayer().noclip ? "ON" : "OFF"));
    }, "Toggle noclip");

    console_.registerCommand("impulse", [this](const auto& args) {
        if (args.size() >= 2 && args[1] == "101") {
            localPlayer().money = 16000;
            console_.print("impulse 101: $16000 granted!");
        }
    }, "Classic GoldSrc impulse command");

    console_.registerCommand("status", [this](const auto&) {
        console_.print("Map: " + map_.name + " | Round " + std::to_string(roundNumber_) +
                       " | CT " + std::to_string(ctScore_) + " - " + std::to_string(tScore_) + " T");
        console_.print("Players: " + std::to_string(players_.size()) +
                       " | Triangles: " + std::to_string(map_.triangles.size()));
    }, "Show server status");

    console_.registerCommand("cvarlist", [this](const auto&) {
        for (const auto& kv : console_.cvars()) {
            console_.print("  " + kv.first + " = \"" + kv.second.stringVal + "\"");
        }
    }, "List cvars");

    console_.print("Counter-Strike 1.5 C++17 Standalone Engine initialized.");
    console_.print("Type 'help' for console commands. Press B to Buy, M for Team, Tab for Scoreboard.");
}

bool Game::loadMap(const std::string& mapNameOrPath, const std::string& gameDir) {
    if (!gameDir.empty()) gameDir_ = gameDir;
    models_.loadFromGameDir(gameDir_);

    bool ok = false;
    // 1. Check direct .bsp path
    if (fs::exists(mapNameOrPath)) {
        ok = map_.loadFromBsp(mapNameOrPath, gameDir_);
    }
    // 2. Check inside gameDir/maps/<name>.bsp
    if (!ok && !gameDir_.empty()) {
        fs::path candidate = fs::path(gameDir_) / "maps" / (mapNameOrPath + ".bsp");
        if (fs::exists(candidate)) {
            ok = map_.loadFromBsp(candidate.string(), gameDir_);
        }
    }
    // 3. Built-in CS 1.5 map
    if (!ok) {
        ok = map_.loadBuiltin(mapNameOrPath);
    }
    if (!ok) return false;

    startNewMatch();
    return true;
}

void Game::populateBots() {
    int quota = clampf(float(console_.getInt("bot_quota", 9)), 0.0f, 15.0f);
    // Keep player 0 (human)
    if (players_.size() > 1) players_.resize(1);

    int ctCount = (players_[0].team == Team::CounterTerrorist) ? 1 : 0;
    int tCount = (players_[0].team == Team::Terrorist) ? 1 : 0;

    for (int i = 0; i < quota; ++i) {
        Player bot;
        bot.id = i + 1;
        bot.name = kBotNames[size_t(i) % (sizeof(kBotNames) / sizeof(kBotNames[0]))];
        bot.isBot = true;
        bot.isHuman = false;
        if (ctCount <= tCount) {
            bot.team = Team::CounterTerrorist;
            ++ctCount;
        } else {
            bot.team = Team::Terrorist;
            ++tCount;
        }
        bot.modelClass = i % 4;
        bot.money = console_.getInt("mp_startmoney", 800);
        bot.ping = 0;
        players_.push_back(bot);
    }
    botManager_.syncBots(*this);
}

void Game::startNewMatch() {
    ctScore_ = 0;
    tScore_ = 0;
    ctLossStreak_ = 0;
    tLossStreak_ = 0;
    roundNumber_ = 1;
    killFeed_.clear();

    populateBots();
    int startMoney = console_.getInt("mp_startmoney", 800);
    for (auto& p : players_) {
        p.kills = 0;
        p.deaths = 0;
        p.money = startMoney;
        p.alive = false; // triggers full equipment reset
    }
    startRound(true);
}

void Game::startRound(bool fullReset) {
    grenades_.clear();
    smokes_.clear();
    droppedWeapons_.clear();
    tracers_.clear();
    particles_.clear();
    bomb_ = {};
    bomb_.timer = console_.getFloat("mp_c4timer", 45.0f);

    // Clear VIP & C4 flags
    std::vector<int> tIds, ctIds;
    for (auto& p : players_) {
        p.isVIP = false;
        p.hasC4 = false;
        if (p.team == Team::Terrorist) tIds.push_back(p.id);
        if (p.team == Team::CounterTerrorist) ctIds.push_back(p.id);
    }

    // Assign C4 on de_ maps
    int c4Carrier = -1;
    if (map_.mode == GameMode::BombDefusal && !tIds.empty()) {
        c4Carrier = tIds[size_t(rng_.rangeInt(0, int(tIds.size()) - 1))];
    }
    // Assign VIP on as_ maps
    int vipId = -1;
    if (map_.mode == GameMode::Assassination && !ctIds.empty()) {
        vipId = ctIds[size_t(rng_.rangeInt(0, int(ctIds.size()) - 1))];
    }

    size_t ctIdx = 0, tIdx = 0;
    for (auto& p : players_) {
        if (p.id == vipId) p.isVIP = true;
        SpawnPoint sp{{0, 0, 8}, 0.0f};
        if (p.team == Team::CounterTerrorist && !map_.ctSpawns.empty()) {
            sp = map_.ctSpawns[ctIdx++ % map_.ctSpawns.size()];
        } else if (p.team == Team::Terrorist && !map_.tSpawns.empty()) {
            sp = map_.tSpawns[tIdx++ % map_.tSpawns.size()];
        }
        bool needFull = fullReset || !p.alive;
        p.resetForRound(sp, needFull);
        if (p.id == c4Carrier) p.hasC4 = true;
    }

    // Spawn hostages on cs_ maps
    hostages_.clear();
    for (size_t i = 0; i < map_.hostageSpawns.size(); ++i) {
        HostageEntity h;
        h.id = int(i);
        h.pos = map_.hostageSpawns[i];
        h.yaw = -90.0f;
        hostages_.push_back(h);
    }

    botManager_.resetForRound(*this);

    roundPhase_ = RoundPhase::FreezeTime;
    roundTimer_ = std::max(0.5f, console_.getFloat("mp_freezetime", 3.0f));
    ui_.buyMenuOpen = false;
    spectateIndex_ = 0;
    showBanner("ROUND " + std::to_string(roundNumber_) + " - PREPARE TO FIGHT!", 2.5f);
}

Player* Game::findPlayer(int id) {
    for (auto& p : players_) if (p.id == id) return &p;
    return nullptr;
}

const Player* Game::findPlayer(int id) const {
    for (const auto& p : players_) if (p.id == id) return &p;
    return nullptr;
}

const Player& Game::viewPlayer() const {
    if (players_[0].alive) return players_[0];
    // Spectate an alive teammate (or anyone alive)
    for (const auto& p : players_) {
        if (p.alive && p.team == players_[0].team) return p;
    }
    for (const auto& p : players_) {
        if (p.alive) return p;
    }
    return players_[0];
}

void Game::emitSound(SoundEventId id, const Vec3& worldPos, float maxDist) {
    const Player& listener = viewPlayer();
    Vec3 rel = worldPos - listener.eyePos();
    float d = rel.length();
    if (d > maxDist) return;
    float vol = clampf(1.0f - (d / maxDist) * (d / maxDist), 0.08f, 1.0f);
    auto basis = anglesToBasis(listener.yaw, listener.pitch);
    float panF = (d > 8.0f) ? clampf(rel.normalized().dot(basis.right), -1.0f, 1.0f) : 0.0f;

    SoundPacket pkt;
    pkt.id = id;
    pkt.volume = uint8_t(vol * 255.0f);
    pkt.pan = int8_t(panF * 120.0f);
    pkt.pitch = uint8_t(96 + rng_.rangeInt(0, 8));
    soundQueue_.push_back(pkt);
}

void Game::emitGlobalSound(SoundEventId id) {
    soundQueue_.push_back({id, 235, 0, 100});
}

std::vector<SoundPacket> Game::drainSoundEvents() {
    std::vector<SoundPacket> out;
    out.swap(soundQueue_);
    return out;
}

void Game::showBanner(const std::string& msg, float duration) {
    ui_.centerBanner = msg;
    ui_.centerBannerTimer = duration;
}

void Game::showRadio(const std::string& msg, float duration) {
    ui_.radioText = msg;
    ui_.radioTextTimer = duration;
}

bool Game::buyWeapon(Player& p, WeaponId id) {
    if (!p.alive || !p.inBuyZone || p.isVIP) return false;
    const auto& spec = getWeaponSpec(id);
    if (spec.id == WeaponId::None || spec.price <= 0) return false;
    if (spec.teamOnly != Team::Spectator && spec.teamOnly != p.team) return false;
    if (p.money < spec.price) return false;

    // Drop previous weapon in same slot
    if (spec.slot == WeaponSlot::Primary && p.primary.id != WeaponId::None) {
        DroppedWeapon dw{p.primary.id, p.primary.clip, p.primary.reserve, p.primary.silenced, p.pos + Vec3{0, 0, 12}, false};
        droppedWeapons_.push_back(dw);
    }

    p.money -= spec.price;
    p.giveWeapon(id);
    if (p.isHuman) emitGlobalSound(SoundEventId::BuyItem);
    return true;
}

bool Game::buyAmmo(Player& p, bool primary) {
    if (!p.alive || !p.inBuyZone) return false;
    WeaponInstance& wi = primary ? p.primary : p.secondary;
    if (wi.id == WeaponId::None) return false;
    const auto& spec = getWeaponSpec(wi.id);
    if (wi.reserve >= spec.maxReserve) return false;
    int cost = primary ? 60 : 40;
    if (p.money < cost) return false;
    p.money -= cost;
    wi.reserve = spec.maxReserve;
    if (p.isHuman) emitGlobalSound(SoundEventId::BuyItem);
    return true;
}

bool Game::buyEquipment(Player& p, int equipId) {
    if (!p.alive || !p.inBuyZone) return false;
    switch (equipId) {
        case 1: // Kevlar
            if (p.armor >= 100 || p.money < 650) return false;
            p.money -= 650; p.armor = 100; break;
        case 2: // Kevlar + Helmet
            if ((p.armor >= 100 && p.hasHelmet) || p.money < (p.armor >= 100 ? 350 : 1000)) return false;
            p.money -= (p.armor >= 100 ? 350 : 1000);
            p.armor = 100; p.hasHelmet = true; break;
        case 3: // Flashbang
            if (p.flashCount >= 2 || p.money < 200) return false;
            p.money -= 200; p.flashCount++; p.activeGrenade = WeaponId::Flashbang; break;
        case 4: // HE
            if (p.heCount >= 1 || p.money < 300) return false;
            p.money -= 300; p.heCount++; p.activeGrenade = WeaponId::HEGrenade; break;
        case 5: // Smoke
            if (p.smokeCount >= 1 || p.money < 300) return false;
            p.money -= 300; p.smokeCount++; p.activeGrenade = WeaponId::SmokeGrenade; break;
        case 6: // Defusal Kit
            if (p.team != Team::CounterTerrorist || p.hasDefuseKit || p.money < 200) return false;
            p.money -= 200; p.hasDefuseKit = true; break;
        case 7: // NightVision
            if (p.hasNightVision || p.money < 1250) return false;
            p.money -= 1250; p.hasNightVision = true; break;
        default: return false;
    }
    if (p.isHuman) emitGlobalSound(SoundEventId::BuyItem);
    return true;
}

void Game::localSelectSlot(WeaponSlot slot) {
    if (ui_.buyMenuOpen || ui_.teamMenuOpen) return;
    localPlayer().selectSlot(slot);
}

void Game::localToggleLastWeapon() { localPlayer().toggleLastSlot(); }
void Game::localCycleWeapon(int dir) { localPlayer().cycleSlot(dir); }

void Game::localToggleNightVision() {
    auto& p = localPlayer();
    if (p.hasNightVision) p.nightVisionOn = !p.nightVisionOn;
}

void Game::localToggleBuyMenu() {
    if (!localPlayer().alive) return;
    if (!localPlayer().inBuyZone) {
        showBanner("You are not in a buy zone!", 1.5f);
        return;
    }
    ui_.teamMenuOpen = false;
    ui_.buyMenuOpen = !ui_.buyMenuOpen;
    ui_.buyCategory = 0;
}

void Game::localToggleTeamMenu() {
    ui_.buyMenuOpen = false;
    ui_.teamMenuOpen = !ui_.teamMenuOpen;
}

void Game::localJoinTeam(Team team, int modelClass) {
    auto& p = localPlayer();
    p.team = team;
    p.modelClass = modelClass % 4;
    ui_.teamMenuOpen = false;
    startNewMatch();
}

void Game::localHandleMenuKey(int numKey) {
    if (ui_.teamMenuOpen) {
        if (numKey == 1) localJoinTeam(Team::Terrorist, 0);
        else if (numKey == 2) localJoinTeam(Team::CounterTerrorist, 0);
        else if (numKey == 5) localJoinTeam((ctScore_ <= tScore_) ? Team::CounterTerrorist : Team::Terrorist, 0);
        else if (numKey == 0) ui_.teamMenuOpen = false;
        return;
    }

    if (!ui_.buyMenuOpen) return;
    if (numKey == 0) {
        if (ui_.buyCategory != 0) ui_.buyCategory = 0;
        else ui_.buyMenuOpen = false;
        return;
    }

    auto& p = localPlayer();
    if (ui_.buyCategory == 0) {
        if (numKey >= 1 && numKey <= 5) {
            ui_.buyCategory = numKey;
        } else if (numKey == 6) {
            buyAmmo(p, true);
            ui_.buyMenuOpen = false;
        } else if (numKey == 7) {
            buyAmmo(p, false);
            ui_.buyMenuOpen = false;
        } else if (numKey == 8) {
            ui_.buyCategory = 8;
        }
    } else {
        auto items = getBuyCategoryItems(ui_.buyCategory, p.team);
        for (const auto& item : items) {
            if (item.slot == numKey) {
                bool bought = (item.equipId > 0)
                    ? buyEquipment(p, item.equipId)
                    : buyWeapon(p, item.weapon);
                if (!bought) {
                    showBanner("Insufficient funds or already owned!", 1.4f);
                }
                ui_.buyMenuOpen = false;
                ui_.buyCategory = 0;
                return;
            }
        }
    }
}

void Game::localExecuteConsole(const std::string& cmd) {
    console_.print("] " + cmd);
    console_.execute(cmd);
}

void Game::applyDamage(Player& victim, Player* attacker, int rawDmg, float armorRatio,
                       HitZone zone, const std::string& weaponName, const Vec3& hitDir) {
    if (!victim.alive || victim.godMode) return;
    if (attacker && attacker->id != victim.id && attacker->team == victim.team &&
        console_.getInt("mp_friendlyfire", 0) == 0) {
        return;
    }

    float zoneMult = 1.0f;
    if (zone == HitZone::Head) zoneMult = 4.0f;
    else if (zone == HitZone::Stomach) zoneMult = 1.25f;
    else if (zone == HitZone::Limb) zoneMult = 0.75f;

    float dmg = float(rawDmg) * zoneMult;

    // CS 1.5 armor calculation
    bool armorApplies = (zone == HitZone::Chest || zone == HitZone::Stomach) ||
                        (zone == HitZone::Head && victim.hasHelmet);
    if (armorApplies && victim.armor > 0) {
        float newDmg = dmg * (armorRatio * 0.5f);
        float armorCost = (dmg - newDmg) * 0.5f;
        if (armorCost > float(victim.armor)) {
            armorCost = float(victim.armor);
            newDmg = dmg - armorCost * 2.0f;
        }
        victim.armor = std::max(0, victim.armor - int(std::ceil(armorCost)));
        dmg = newDmg;
    }

    int finalDmg = std::max(1, int(std::round(dmg)));
    victim.health -= finalDmg;
    victim.damageFlash = clampf(victim.damageFlash + 0.55f, 0.0f, 1.0f);
    victim.damageDirYaw = std::atan2(-hitDir.y, -hitDir.x) * RAD2DEG;

    // Blood particles
    Vec3 hitPt = victim.pos + Vec3{0, 0, zone == HitZone::Head ? victim.height - 6.0f : victim.height * 0.55f};
    for (int i = 0; i < 6; ++i) {
        Particle pt;
        pt.pos = hitPt;
        pt.vel = Vec3{rng_.range(-80, 80), rng_.range(-80, 80), rng_.range(20, 110)};
        pt.life = pt.maxLife = 0.35f;
        pt.size = 3.5f;
        pt.color = {185, 18, 18, 255};
        particles_.push_back(pt);
    }

    if (zone == HitZone::Head) {
        emitSound(SoundEventId::HeadshotDink, hitPt, 1400.0f);
    } else {
        emitSound(SoundEventId::HitFlesh, hitPt, 1000.0f);
    }

    if (victim.health <= 0) {
        victim.health = 0;
        victim.alive = false;
        victim.deaths++;
        victim.planting = false;
        victim.defusing = false;

        // Drop primary weapon + C4 on death
        if (victim.primary.id != WeaponId::None) {
            droppedWeapons_.push_back({victim.primary.id, victim.primary.clip, victim.primary.reserve,
                                       victim.primary.silenced, victim.pos + Vec3{0, 0, 10}, false});
            victim.primary = {};
        }
        if (victim.hasC4) {
            droppedWeapons_.push_back({WeaponId::C4, 1, 0, false, victim.pos + Vec3{0, 0, 8}, true});
            victim.hasC4 = false;
            showRadio("The bomb has been dropped!", 3.0f);
        }

        KillFeedEntry kfe;
        kfe.victim = victim.name;
        kfe.victimTeam = victim.team;
        kfe.weapon = weaponName;
        kfe.headshot = (zone == HitZone::Head);

        if (attacker && attacker->id != victim.id) {
            kfe.killer = attacker->name;
            kfe.killerTeam = attacker->team;
            if (attacker->team == victim.team) {
                attacker->kills--;
                attacker->money = std::max(0, attacker->money - 3300);
            } else {
                attacker->kills++;
                attacker->money = std::min(16000, attacker->money + 300);
            }
        } else {
            kfe.killer = "World";
            kfe.killerTeam = Team::Spectator;
        }
        killFeed_.push_back(kfe);
        if (killFeed_.size() > 6) killFeed_.erase(killFeed_.begin());
    }
}

void Game::performKnifeAttack(Player& p, bool heavy) {
    auto basis = anglesToBasis(p.yaw, p.pitch);
    Vec3 eye = p.eyePos();
    float reach = heavy ? 54.0f : 68.0f;
    p.nextAttackTime = heavy ? 1.05f : 0.42f;
    p.viewKickBack = 1.0f;
    p.vmAnim = ViewAnim::Shoot;
    p.vmAnimTime = 0.0f;

    Player* bestVictim = nullptr;
    float bestT = reach;
    HitZone bestZone = HitZone::Chest;
    for (auto& other : players_) {
        if (other.id == p.id || !other.alive) continue;
        float t = 0;
        HitZone z = HitZone::None;
        if (other.raycastHitbox(eye, basis.forward, bestT, t, z)) {
            bestT = t;
            bestVictim = &other;
            bestZone = z;
        }
    }

    if (bestVictim) {
        // Backstab check!
        float vYaw = bestVictim->yaw * DEG2RAD;
        Vec3 vFwd{std::cos(vYaw), std::sin(vYaw), 0.0f};
        bool backstab = heavy && (basis.forward.dot(vFwd) > 0.45f);
        int dmg = heavy ? (backstab ? 195 : 65) : 20;
        emitSound(SoundEventId::KnifeHit, bestVictim->eyePos(), 900.0f);
        applyDamage(*bestVictim, &p, dmg, 1.7f, bestZone, "knife", basis.forward);
    } else {
        emitSound(SoundEventId::KnifeSlash, eye, 700.0f);
    }
}

void Game::throwGrenade(Player& p, WeaponId grenType) {
    if (grenType == WeaponId::HEGrenade && p.heCount > 0) p.heCount--;
    else if (grenType == WeaponId::Flashbang && p.flashCount > 0) p.flashCount--;
    else if (grenType == WeaponId::SmokeGrenade && p.smokeCount > 0) p.smokeCount--;
    else return;

    auto basis = anglesToBasis(p.yaw, p.pitch);
    GrenadeEntity g;
    g.type = grenType;
    g.ownerId = p.id;
    g.ownerTeam = p.team;
    g.pos = p.eyePos() + basis.forward * 18.0f;
    g.vel = basis.forward * 580.0f + Vec3{0, 0, 120.0f} + p.vel * 0.35f;
    g.fuse = (grenType == WeaponId::SmokeGrenade) ? 1.8f : 1.55f;
    grenades_.push_back(g);

    p.nextAttackTime = 0.6f;
    emitSound(SoundEventId::KnifeSlash, p.eyePos(), 600.0f);
    if (p.heCount + p.flashCount + p.smokeCount == 0) {
        p.selectSlot(p.primary.id != WeaponId::None ? WeaponSlot::Primary : WeaponSlot::Secondary);
    }
}

void Game::fireWeapon(Player& p) {
    WeaponId wid = p.activeWeaponId();
    if (wid == WeaponId::None) return;

    if (wid == WeaponId::Knife) {
        performKnifeAttack(p, false);
        return;
    }
    if (wid == WeaponId::HEGrenade || wid == WeaponId::Flashbang || wid == WeaponId::SmokeGrenade) {
        throwGrenade(p, wid);
        return;
    }
    if (wid == WeaponId::C4) return;

    WeaponInstance* wi = p.activeWeaponInst();
    if (!wi) return;
    const auto& spec = getWeaponSpec(wid);

    if (wi->clip <= 0) {
        emitSound(SoundEventId::DryFire, p.eyePos(), 500.0f);
        p.nextAttackTime = 0.25f;
        if (wi->reserve > 0 && !p.reloading) {
            p.reloading = true;
            p.reloadTimer = spec.reloadTime;
            emitSound(SoundEventId::Reload, p.eyePos(), 700.0f);
        }
        return;
    }

    // Cancel shotgun shell reload when firing
    if (p.reloading && spec.shellReload) {
        p.reloading = false;
        p.reloadTimer = 0.0f;
    }
    if (p.reloading) return;

    int burstShots = (spec.hasBurst && wi->burstMode) ? std::min(3, wi->clip) : 1;
    p.nextAttackTime = (burstShots > 1) ? 0.42f : spec.cycleTime;
    p.muzzleFlashTimer = wi->silenced ? 0.02f : 0.055f;
    p.viewKickBack = 1.0f;
    p.vmAnim = ViewAnim::Shoot;
    p.vmAnimTime = 0.0f;

    SoundEventId snd = wi->silenced ? SoundEventId::FireSilenced : spec.fireSound;
    emitSound(snd, p.eyePos(), wi->silenced ? 950.0f : 2400.0f);

    float moveSpeed = p.vel.length2D();
    float speedFactor = clampf(moveSpeed / 220.0f, 0.0f, 1.2f);
    float crouchMult = p.crouching ? 0.65f : 1.0f;
    float airExtra = p.onGround ? 0.0f : spec.jumpSpread;
    float unzoomedSniperPenalty = (spec.zoomLevels == 2 && p.zoomLevel == 0) ? 0.075f : 0.0f;

    for (int b = 0; b < burstShots; ++b) {
        wi->clip--;
        p.shotsFired++;

        float spread = (spec.baseSpread + speedFactor * spec.moveSpread + airExtra +
                        unzoomedSniperPenalty + p.accuracyPenalty * 0.032f) * crouchMult;

        auto basis = anglesToBasis(p.yaw + p.recoilKickYaw, p.pitch + p.recoilKickPitch);
        Vec3 eye = p.eyePos();

        for (int pel = 0; pel < spec.pellets; ++pel) {
            float sx = (rng_.nextFloat() - 0.5f) * 2.0f * spread;
            float sy = (rng_.nextFloat() - 0.5f) * 2.0f * spread;
            Vec3 dir = (basis.forward + basis.right * sx + basis.up * sy).normalized();

            constexpr float MAX_RANGE = 4096.0f;
            RayHit worldHit = map_.traceRay(eye, dir, MAX_RANGE);
            float maxT = worldHit.hit ? worldHit.dist : MAX_RANGE;
            float dmgMult = 1.0f;

            // Check player hit before wall
            auto tracePlayers = [&](const Vec3& orig, float limitDist, float mult) -> bool {
                Player* hitP = nullptr;
                float bestT = limitDist;
                HitZone bestZone = HitZone::None;
                for (auto& other : players_) {
                    if (other.id == p.id || !other.alive) continue;
                    float t = 0;
                    HitZone z = HitZone::None;
                    if (other.raycastHitbox(orig, dir, bestT, t, z)) {
                        bestT = t;
                        hitP = &other;
                        bestZone = z;
                    }
                }
                if (hitP) {
                    float dist = bestT;
                    float falloff = std::pow(spec.rangeModifier, dist / 500.0f);
                    int dmg = int(std::round(float(spec.damage) * falloff * mult));
                    applyDamage(*hitP, &p, dmg, spec.armorRatio, bestZone, spec.codeName, dir);
                    tracers_.push_back({eye + basis.right * 6.0f - basis.up * 4.0f,
                                        orig + dir * bestT, 0.07f, 0.07f, {255, 225, 130, 255}});
                    return true;
                }
                return false;
            };

            bool hitEnemy = tracePlayers(eye, maxT, dmgMult);

            if (!hitEnemy && worldHit.hit) {
                // Impact spark particles on wall/crate
                for (int k = 0; k < 3; ++k) {
                    Particle pt;
                    pt.pos = worldHit.point + worldHit.normal * 2.0f;
                    pt.vel = worldHit.normal * rng_.range(35, 95) +
                             Vec3{rng_.range(-50, 50), rng_.range(-50, 50), rng_.range(10, 70)};
                    pt.life = pt.maxLife = 0.25f;
                    pt.size = 2.5f;
                    pt.color = {240, 200, 120, 255};
                    particles_.push_back(pt);
                }

                // Authentic CS 1.5 Wallbang penetration through crates & wooden doors!
                if (worldHit.penetrable && spec.wallPenetration > 0.0f) {
                    Vec3 penOrigin = worldHit.point + dir * 8.0f;
                    RayHit afterHit = map_.traceRay(penOrigin, dir, MAX_RANGE - worldHit.dist, worldHit.boxIndex);
                    float afterDist = afterHit.hit ? afterHit.dist : (MAX_RANGE - worldHit.dist);
                    tracePlayers(penOrigin, afterDist, spec.wallPenetration);
                }

                tracers_.push_back({eye + basis.right * 6.0f - basis.up * 4.0f,
                                    worldHit.point, 0.06f, 0.06f, {255, 232, 165, 255}});
            } else if (!hitEnemy) {
                tracers_.push_back({eye + basis.right * 6.0f - basis.up * 4.0f,
                                    eye + dir * 2000.0f, 0.06f, 0.06f, {255, 232, 165, 255}});
            }
        }

        // Recoil kick
        float silMult = wi->silenced ? 0.85f : 1.0f;
        p.recoilKickPitch = clampf(p.recoilKickPitch + spec.recoilPitch * silMult * crouchMult, -12.0f, 14.0f);
        p.recoilKickYaw = clampf(p.recoilKickYaw + rng_.range(-spec.recoilYaw, spec.recoilYaw) * silMult, -8.0f, 8.0f);
        p.accuracyPenalty = std::min(1.6f, p.accuracyPenalty + 0.22f);
    }

    // Unscope bolt-action rifles briefly after shot
    if (wid == WeaponId::AWP || wid == WeaponId::Scout) {
        p.zoomLevel = 0;
    }
}

void Game::dropPlayerWeapon(Player& p, bool dropC4Only) {
    if (!p.alive) return;
    auto basis = anglesToBasis(p.yaw, 0.0f);
    Vec3 dropPos = p.pos + basis.forward * 36.0f + Vec3{0, 0, 12.0f};

    if ((dropC4Only || p.activeSlot == WeaponSlot::C4) && p.hasC4) {
        droppedWeapons_.push_back({WeaponId::C4, 1, 0, false, dropPos, true});
        p.hasC4 = false;
        p.selectSlot(p.primary.id != WeaponId::None ? WeaponSlot::Primary : WeaponSlot::Secondary);
        return;
    }
    if (p.activeSlot == WeaponSlot::Primary && p.primary.id != WeaponId::None) {
        droppedWeapons_.push_back({p.primary.id, p.primary.clip, p.primary.reserve, p.primary.silenced, dropPos, false});
        p.primary = {};
        p.selectSlot(WeaponSlot::Secondary);
    } else if (p.activeSlot == WeaponSlot::Secondary && p.secondary.id != WeaponId::None) {
        droppedWeapons_.push_back({p.secondary.id, p.secondary.clip, p.secondary.reserve, p.secondary.silenced, dropPos, false});
        p.secondary = {};
        p.selectSlot(WeaponSlot::Knife);
    }
}

void Game::updateDroppedPickups(Player& p) {
    if (!p.alive || p.isVIP) return;
    for (auto it = droppedWeapons_.begin(); it != droppedWeapons_.end(); ) {
        if (dist3D(p.pos, it->pos) < 42.0f) {
            if (it->isC4 && p.team == Team::Terrorist) {
                p.hasC4 = true;
                it = droppedWeapons_.erase(it);
                continue;
            }
            const auto& spec = getWeaponSpec(it->id);
            if (!it->isC4 && spec.slot == WeaponSlot::Primary && p.primary.id == WeaponId::None) {
                p.primary = {it->id, it->clip, it->reserve, it->silenced, false};
                if (p.activeSlot != WeaponSlot::Primary) p.selectSlot(WeaponSlot::Primary);
                it = droppedWeapons_.erase(it);
                continue;
            }
            if (!it->isC4 && spec.slot == WeaponSlot::Secondary && p.secondary.id == WeaponId::None) {
                p.secondary = {it->id, it->clip, it->reserve, it->silenced, false};
                it = droppedWeapons_.erase(it);
                continue;
            }
        }
        ++it;
    }
}

void Game::updatePlayerWeapons(Player& p, const InputState& in, float dt) {
    if (!p.alive) return;

    // Reload tick
    if (p.reloading) {
        p.reloadTimer -= dt;
        if (p.reloadTimer <= 0.0f) {
            if (auto* wi = p.activeWeaponInst()) {
                const auto& spec = getWeaponSpec(wi->id);
                if (spec.shellReload) {
                    if (wi->clip < spec.clipSize && wi->reserve > 0) {
                        wi->clip++;
                        wi->reserve--;
                        emitSound(SoundEventId::Reload, p.eyePos(), 600.0f);
                        if (wi->clip < spec.clipSize && wi->reserve > 0) {
                            p.reloadTimer = spec.reloadTime;
                        } else {
                            p.reloading = false;
                        }
                    } else {
                        p.reloading = false;
                    }
                } else {
                    int need = spec.clipSize - wi->clip;
                    int take = std::min(need, wi->reserve);
                    wi->clip += take;
                    wi->reserve -= take;
                    p.reloading = false;
                }
            } else {
                p.reloading = false;
            }
        }
    }

    if (roundPhase_ == RoundPhase::FreezeTime) return;

    if (in.drop) dropPlayerWeapon(p);

    // Manual reload
    if (in.reload && !p.reloading) {
        if (auto* wi = p.activeWeaponInst()) {
            const auto& spec = getWeaponSpec(wi->id);
            if (wi->id != WeaponId::Knife && wi->clip < spec.clipSize && wi->reserve > 0) {
                p.reloading = true;
                p.reloadTimer = spec.reloadTime;
                p.zoomLevel = 0;
                p.vmAnim = ViewAnim::Reload;
                p.vmAnimTime = 0.0f;
                emitSound(SoundEventId::Reload, p.eyePos(), 700.0f);
            }
        }
    }

    // Secondary fire (Zoom / Silencer / Burst / Knife heavy stab)
    if (in.altFirePressed && p.nextAttackTime <= 0.0f) {
        WeaponId wid = p.activeWeaponId();
        const auto& spec = getWeaponSpec(wid);
        if (wid == WeaponId::Knife) {
            performKnifeAttack(p, true);
        } else if (spec.zoomLevels > 0) {
            p.zoomLevel = (p.zoomLevel + 1) % (spec.zoomLevels + 1);
            p.nextAttackTime = 0.25f;
            if (p.isHuman) emitGlobalSound(SoundEventId::ZoomClick);
        } else if (spec.hasSilencer) {
            if (auto* wi = p.activeWeaponInst()) {
                wi->silenced = !wi->silenced;
                p.nextAttackTime = 0.75f;
                p.vmAnim = wi->silenced ? ViewAnim::SilencerAdd : ViewAnim::SilencerRemove;
                p.vmAnimTime = 0.0f;
                emitSound(SoundEventId::Reload, p.eyePos(), 500.0f);
                if (p.isHuman) showBanner(wi->silenced ? "Silencer Attached" : "Silencer Detached", 1.2f);
            }
        } else if (spec.hasBurst) {
            if (auto* wi = p.activeWeaponInst()) {
                wi->burstMode = !wi->burstMode;
                p.nextAttackTime = 0.25f;
                if (p.isHuman) showBanner(wi->burstMode ? "Switched to Burst-Fire Mode" : "Switched to Semi-Automatic", 1.2f);
            }
        }
    }

    // C4 Planting
    if (p.activeWeaponId() == WeaponId::C4 && p.inBombSite && !bomb_.planted) {
        if (in.fire && p.onGround) {
            p.planting = true;
            p.plantProgress += dt / 3.0f;
            if (p.plantProgress >= 1.0f) {
                p.planting = false;
                p.plantProgress = 0.0f;
                p.hasC4 = false;
                bomb_.planted = true;
                bomb_.pos = p.pos + Vec3{0, 0, 4.0f};
                bomb_.timer = console_.getFloat("mp_c4timer", 45.0f);
                bomb_.beepTimer = 1.0f;
                bomb_.planterId = p.id;
                bomb_.siteLabel = "A";
                for (const auto& s : map_.bombSites) {
                    if (s.zone.contains(p.pos)) { bomb_.siteLabel = s.label; break; }
                }
                p.selectSlot(p.primary.id != WeaponId::None ? WeaponSlot::Primary : WeaponSlot::Secondary);
                emitSound(SoundEventId::C4Plant, bomb_.pos, 1800.0f);
                emitGlobalSound(SoundEventId::RadioBombPlanted);
                showBanner("The bomb has been planted at Site " + bomb_.siteLabel + "!", 3.5f);
            }
            return;
        } else {
            p.planting = false;
            p.plantProgress = 0.0f;
        }
    } else {
        p.planting = false;
        p.plantProgress = 0.0f;
    }

    // Primary fire
    WeaponId wid = p.activeWeaponId();
    const auto& spec = getWeaponSpec(wid);
    bool wantFire = spec.automatic ? in.fire : in.firePressed;
    if (wantFire && p.nextAttackTime <= 0.0f) {
        fireWeapon(p);
    }
}

void Game::updateBombAndDefuse(float dt) {
    if (!bomb_.planted || bomb_.exploded || bomb_.defused) return;

    bomb_.timer -= dt;
    bomb_.beepTimer -= dt;
    if (bomb_.beepTimer <= 0.0f) {
        emitSound(SoundEventId::C4Beep, bomb_.pos, 2200.0f);
        bomb_.beepTimer = clampf(0.12f + (bomb_.timer / 45.0f) * 0.88f, 0.12f, 1.0f);
    }

    if (bomb_.timer <= 0.0f) {
        bomb_.timer = 0.0f;
        bomb_.exploded = true;
        emitGlobalSound(SoundEventId::C4Explode);
        // Huge blast damage!
        for (auto& p : players_) {
            if (!p.alive) continue;
            float d = dist3D(p.pos, bomb_.pos);
            if (d < 900.0f) {
                int dmg = int((1.0f - d / 900.0f) * 500.0f);
                applyDamage(p, nullptr, dmg, 1.0f, HitZone::Chest, "c4", (p.pos - bomb_.pos).normalized());
            }
        }
        // Explosion fireball particles
        for (int i = 0; i < 40; ++i) {
            Particle pt;
            pt.pos = bomb_.pos + Vec3{0, 0, 12};
            pt.vel = {rng_.range(-320, 320), rng_.range(-320, 320), rng_.range(80, 420)};
            pt.life = pt.maxLife = rng_.range(0.6f, 1.4f);
            pt.size = rng_.range(12, 26);
            pt.color = (i & 1) ? ColorRGBA{255, 165, 30, 255} : ColorRGBA{255, 80, 20, 255};
            particles_.push_back(pt);
        }
        if (roundPhase_ == RoundPhase::Live) {
            endRound(Team::Terrorist, "Target Successfully Bombed!", 3500);
        }
    }
}

void Game::updateHostages(float dt) {
    for (auto& h : hostages_) {
        if (!h.alive || h.rescued) continue;
        if (h.followingPlayerId >= 0) {
            Player* leader = findPlayer(h.followingPlayerId);
            if (!leader || !leader->alive) {
                h.followingPlayerId = -1;
            } else {
                Vec3 diff = leader->pos - h.pos;
                float d = diff.length2D();
                if (d > 64.0f) {
                    Vec3 stepDir = Vec3{diff.x, diff.y, 0.0f}.normalized();
                    h.yaw = std::atan2(stepDir.y, stepDir.x) * RAD2DEG;
                    Vec3 nextPos = h.pos + stepDir * (195.0f * dt);
                    AABB box{{nextPos.x - 14, nextPos.y - 14, nextPos.z + 2},
                             {nextPos.x + 14, nextPos.y + 14, nextPos.z + 68}};
                    if (!map_.overlapsSolid(box)) {
                        h.pos = nextPos;
                    }
                    h.walkCycle += dt * 7.5f;
                }
            }
        }

        for (const auto& rz : map_.hostageRescueZones) {
            if (rz.contains(h.pos + Vec3{0, 0, 24})) {
                h.rescued = true;
                if (Player* rescuer = findPlayer(h.followingPlayerId)) {
                    rescuer->money = std::min(16000, rescuer->money + 1000);
                }
                emitGlobalSound(SoundEventId::RadioHostageRescued);
                showBanner("Hostage has been rescued!", 2.5f);
                break;
            }
        }
    }
}

void Game::updateGrenadesAndFX(float dt) {
    float gravity = console_.getFloat("sv_gravity", 800.0f);

    for (auto it = grenades_.begin(); it != grenades_.end(); ) {
        stepGrenadePhysics(*it, map_, dt, gravity);
        if (it->fuse <= 0.0f) {
            Player* owner = findPlayer(it->ownerId);
            if (it->type == WeaponId::HEGrenade) {
                emitSound(SoundEventId::HEExplode, it->pos, 2600.0f);
                for (auto& p : players_) {
                    if (!p.alive) continue;
                    float d = dist3D(p.pos + Vec3{0, 0, 36}, it->pos);
                    if (d < 340.0f) {
                        int dmg = int((1.0f - d / 340.0f) * 98.0f);
                        applyDamage(p, owner, dmg, 1.0f, HitZone::Chest, "hegrenade", (p.pos - it->pos).normalized());
                    }
                }
                for (int i = 0; i < 20; ++i) {
                    Particle pt;
                    pt.pos = it->pos;
                    pt.vel = {rng_.range(-200, 200), rng_.range(-200, 200), rng_.range(40, 240)};
                    pt.life = pt.maxLife = rng_.range(0.35f, 0.8f);
                    pt.size = rng_.range(8, 16);
                    pt.color = {255, 165, 45, 255};
                    particles_.push_back(pt);
                }
            } else if (it->type == WeaponId::Flashbang) {
                emitSound(SoundEventId::FlashBang, it->pos, 2000.0f);
                for (auto& p : players_) {
                    if (!p.alive) continue;
                    Vec3 toFlash = it->pos - p.eyePos();
                    float d = toFlash.length();
                    if (d < 900.0f && map_.hasLineOfSight(p.eyePos(), it->pos)) {
                        auto b = anglesToBasis(p.yaw, p.pitch);
                        float facing = b.forward.dot(toFlash.normalized());
                        float intensity = (facing > 0.1f ? 1.0f : 0.35f) * clampf(1.0f - d / 900.0f, 0.15f, 1.0f);
                        p.flashBlind = std::min(1.0f, p.flashBlind + intensity * 1.15f);
                    }
                }
            } else if (it->type == WeaponId::SmokeGrenade) {
                emitSound(SoundEventId::SmokePop, it->pos, 1800.0f);
                smokes_.push_back({it->pos + Vec3{0, 0, 28}, 145.0f, 14.0f, 0.0f});
            }
            it = grenades_.erase(it);
        } else {
            ++it;
        }
    }

    for (auto it = smokes_.begin(); it != smokes_.end(); ) {
        it->age += dt;
        it->life -= dt;
        if (it->life <= 0.0f) it = smokes_.erase(it);
        else ++it;
    }

    for (auto it = tracers_.begin(); it != tracers_.end(); ) {
        it->life -= dt;
        if (it->life <= 0.0f) it = tracers_.erase(it);
        else ++it;
    }

    for (auto it = particles_.begin(); it != particles_.end(); ) {
        it->life -= dt;
        it->pos += it->vel * dt;
        it->vel.z -= gravity * 0.45f * dt;
        if (it->life <= 0.0f) it = particles_.erase(it);
        else ++it;
    }

    for (auto it = killFeed_.begin(); it != killFeed_.end(); ) {
        it->timeLeft -= dt;
        if (it->timeLeft <= 0.0f) it = killFeed_.erase(it);
        else ++it;
    }
}

void Game::endRound(Team winner, const std::string& reason, int winBonus) {
    if (roundPhase_ == RoundPhase::RoundEnd) return;
    roundPhase_ = RoundPhase::RoundEnd;
    roundTimer_ = 4.2f;

    if (winner == Team::CounterTerrorist) {
        ctScore_++;
        ctLossStreak_ = 0;
        tLossStreak_ = std::min(4, tLossStreak_ + 1);
        emitGlobalSound(SoundEventId::RadioCTWin);
        showBanner("Counter-Terrorists Win! (" + reason + ")", 4.0f);
    } else {
        tScore_++;
        tLossStreak_ = 0;
        ctLossStreak_ = std::min(4, ctLossStreak_ + 1);
        emitGlobalSound(SoundEventId::RadioTWin);
        showBanner("Terrorists Win! (" + reason + ")", 4.0f);
    }

    int ctLosePay = 1400 + ctLossStreak_ * 500;
    int tLosePay = 1400 + tLossStreak_ * 500;

    for (auto& p : players_) {
        if (p.team == winner) {
            p.money = std::min(16000, p.money + winBonus);
        } else if (p.team == Team::CounterTerrorist) {
            p.money = std::min(16000, p.money + ctLosePay);
        } else if (p.team == Team::Terrorist) {
            p.money = std::min(16000, p.money + tLosePay);
        }
    }
}

void Game::checkRoundWinConditions() {
    if (roundPhase_ != RoundPhase::Live) return;

    int ctAlive = 0, tAlive = 0;
    bool vipAlive = false;
    bool vipEscaped = false;
    for (const auto& p : players_) {
        if (p.team == Team::CounterTerrorist && p.alive) ctAlive++;
        if (p.team == Team::Terrorist && p.alive) tAlive++;
        if (p.isVIP) {
            if (p.alive) {
                vipAlive = true;
                for (const auto& ez : map_.vipEscapeZones) {
                    if (ez.contains(p.pos + Vec3{0, 0, 24})) vipEscaped = true;
                }
            }
        }
    }

    if (map_.mode == GameMode::Assassination) {
        if (vipEscaped) { endRound(Team::CounterTerrorist, "VIP Escaped!", 3500); return; }
        if (!vipAlive) { endRound(Team::Terrorist, "VIP Assassinated!", 3250); return; }
    }

    if (map_.mode == GameMode::HostageRescue && !hostages_.empty()) {
        bool anyLeft = false;
        int rescuedCount = 0;
        for (const auto& h : hostages_) {
            if (h.rescued) rescuedCount++;
            else if (h.alive) anyLeft = true;
        }
        if (!anyLeft && rescuedCount > 0) {
            endRound(Team::CounterTerrorist, "All Hostages Rescued!", 3500);
            return;
        }
    }

    if (ctAlive == 0 && tAlive > 0) {
        endRound(Team::Terrorist, "All CTs Eliminated", 3250);
        return;
    }
    if (tAlive == 0 && (!bomb_.planted || bomb_.defused)) {
        endRound(Team::CounterTerrorist, "All Terrorists Eliminated", 3250);
        return;
    }

    if (roundTimer_ <= 0.0f && !bomb_.planted) {
        if (map_.mode == GameMode::HostageRescue) {
            endRound(Team::Terrorist, "Hostages Not Rescued", 3250);
        } else if (map_.mode == GameMode::Assassination) {
            endRound(Team::Terrorist, "VIP Did Not Escape", 3250);
        } else {
            endRound(Team::CounterTerrorist, "Target Has Been Saved", 3250);
        }
    }
}

void Game::update(float dt, const InputState& localInput) {
    dt = clampf(dt, 0.001f, 0.05f);
    simTime_ += dt;

    if (ui_.centerBannerTimer > 0.0f) ui_.centerBannerTimer = std::max(0.0f, ui_.centerBannerTimer - dt);
    if (ui_.radioTextTimer > 0.0f) ui_.radioTextTimer = std::max(0.0f, ui_.radioTextTimer - dt);

    // Round phase timers
    roundTimer_ -= dt;
    if (roundPhase_ == RoundPhase::FreezeTime && roundTimer_ <= 0.0f) {
        roundPhase_ = RoundPhase::Live;
        roundTimer_ = console_.getFloat("mp_roundtime", 115.0f);
        emitGlobalSound(SoundEventId::RadioGo);
        showRadio("Radio: Go! Go! Go!", 2.2f);
    } else if (roundPhase_ == RoundPhase::RoundEnd && roundTimer_ <= 0.0f) {
        roundNumber_++;
        startRound(false);
        return;
    }

    float gravity = console_.getFloat("sv_gravity", 800.0f);
    bool frozen = (roundPhase_ == RoundPhase::FreezeTime);

    // Update all players (human + bots)
    for (auto& p : players_) {
        InputState in = p.isHuman ? localInput : botManager_.computeInput(*this, p, dt);
        if (p.isHuman && (ui_.consoleOpen || ui_.teamMenuOpen)) {
            in = {};
        }

        // Zone checks (buyzone & bombsite)
        p.inBuyZone = false;
        const auto& bzList = (p.team == Team::Terrorist) ? map_.tBuyZones : map_.ctBuyZones;
        for (const auto& bz : bzList) {
            if (bz.contains(p.pos + Vec3{0, 0, 24})) { p.inBuyZone = true; break; }
        }
        p.inBombSite = false;
        for (const auto& bs : map_.bombSites) {
            if (bs.zone.contains(p.pos + Vec3{0, 0, 24})) { p.inBombSite = true; break; }
        }

        // Defusing C4 (hold E near bomb)
        if (p.alive && p.team == Team::CounterTerrorist && bomb_.planted &&
            !bomb_.defused && !bomb_.exploded && in.use &&
            dist3D(p.pos, bomb_.pos) < 92.0f) {
            if (!p.defusing) emitSound(SoundEventId::C4Defuse, bomb_.pos, 1100.0f);
            p.defusing = true;
            float defuseDur = p.hasDefuseKit ? 5.0f : 10.0f;
            p.defuseProgress += dt / defuseDur;
            if (p.defuseProgress >= 1.0f) {
                p.defusing = false;
                p.defuseProgress = 0.0f;
                bomb_.defused = true;
                emitGlobalSound(SoundEventId::RadioBombDefused);
                endRound(Team::CounterTerrorist, "Bomb Has Been Defused!", 3500);
            }
        } else {
            p.defusing = false;
            p.defuseProgress = 0.0f;
        }

        // Hostage Use (press E near hostage)
        if (p.alive && p.team == Team::CounterTerrorist && in.use && map_.mode == GameMode::HostageRescue) {
            for (auto& h : hostages_) {
                if (h.alive && !h.rescued && dist3D(p.pos, h.pos) < 96.0f) {
                    if (h.followingPlayerId != p.id) {
                        h.followingPlayerId = p.id;
                        p.money = std::min(16000, p.money + 150);
                        if (p.isHuman) showRadio("Hostage: Lead the way!", 2.0f);
                    }
                }
            }
        }

        bool step = p.moveStep(map_, in, dt, gravity, frozen);
        if (step) {
            emitSound(SoundEventId::Footstep, p.pos, 720.0f);
        }

        updatePlayerWeapons(p, in, dt);
        updateDroppedPickups(p);
    }

    updateBombAndDefuse(dt);
    updateHostages(dt);
    updateGrenadesAndFX(dt);
    checkRoundWinConditions();
}

} // namespace cs15
