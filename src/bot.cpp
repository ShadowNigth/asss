#include "cs15/bot.hpp"
#include "cs15/game.hpp"

#include <algorithm>
#include <cmath>

namespace cs15 {

BotBrain* BotManager::getBrain(int playerId) {
    for (auto& b : brains_) {
        if (b.playerId == playerId) return &b;
    }
    BotBrain nb;
    nb.playerId = playerId;
    nb.skill = 0.45f + 0.10f * float(playerId % 5);
    nb.preferredSite = playerId % 2;
    brains_.push_back(nb);
    return &brains_.back();
}

void BotManager::resetForRound(Game& game) {
    for (auto& b : brains_) {
        b.targetWaypoint = -1;
        b.goalWaypoint = -1;
        b.targetEnemyId = -1;
        b.reactionTimer = 0.0f;
        b.stuckTimer = 0.0f;
        b.hasBought = false;
        b.preferredSite = game.rng().rangeInt(0, 1);
    }
}

void BotManager::syncBots(Game& game) {
    for (const auto& p : game.players()) {
        if (p.isBot) getBrain(p.id);
    }
}

void BotManager::performBotBuy(Game& game, Player& bot, BotBrain& brain) {
    if (brain.hasBought || bot.isVIP) return;
    brain.hasBought = true;

    if (bot.money >= 1000 && (!bot.hasHelmet || bot.armor < 80)) {
        game.buyEquipment(bot, 2); // Kevlar + Helmet
    } else if (bot.money >= 650 && bot.armor < 60) {
        game.buyEquipment(bot, 1);
    }

    if (bot.team == Team::CounterTerrorist && !bot.hasDefuseKit && bot.money >= 2200) {
        game.buyEquipment(bot, 6);
    }

    if (bot.primary.id == WeaponId::None) {
        if (bot.money >= 4750 && (bot.id % 4 == 0)) {
            game.buyWeapon(bot, WeaponId::AWP);
        } else if (bot.team == Team::Terrorist && bot.money >= 2500) {
            game.buyWeapon(bot, WeaponId::AK47);
        } else if (bot.team == Team::CounterTerrorist && bot.money >= 3100) {
            game.buyWeapon(bot, WeaponId::M4A1);
        } else if (bot.money >= 1500) {
            game.buyWeapon(bot, WeaponId::MP5);
        } else if (bot.money >= 650) {
            game.buyWeapon(bot, WeaponId::Deagle);
        }
    }

    if (bot.money >= 500 && bot.heCount == 0 && game.rng().nextFloat() < 0.45f) {
        game.buyEquipment(bot, 4); // HE
    }
    if (bot.money >= 400 && bot.flashCount == 0 && game.rng().nextFloat() < 0.35f) {
        game.buyEquipment(bot, 3); // Flash
    }
    game.buyAmmo(bot, true);
    game.buyAmmo(bot, false);
}

int BotManager::pickObjectiveWaypoint(Game& game, const Player& bot, BotBrain& brain) {
    const auto& wps = game.map().waypoints;
    if (wps.empty()) return -1;

    auto findByTag = [&](const std::string& tag) -> int {
        for (size_t i = 0; i < wps.size(); ++i) {
            if (wps[i].tag == tag) return int(i);
        }
        return -1;
    };

    if (game.map().mode == GameMode::BombDefusal) {
        if (game.bomb().planted && !game.bomb().exploded && !game.bomb().defused) {
            return game.map().findNearestWaypoint(game.bomb().pos);
        }
        if (bot.team == Team::Terrorist) {
            std::string siteTag = (brain.preferredSite == 0) ? "site_a" : "site_b";
            int wp = findByTag(siteTag);
            if (wp >= 0) return wp;
        } else {
            // CT defends sites or mid
            int choice = (bot.id + game.roundNumber()) % 3;
            std::string tag = (choice == 0) ? "site_a" : ((choice == 1) ? "site_b" : "mid_doors_n");
            int wp = findByTag(tag);
            if (wp >= 0) return wp;
        }
    } else if (game.map().mode == GameMode::HostageRescue) {
        if (bot.team == Team::CounterTerrorist) {
            // Check if a hostage is following this bot
            bool escorting = false;
            for (const auto& h : game.hostages()) {
                if (h.alive && !h.rescued && h.followingPlayerId == bot.id) {
                    escorting = true;
                    break;
                }
            }
            int wp = findByTag(escorting ? "rescue" : "hostage");
            if (wp >= 0) return wp;
        } else {
            int wp = findByTag("hostage");
            if (wp >= 0) return wp;
        }
    } else if (game.map().mode == GameMode::Assassination) {
        int wp = findByTag("vip_escape");
        if (wp >= 0) return wp;
    }

    return game.rng().rangeInt(0, int(wps.size()) - 1);
}

InputState BotManager::computeInput(Game& game, Player& bot, float dt) {
    InputState in;
    if (!bot.alive) return in;

    BotBrain* brain = getBrain(bot.id);
    if (game.roundPhase() == RoundPhase::FreezeTime) {
        performBotBuy(game, bot, *brain);
        return in;
    }

    // Reload if empty
    if (auto* wi = bot.activeWeaponInst()) {
        if (wi->id != WeaponId::Knife && wi->clip == 0 && wi->reserve > 0 && !bot.reloading) {
            in.reload = true;
        }
        // Switch to primary if available and not planting
        if (bot.primary.id != WeaponId::None && bot.primary.clip + bot.primary.reserve > 0 &&
            bot.activeSlot != WeaponSlot::Primary && !bot.planting) {
            bot.selectSlot(WeaponSlot::Primary);
        }
    }

    // 1. Scan for visible enemies (blocked by smoke clouds!)
    int bestEnemy = -1;
    float bestDist = 1800.0f;
    Vec3 eye = bot.eyePos();

    for (const auto& other : game.players()) {
        if (!other.alive || other.team == bot.team || other.team == Team::Spectator) continue;
        Vec3 targetEye = other.pos + Vec3{0, 0, other.height * 0.65f};
        float d = dist3D(eye, targetEye);
        if (d > bestDist) continue;
        if (!game.map().hasLineOfSight(eye, targetEye)) continue;

        // Smoke occlusion check
        bool inSmoke = false;
        for (const auto& sm : game.smokes()) {
            Vec3 seg = targetEye - eye;
            float segLen = seg.length();
            if (segLen > 1.0f) {
                float t = clampf((sm.pos - eye).dot(seg) / (segLen * segLen), 0.0f, 1.0f);
                Vec3 closest = eye + seg * t;
                if (dist3D(closest, sm.pos) < sm.radius * 0.85f) {
                    inSmoke = true;
                    break;
                }
            }
        }
        if (inSmoke || bot.flashBlind > 0.45f) continue;

        bestDist = d;
        bestEnemy = other.id;
    }

    // 2. Check bomb plant / defuse objectives
    if (game.map().mode == GameMode::BombDefusal) {
        if (bot.team == Team::Terrorist && bot.hasC4 && bot.inBombSite &&
            !game.bomb().planted && bestEnemy < 0) {
            bot.selectSlot(WeaponSlot::C4);
            in.fire = true;
            in.crouch = true;
            return in;
        }
        if (bot.team == Team::CounterTerrorist && game.bomb().planted &&
            !game.bomb().defused && !game.bomb().exploded && bestEnemy < 0) {
            if (dist3D(bot.pos, game.bomb().pos) < 88.0f) {
                Vec3 toBomb = (game.bomb().pos - eye).normalized();
                float ty, tp;
                vectorToAngles(toBomb, ty, tp);
                in.yawDelta = -clampf(wrapAngleDeg(ty - bot.yaw), -180.0f * dt, 180.0f * dt);
                in.pitchDelta = -clampf(tp - bot.pitch, -120.0f * dt, 120.0f * dt);
                in.use = true;
                in.crouch = true;
                return in;
            }
        }
    }

    // Hostage use
    if (game.map().mode == GameMode::HostageRescue && bot.team == Team::CounterTerrorist && bestEnemy < 0) {
        for (const auto& h : game.hostages()) {
            if (h.alive && !h.rescued && h.followingPlayerId < 0 && dist3D(bot.pos, h.pos) < 92.0f) {
                in.use = true;
                brain->goalWaypoint = -1; // re-pick to rescue zone
                break;
            }
        }
    }

    // 3. Combat behavior if enemy spotted
    if (bestEnemy >= 0) {
        const Player* enemy = game.findPlayer(bestEnemy);
        if (enemy && enemy->alive) {
            if (brain->targetEnemyId != bestEnemy) {
                brain->targetEnemyId = bestEnemy;
                brain->reactionTimer = 0.22f + (1.0f - brain->skill) * 0.28f;
            }
            brain->reactionTimer = std::max(0.0f, brain->reactionTimer - dt);

            Vec3 aimPt = enemy->pos + Vec3{0, 0, enemy->height * (brain->skill > 0.72f ? 0.82f : 0.62f)};
            Vec3 toEnemy = (aimPt - eye).normalized();
            float desiredYaw, desiredPitch;
            vectorToAngles(toEnemy, desiredYaw, desiredPitch);

            float dYaw = wrapAngleDeg(desiredYaw - bot.yaw);
            float dPitch = desiredPitch - bot.pitch;
            float turnRate = (260.0f + brain->skill * 220.0f) * dt;
            in.yawDelta = -clampf(dYaw, -turnRate, turnRate);
            in.pitchDelta = -clampf(dPitch, -turnRate * 0.75f, turnRate * 0.75f);

            // Strafe during combat
            brain->strafeTimer -= dt;
            if (brain->strafeTimer <= 0.0f) {
                brain->strafeTimer = game.rng().range(0.45f, 1.1f);
                brain->strafeDir = (game.rng().nextFloat() < 0.5f) ? -1.0f : 1.0f;
            }
            if (bestDist > 260.0f) {
                if (brain->strafeDir > 0) in.right = true; else in.left = true;
                if (bestDist > 680.0f) in.crouch = true;
            } else {
                in.backward = (bestDist < 120.0f);
                if (brain->strafeDir > 0) in.right = true; else in.left = true;
            }

            // Fire bursts when aligned
            if (brain->reactionTimer <= 0.0f && std::fabs(dYaw) < 12.0f && std::fabs(dPitch) < 12.0f) {
                brain->burstTimer += dt;
                float cycle = std::fmod(brain->burstTimer, 0.55f);
                if (cycle < 0.32f) {
                    in.fire = true;
                    in.firePressed = (cycle < dt * 1.5f);
                }
            }
            return in;
        }
    } else {
        brain->targetEnemyId = -1;
    }

    // 4. Waypoint Navigation
    const auto& wps = game.map().waypoints;
    if (!wps.empty()) {
        if (brain->goalWaypoint < 0 || size_t(brain->goalWaypoint) >= wps.size()) {
            brain->goalWaypoint = pickObjectiveWaypoint(game, bot, *brain);
        }
        int nearest = game.map().findNearestWaypoint(bot.pos);
        if (brain->targetWaypoint < 0 || size_t(brain->targetWaypoint) >= wps.size() ||
            dist2D(bot.pos, wps[size_t(brain->targetWaypoint)].pos) < 64.0f) {
            if (nearest == brain->goalWaypoint) {
                // Reached goal! Pick a patrol neighbor or stay near bomb/site
                if (!wps[size_t(nearest)].neighbors.empty()) {
                    const auto& nbs = wps[size_t(nearest)].neighbors;
                    brain->goalWaypoint = nbs[size_t(game.rng().rangeInt(0, int(nbs.size()) - 1))];
                }
            }
            brain->targetWaypoint = game.map().findNextWaypoint(nearest, brain->goalWaypoint);
        }

        // Unstuck detection
        brain->stuckTimer += dt;
        if (brain->stuckTimer > 1.2f) {
            if (dist2D(bot.pos, brain->lastCheckPos) < 24.0f) {
                in.jump = true;
                brain->strafeDir = -brain->strafeDir;
                brain->goalWaypoint = game.rng().rangeInt(0, int(wps.size()) - 1);
                brain->targetWaypoint = game.map().findNearestWaypoint(bot.pos);
            }
            brain->lastCheckPos = bot.pos;
            brain->stuckTimer = 0.0f;
        }

        if (brain->targetWaypoint >= 0 && size_t(brain->targetWaypoint) < wps.size()) {
            Vec3 dst = wps[size_t(brain->targetWaypoint)].pos;
            Vec3 toDst = dst - bot.pos;
            float desiredYaw = std::atan2(toDst.y, toDst.x) * RAD2DEG;
            float dYaw = wrapAngleDeg(desiredYaw - bot.yaw);
            float turnRate = 240.0f * dt;
            in.yawDelta = -clampf(dYaw, -turnRate, turnRate);
            in.pitchDelta = -clampf(0.0f - bot.pitch, -120.0f * dt, 120.0f * dt);
            in.forward = true;
            if (std::fabs(dYaw) > 70.0f) {
                if (dYaw > 0) in.left = true; else in.right = true;
            }
        }
    }

    return in;
}

} // namespace cs15
