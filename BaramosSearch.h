#pragma once
#include "BattleEmulator.h"
#include <array>
#include <vector>

struct BaramosInput {
    int enemy[2 * BattleEmulator::MaxTurns]{};
    int hero[BattleEmulator::MaxTurns]{};
    int amounts[3 * BattleEmulator::MaxTurns]{};
    int enemyCount = 0, heroCount = 0, amountCount = 0;
};

struct BaramosRow {
    BattleResult turn;
    int hp, bossHp, mp, weapon;
    int attackTurns, defenceTurns, mirrorTurns, insulateTurns, chargeTurns;
};

struct BaramosResult {
    std::array<int, BattleEmulator::MaxTurns> actions{};
    std::array<int, 2> nextHp{};
    // Only publish through the first distinguishable battle. The rest of the
    // verified win assumes outcome [1], not a win guarantee for all outcomes.
    int publishedLength = 0;
    std::vector<BaramosRow> rows, previews;
    int prefixLength = 0, length = 0, elapsedMs = 0;
    bool inputValid = false, victory = false, replayVerified = false;
    int position = 0, equipmentChanges = 0;
};

namespace BaramosSearch {
int Match(const Player initial[2], uint64_t seed, const BaramosInput &input, uint64_t &turnsProcessed);
BaramosResult SearchRequest(const Player initial[2], uint64_t seed, const int *prefix,
                            int length, int budgetMs = 1500, const BaramosInput *observed = nullptr);
inline BaramosResult Run(const Player initial[2], uint64_t seed, const int *prefix,
                         int length, int budgetMs = 1500) {
    return SearchRequest(initial, seed, prefix, length, budgetMs);
}
#ifdef DEBUG3
void Benchmark(const Player initial[2]);
#endif
}
