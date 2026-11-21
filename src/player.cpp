#include "cs15/player.hpp"

#include <algorithm>
#include <cmath>

namespace cs15 {

WeaponId Player::activeWeaponId() const {
    switch (activeSlot) {
        case WeaponSlot::Primary:   return primary.id;
        case WeaponSlot::Secondary: return secondary.id;
        case WeaponSlot::Knife:     return WeaponId::Knife;
        case WeaponSlot::Grenade:
            if (activeGrenade == WeaponId::HEGrenade && heCount > 0) return WeaponId::HEGrenade;
            if (activeGrenade == WeaponId::Flashbang && flashCount > 0) return WeaponId::Flashbang;
            if (activeGrenade == WeaponId::SmokeGrenade && smokeCount > 0) return WeaponId::SmokeGrenade;
            if (heCount > 0) return WeaponId::HEGrenade;
            if (flashCount > 0) return WeaponId::Flashbang;
            if (smokeCount > 0) return WeaponId::SmokeGrenade;
            return WeaponId::None;
        case WeaponSlot::C4:        return hasC4 ? WeaponId::C4 : WeaponId::None;
    }
    return WeaponId::Knife;
}

WeaponInstance* Player::activeWeaponInst() {
    if (activeSlot == WeaponSlot::Primary && primary.id != WeaponId::None) return &primary;
    if (activeSlot == WeaponSlot::Secondary && secondary.id != WeaponId::None) return &secondary;
    if (activeSlot == WeaponSlot::Knife) return &knife;
    return nullptr;
}

const WeaponInstance* Player::activeWeaponInst() const {
    if (activeSlot == WeaponSlot::Primary && primary.id != WeaponId::None) return &primary;
    if (activeSlot == WeaponSlot::Secondary && secondary.id != WeaponId::None) return &secondary;
    if (activeSlot == WeaponSlot::Knife) return &knife;
    return nullptr;
}

float Player::currentMaxSpeed() const {
    const auto& spec = getWeaponSpec(activeWeaponId());
    float spd = spec.maxSpeed;
    if (zoomLevel > 0) spd *= 0.62f;
    if (crouching) spd *= 0.36f;
    if (stamina > 0.0f) spd *= clampf(1.0f - stamina * 0.45f, 0.45f, 1.0f);
    return spd;
}

float Player::currentFOV() const {
    const auto& spec = getWeaponSpec(activeWeaponId());
    if (zoomLevel == 1) {
        return (spec.zoomLevels == 1) ? 55.0f : 40.0f;
    }
    if (zoomLevel >= 2) return 15.0f;
    return 90.0f;
}

void Player::resetForRound(const SpawnPoint& sp, bool fullReset) {
    alive = true;
    health = 100;
    pos = sp.pos;
    vel = {0, 0, 0};
    yaw = sp.yaw;
    pitch = 0.0f;
    onGround = false;
    crouching = false;
    height = PLAYER_STAND_HEIGHT;
    eyeHeight = PLAYER_EYE_STAND;
    stamina = 0.0f;

    reloading = false;
    reloadTimer = 0.0f;
    nextAttackTime = 0.0f;
    zoomLevel = 0;
    recoilKickPitch = 0.0f;
    recoilKickYaw = 0.0f;
    accuracyPenalty = 0.0f;
    shotsFired = 0;
    muzzleFlashTimer = 0.0f;
    viewKickBack = 0.0f;
    vmAnim = ViewAnim::Draw;
    vmAnimTime = 0.0f;
    flashBlind = 0.0f;
    damageFlash = 0.0f;
    planting = false;
    plantProgress = 0.0f;
    defusing = false;
    defuseProgress = 0.0f;
    deathTimer = 0.0f;
    nightVisionOn = false;

    knife.id = WeaponId::Knife;

    if (fullReset || !alive) {
        armor = 0;
        hasHelmet = false;
        hasDefuseKit = false;
        hasNightVision = false;
        primary = {};
        secondary = {};
        heCount = 0;
        flashCount = 0;
        smokeCount = 0;
        hasC4 = false;
    }

    if (isVIP) {
        armor = 200;
        hasHelmet = true;
        primary = {};
        giveWeapon(WeaponId::USP);
        activeSlot = WeaponSlot::Secondary;
        return;
    }

    if (secondary.id == WeaponId::None) {
        giveWeapon(team == Team::Terrorist ? WeaponId::Glock18 : WeaponId::USP);
    } else {
        // Refill clip at round start if survived
        const auto& spw = getWeaponSpec(secondary.id);
        secondary.clip = spw.clipSize;
    }

    if (primary.id != WeaponId::None) {
        const auto& spw = getWeaponSpec(primary.id);
        primary.clip = spw.clipSize;
        activeSlot = WeaponSlot::Primary;
        lastSlot = WeaponSlot::Secondary;
    } else {
        activeSlot = WeaponSlot::Secondary;
        lastSlot = WeaponSlot::Knife;
    }
}

void Player::giveWeapon(WeaponId wid) {
    if (wid == WeaponId::None) return;
    const auto& spec = getWeaponSpec(wid);
    if (wid == WeaponId::HEGrenade) { heCount = std::min(1, heCount + 1); activeGrenade = wid; return; }
    if (wid == WeaponId::Flashbang) { flashCount = std::min(2, flashCount + 1); activeGrenade = wid; return; }
    if (wid == WeaponId::SmokeGrenade) { smokeCount = std::min(1, smokeCount + 1); activeGrenade = wid; return; }
    if (wid == WeaponId::C4) { hasC4 = true; return; }

    WeaponInstance inst;
    inst.id = wid;
    inst.clip = spec.clipSize;
    inst.reserve = spec.maxReserve;
    inst.silenced = false;
    inst.burstMode = false;

    if (spec.slot == WeaponSlot::Primary) {
        primary = inst;
        selectSlot(WeaponSlot::Primary);
    } else if (spec.slot == WeaponSlot::Secondary) {
        secondary = inst;
        if (primary.id == WeaponId::None) selectSlot(WeaponSlot::Secondary);
    }
}

void Player::selectSlot(WeaponSlot slot) {
    if (slot == WeaponSlot::Primary && primary.id == WeaponId::None) return;
    if (slot == WeaponSlot::Secondary && secondary.id == WeaponId::None) return;
    if (slot == WeaponSlot::Grenade) {
        if (heCount + flashCount + smokeCount == 0) return;
        // Cycle grenades if already holding slot 4
        if (activeSlot == WeaponSlot::Grenade) {
            if (activeGrenade == WeaponId::HEGrenade) {
                if (flashCount > 0) activeGrenade = WeaponId::Flashbang;
                else if (smokeCount > 0) activeGrenade = WeaponId::SmokeGrenade;
            } else if (activeGrenade == WeaponId::Flashbang) {
                if (smokeCount > 0) activeGrenade = WeaponId::SmokeGrenade;
                else if (heCount > 0) activeGrenade = WeaponId::HEGrenade;
            } else {
                if (heCount > 0) activeGrenade = WeaponId::HEGrenade;
                else if (flashCount > 0) activeGrenade = WeaponId::Flashbang;
            }
        }
    }
    if (slot == WeaponSlot::C4 && !hasC4) return;

    if (slot != activeSlot) {
        lastSlot = activeSlot;
        activeSlot = slot;
        reloading = false;
        reloadTimer = 0.0f;
        zoomLevel = 0;
        planting = false;
        plantProgress = 0.0f;
        nextAttackTime = std::max(nextAttackTime, 0.25f);
        vmAnim = ViewAnim::Draw;
        vmAnimTime = 0.0f;
    }
}

void Player::toggleLastSlot() {
    WeaponSlot target = lastSlot;
    selectSlot(target);
}

void Player::cycleSlot(int dir) {
    std::vector<WeaponSlot> avail;
    if (primary.id != WeaponId::None) avail.push_back(WeaponSlot::Primary);
    if (secondary.id != WeaponId::None) avail.push_back(WeaponSlot::Secondary);
    avail.push_back(WeaponSlot::Knife);
    if (heCount + flashCount + smokeCount > 0) avail.push_back(WeaponSlot::Grenade);
    if (hasC4) avail.push_back(WeaponSlot::C4);
    if (avail.empty()) return;

    int curIdx = 0;
    for (size_t i = 0; i < avail.size(); ++i) {
        if (avail[i] == activeSlot) { curIdx = int(i); break; }
    }
    int nextIdx = (curIdx + (dir >= 0 ? 1 : -1) + int(avail.size())) % int(avail.size());
    selectSlot(avail[size_t(nextIdx)]);
}

bool Player::moveStep(const WorldMap& map, const InputState& in, float dt,
                      float gravity, bool frozen) {
    bool footstepPlayed = false;

    // Look update (always allowed even during freeze time, just like CS 1.5!)
    yaw = wrapAngleDeg(yaw - in.yawDelta);
    pitch = clampf(pitch - in.pitchDelta, -85.0f, 85.0f);

    // Decay timers/recoil
    stamina = std::max(0.0f, stamina - dt * 1.15f);
    flashBlind = std::max(0.0f, flashBlind - dt * 0.26f);
    damageFlash = std::max(0.0f, damageFlash - dt * 2.2f);
    muzzleFlashTimer = std::max(0.0f, muzzleFlashTimer - dt);
    viewKickBack = std::max(0.0f, viewKickBack - dt * 10.0f);
    vmAnimTime += dt;
    recoilKickPitch *= std::max(0.0f, 1.0f - dt * 11.0f);
    recoilKickYaw *= std::max(0.0f, 1.0f - dt * 11.0f);
    accuracyPenalty = std::max(0.0f, accuracyPenalty - dt * 2.8f);
    if (accuracyPenalty < 0.05f) shotsFired = 0;
    if (nextAttackTime > 0.0f) nextAttackTime = std::max(0.0f, nextAttackTime - dt);

    if (!alive) {
        deathTimer += dt;
        return false;
    }

    if (frozen || planting || defusing) {
        vel.x *= 0.8f;
        vel.y *= 0.8f;
        return false;
    }

    // Crouch handling
    bool wantCrouch = in.crouch;
    if (!wantCrouch && crouching) {
        // Ensure headroom to stand up
        AABB standBox = {{pos.x - PLAYER_HALF_WIDTH, pos.y - PLAYER_HALF_WIDTH, pos.z},
                         {pos.x + PLAYER_HALF_WIDTH, pos.y + PLAYER_HALF_WIDTH, pos.z + PLAYER_STAND_HEIGHT}};
        if (!map.overlapsSolid(standBox)) {
            crouching = false;
        }
    } else if (wantCrouch) {
        crouching = true;
    }
    height = crouching ? PLAYER_CROUCH_HEIGHT : PLAYER_STAND_HEIGHT;
    float targetEye = crouching ? PLAYER_EYE_CROUCH : PLAYER_EYE_STAND;
    eyeHeight += (targetEye - eyeHeight) * clampf(dt * 16.0f, 0.0f, 1.0f);

    // Noclip debug mode
    if (noclip) {
        auto basis = anglesToBasis(yaw, pitch);
        Vec3 move{0, 0, 0};
        if (in.forward)  move += basis.forward;
        if (in.backward) move -= basis.forward;
        if (in.right)    move += basis.right;
        if (in.left)     move -= basis.right;
        if (in.jump)     move.z += 1.0f;
        if (in.crouch)   move.z -= 1.0f;
        if (move.lengthSq() > 0.001f) move = move.normalized();
        pos += move * (450.0f * dt);
        return false;
    }

    // Horizontal wish direction (GoldSrc PM_Move)
    float yr = yaw * DEG2RAD;
    Vec3 fwd{std::cos(yr), std::sin(yr), 0.0f};
    Vec3 rgt{std::sin(yr), -std::cos(yr), 0.0f};

    Vec3 wishDir{0, 0, 0};
    if (in.forward)  wishDir += fwd;
    if (in.backward) wishDir -= fwd;
    if (in.right)    wishDir += rgt;
    if (in.left)     wishDir -= rgt;

    float maxSpd = currentMaxSpeed();
    if (in.walk && !crouching) maxSpd *= 0.52f;

    float wishSpeed = 0.0f;
    if (wishDir.lengthSq() > 1e-4f) {
        wishDir = wishDir.normalized();
        wishSpeed = maxSpd;
    }

    // GoldSrc friction + acceleration
    if (onGround) {
        // Friction (sv_friction = 4.0, sv_stopspeed = 100.0)
        float spd = vel.length2D();
        if (spd > 0.1f) {
            float control = std::max(spd, 100.0f);
            float drop = control * 4.5f * dt;
            float newSpd = std::max(0.0f, spd - drop);
            vel.x *= newSpd / spd;
            vel.y *= newSpd / spd;
        } else {
            vel.x = 0.0f;
            vel.y = 0.0f;
        }

        // Ground accelerate (sv_accelerate = 5.5)
        float curSpd = vel.x * wishDir.x + vel.y * wishDir.y;
        float addSpd = wishSpeed - curSpd;
        if (addSpd > 0.0f) {
            float accelSpd = std::min(addSpd, 5.5f * maxSpd * dt);
            vel.x += accelSpd * wishDir.x;
            vel.y += accelSpd * wishDir.y;
        }

        // Jump
        if (in.jump) {
            vel.z = PLAYER_JUMP_SPEED;
            onGround = false;
            stamina = std::min(1.0f, stamina + 0.35f);
        }
    } else {
        // Air accelerate (sv_airaccelerate = 10, cap 30 u/s for classic CS air strafing!)
        float airWish = std::min(wishSpeed, 30.0f);
        float curSpd = vel.x * wishDir.x + vel.y * wishDir.y;
        float addSpd = airWish - curSpd;
        if (addSpd > 0.0f) {
            float accelSpd = std::min(addSpd, 10.0f * maxSpd * dt);
            vel.x += accelSpd * wishDir.x;
            vel.y += accelSpd * wishDir.y;
        }
    }

    // Gravity
    vel.z -= gravity * dt;

    // Resolve X, Y with stair step-up, then Z
    auto makeBoxAt = [&](const Vec3& p) -> AABB {
        return {{p.x - PLAYER_HALF_WIDTH, p.y - PLAYER_HALF_WIDTH, p.z + 0.5f},
                {p.x + PLAYER_HALF_WIDTH, p.y + PLAYER_HALF_WIDTH, p.z + height}};
    };

    // Move X
    if (std::fabs(vel.x) > 1e-4f) {
        Vec3 tryP = pos;
        tryP.x += vel.x * dt;
        if (!map.overlapsSolid(makeBoxAt(tryP))) {
            pos.x = tryP.x;
        } else {
            // Try stepping up (stairs)
            bool stepped = false;
            if (onGround) {
                for (float sz = 4.0f; sz <= PLAYER_STEP_HEIGHT; sz += 4.0f) {
                    Vec3 upP = tryP;
                    upP.z += sz;
                    if (!map.overlapsSolid(makeBoxAt(upP))) {
                        pos = upP;
                        stepped = true;
                        break;
                    }
                }
            }
            if (!stepped) vel.x = 0.0f;
        }
    }

    // Move Y
    if (std::fabs(vel.y) > 1e-4f) {
        Vec3 tryP = pos;
        tryP.y += vel.y * dt;
        if (!map.overlapsSolid(makeBoxAt(tryP))) {
            pos.y = tryP.y;
        } else {
            bool stepped = false;
            if (onGround) {
                for (float sz = 4.0f; sz <= PLAYER_STEP_HEIGHT; sz += 4.0f) {
                    Vec3 upP = tryP;
                    upP.z += sz;
                    if (!map.overlapsSolid(makeBoxAt(upP))) {
                        pos = upP;
                        stepped = true;
                        break;
                    }
                }
            }
            if (!stepped) vel.y = 0.0f;
        }
    }

    // Move Z
    float prevVelZ = vel.z;
    Vec3 tryZ = pos;
    tryZ.z += vel.z * dt;
    if (!map.overlapsSolid(makeBoxAt(tryZ))) {
        pos.z = tryZ.z;
        onGround = false;
    } else {
        if (vel.z < 0.0f) {
            // Snap cleanly onto floor surface
            float lo = pos.z;
            float hi = tryZ.z;
            for (int iter = 0; iter < 6; ++iter) {
                float mid = 0.5f * (lo + hi);
                if (map.overlapsSolid(makeBoxAt({pos.x, pos.y, mid}))) hi = mid;
                else lo = mid;
            }
            pos.z = lo;
            if (!onGround && prevVelZ < -580.0f && !godMode) {
                // CS 1.5 fall damage
                int dmg = int((std::fabs(prevVelZ) - 580.0f) * 0.22f);
                if (dmg > 0) {
                    health -= dmg;
                    damageFlash = 0.5f;
                    if (health <= 0) { health = 0; alive = false; }
                }
            }
            if (!onGround && prevVelZ < -220.0f) {
                stamina = std::min(1.0f, stamina + 0.30f);
                footstepPlayed = true;
            }
            onGround = true;
        }
        vel.z = 0.0f;
    }

    // Check ground probe so walking off ledges transitions smoothly
    if (onGround) {
        if (!map.overlapsSolid(makeBoxAt({pos.x, pos.y, pos.z - 2.0f}))) {
            onGround = false;
        }
    }

    // Walk cycle & footsteps (silent when walking or crouching, authentic CS 1.5!)
    float horizSpd = vel.length2D();
    if (onGround && horizSpd > 20.0f) {
        walkCycle += dt * horizSpd * 0.045f;
        if (!in.walk && !crouching && horizSpd > 135.0f) {
            stepSoundTimer -= dt;
            if (stepSoundTimer <= 0.0f) {
                stepSoundTimer = 0.34f;
                footstepPlayed = true;
            }
        }
    }

    return footstepPlayed;
}

bool Player::raycastHitbox(const Vec3& origin, const Vec3& dir, float maxDist,
                           float& tOut, HitZone& zoneOut) const {
    if (!alive) return false;

    float h = height;
    float headBot = pos.z + h * 0.78f;
    float chestBot = pos.z + h * 0.50f;
    float stomBot = pos.z + h * 0.34f;

    AABB headBox{{pos.x - 8.5f, pos.y - 8.5f, headBot},
                 {pos.x + 8.5f, pos.y + 8.5f, pos.z + h + 2.0f}};
    AABB chestBox{{pos.x - 14.0f, pos.y - 14.0f, chestBot},
                  {pos.x + 14.0f, pos.y + 14.0f, headBot}};
    AABB stomBox{{pos.x - 13.0f, pos.y - 13.0f, stomBot},
                 {pos.x + 13.0f, pos.y + 13.0f, chestBot}};
    AABB legBox{{pos.x - 12.0f, pos.y - 12.0f, pos.z},
                {pos.x + 12.0f, pos.y + 12.0f, stomBot}};

    bool hit = false;
    float bestT = maxDist;
    HitZone bestZone = HitZone::None;
    Vec3 dummyN;

    auto check = [&](const AABB& b, HitZone z) {
        float t = 0.0f;
        if (b.intersectRay(origin, dir, bestT, t, dummyN)) {
            hit = true;
            bestT = t;
            bestZone = z;
        }
    };

    check(headBox, HitZone::Head);
    check(chestBox, HitZone::Chest);
    check(stomBox, HitZone::Stomach);
    check(legBox, HitZone::Limb);

    if (hit) {
        tOut = bestT;
        zoneOut = bestZone;
    }
    return hit;
}

} // namespace cs15
