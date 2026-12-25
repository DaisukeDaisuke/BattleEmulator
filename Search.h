#pragma once
#include "BattleEmulator.h"
#include <span>
#include <iosfwd>
#include <vector>

namespace metaru {
using BE = BattleEmulator;
struct Input {
    BE::Action command;
    bool off = false;
    int enemy = -1, taken = -1, dealt = -1, first = -1;
    int choice = -1; // 2 * roster slot + param5, or unresolved
    std::span<const int> damageLog{}; // chronological frontend stream; caller-owned
    bool lastObserved = false;
    bool matches(const BE::Turn& turn, BE::State& state) const;
};
using Path = std::vector<Input>;
struct Node {
    BE::State battle;
    BE::CameraState camera;
};
struct Result {
    Path path;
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
Result shortest(const Node& initial, uint64_t seed, std::span<const Input> prefix,
                int maxExtraTurns, uint64_t budget);
std::vector<Path> branches(const Node& initial, uint64_t seed, std::span<const Input> inputs);
Node replay(const Node& initial, uint64_t seed, std::span<const Input> inputs,
            bool print, bool trace);
}
