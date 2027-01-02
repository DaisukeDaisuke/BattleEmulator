#pragma once
#include "BattleEmulator.h"
#include <chrono>
#include <iosfwd>
#include <optional>
#include <span>
#include <vector>

namespace hagure {
struct Step {
    int command; // packed, including bareMask
    int cameraChoice;
    BattleEmulator::Turn turn;
    BattleEmulator::State after;
    int amp;
    bool equipmentChanged;
};

struct BattleResult {
    std::vector<Step> steps;
    BattleEmulator::State finalState;
    int position=0; // executed actor records, not the C-table cursor
    int equipmentChanges=0;
    bool won() const { return finalState.enemyHp==0 && finalState.hp>0 && !finalState.escaped; }
};

using Clock=std::chrono::steady_clock;
inline constexpr auto searchBudget=std::chrono::milliseconds(1480);
// observed is the matched WebApi history. Its last turn may be partial.
// Only a complete, replayed victory is returned.
std::optional<BattleResult> SearchRequest(uint64_t seed, BattleEmulator::State initial,
    std::span<const int> prefix, std::span<const BattleEmulator::Turn> observed={},
    Clock::time_point deadline=Clock::now()+searchBudget);

void dumpTable(std::ostream& out,const BattleResult& result,size_t pastTurns);

// Common entry after wasm_prepare_input. The frontend supplies the seed;
// do not depend on the last scanned window, which may have had no hits.
std::optional<BattleResult> searchPrepared(int index,uint64_t seed,Clock::time_point deadline,
    std::ostream& out,std::span<const int> executed={});

#ifdef DEBUG3
int debug3();
#endif
}
