#pragma once
#include <array>
#include <vector>

inline constexpr int KIRA_ACTORS = 9; // 0 + c0..c7
struct BattleRecord {
    int turn, actor, action, target, damage, rngBefore, rngAfter;
    bool critical, evaded, instantDeath=false;
    std::array<int,KIRA_ACTORS> hp{}, mp{};
    int recovered=0;
};
struct BattleResult {
    std::vector<BattleRecord> records;
    void clear() { records.clear(); }
};
