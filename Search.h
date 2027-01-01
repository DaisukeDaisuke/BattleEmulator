#pragma once
#include "BattleEmulator.h"
#include <compare>
#include <span>
#include <iosfwd>
#include <vector>

namespace gaikotu {
using BE = BattleEmulator;
struct Input {
    BE::Action command;
    bool off = false;
    int enemy = -1, taken = -1, dealt = -1, first = -1;
    int choice = -1; // 2 * roster slot + param5, or unresolved
    std::span<const int> damageLog{}; // chronological frontend stream; caller-owned
    bool lastObserved = false;
    bool unplayed = false; // terminal enemy hit before the player's command
    int recovery = -1; // hN / herbN; bare tokens omit the amount check
    bool logRecovery = false; // tagged HUD values; legacy streams contain only hits
    static constexpr int unknownRecovery = 0xffff;
    bool matches(const BE::Turn& turn, BE::State& state) const;
};
using Path = std::vector<Input>;
struct Node {
    BE::State battle;
    BE::CameraState camera;
};
// One entry per executed enemy/hero event, not State::position (C draws).
struct BattleResult {
    int position = 0, equipmentChanges = 0;
    auto operator<=>(const BattleResult&) const = default;
    void record(const BE::State& before, const BE::Turn& turn, const BE::State& after);
};
struct Result {
    Path path; // full verified worst leaf; dumpTable publishes only the common moves
    BattleResult exact;
    uint64_t transitions = 0, cameraReplays = 0, forks = 0;
    bool won = false, limited = false, prefixMatched = false;
};
void dumpTable(std::ostream& out, const Node& initial, uint64_t seed, const Result& plan,
               std::span<const Input> fixed);
struct Outcome {
    BE::Turn turn;
    BE::State after;
    std::vector<Node> histories;
};
// Group by visible events, not by camera choice or hidden RNG state.
std::vector<Outcome> outcomes(std::span<const Node> nodes, Input input);
struct Matches {
    uint64_t count = 0, turns = 0;
    std::vector<uint64_t> seeds;
};

// Half-open range. A seed with several compatible camera paths counts once.
Matches bruteForce(const Node& initial, uint64_t start, uint64_t end,
                   std::span<const Input> observations, int threads);
struct SearchRequest {
    const Node& initial;
    uint64_t seed;
    std::span<const Input> prefix;
    int maxExtraTurns = 32;
    uint64_t budget = UINT64_MAX;
    Result run() const;
};
Result shortest(const Node& initial, uint64_t seed, std::span<const Input> prefix,
                int maxExtraTurns, uint64_t budget);
void replay(const Node& initial, uint64_t seed, std::span<const Input> inputs, bool trace);
}
