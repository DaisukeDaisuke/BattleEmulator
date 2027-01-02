#pragma once
#include "BattleEmulator.h"
#include <array>

struct BaramosResult {
    std::array<int, BattleEmulator::MaxTurns> actions{};
    std::array<int, 2> nextHp{};
    int prefixLength = 0, length = 0, elapsedMs = 0;
    bool inputValid = false, victory = false, replayVerified = false;
};

namespace BaramosSearch {
BaramosResult Run(const Player initial[2], uint64_t seed, const int *prefix,
                  int length, int budgetMs = 1500);
}
