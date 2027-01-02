#pragma once
#include "BattleEmulator.h"

// Action bodies start at 021ebd9c and end before the 021594bc status tick.
// The turn driver handles ordering, pre-action checks, applying HP and camera.
namespace baramos {
struct Effect {
    int amount = 0;
    bool reflected = false;
};
Effect enemyAction(int id, int *position, Player *players);
int heroAction(int id, int *position, Player *players);
void updateStats(Player &hero);
void playCamera(int *position, const int *actions, int count, Player *players,
                uint64_t *state, bool trace);
}
