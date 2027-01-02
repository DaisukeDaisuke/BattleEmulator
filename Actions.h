#pragma once
#include "BattleEmulator.h"

// Action bodies start at 021ebd9c and end before the 021594bc status tick.
// The turn driver handles ordering, pre-action checks, applying HP and camera.
namespace baramos {
struct Effect {
    int amount = 0;
    bool reflected = false;
};
// 021eb858: Baramos's triggers are 17 (50%) and 18 (75%). HP thresholds,
// recovery and criticals roll but cannot start either one.
inline void rageRolls(int *position, const Player &boss) {
    *position += boss.rage ? 1 : 2;
}

inline void checkHpThreshold(int *position, const Player &boss, int before, int after) {
    const int maxHp = int(boss.maxHp);
    if (after > 0 && ((before * 2 >= maxHp && after * 2 < maxHp) ||
                      (before * 4 >= maxHp && after * 4 < maxHp)))
        rageRolls(position, boss);
}

Effect enemyAction(int id, int *position, Player *players, bool combo);
int heroAction(int id, int *position, Player *players);
void updateStats(Player &hero);
void playCamera(int *position, const BattleResult &turn, Player *players,
                uint64_t *state, bool trace);
}
