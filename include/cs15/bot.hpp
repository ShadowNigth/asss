#pragma once

#include "cs15/math.hpp"
#include "cs15/player.hpp"

#include <vector>

namespace cs15 {

class Game;

struct BotBrain {
    int playerId = -1;
    int targetWaypoint = -1;
    int goalWaypoint = -1;
    int targetEnemyId = -1;
    float reactionTimer = 0.0f;
    float strafeDir = 1.0f;
    float strafeTimer = 0.0f;
    float burstTimer = 0.0f;
    float stuckTimer = 0.0f;
    Vec3 lastCheckPos{0, 0, 0};
    float skill = 0.65f; // 0.3 .. 0.95
    bool hasBought = false;
    int preferredSite = 0; // 0 = A, 1 = B
};

class BotManager {
public:
    void resetForRound(Game& game);
    void syncBots(Game& game);
    InputState computeInput(Game& game, Player& bot, float dt);

private:
    BotBrain* getBrain(int playerId);
    void performBotBuy(Game& game, Player& bot, BotBrain& brain);
    int pickObjectiveWaypoint(Game& game, const Player& bot, BotBrain& brain);

    std::vector<BotBrain> brains_;
};

} // namespace cs15
