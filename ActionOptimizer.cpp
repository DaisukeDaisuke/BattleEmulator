#include "ActionOptimizer.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdlib>
#include <limits>
#include <tuple>
#include <vector>

#include "BattleEmulator.h"
#include "lcg.h"

namespace {
using Clock = std::chrono::steady_clock;
constexpr int ActionCapacity = 350;
constexpr int NoPath = -1;

// Compare semantic fields, never padding or a hash alone, on exact replay.
auto fields(const Player& p) {
    return std::tie(p.hp, p.maxHp, p.atk, p.defaultATK, p.def, p.defaultDEF,
                    p.speed, p.defaultSpeed, p.HealPower, p.mp, p.maxMp,
                    p.specialCharge, p.dirtySpecialCharge, p.specialChargeTurn,
                    p.paralysis, p.paralysisLevel, p.paralysisTurns,
                    p.SpecialMedicineCount, p.defence, p.sleeping, p.sleepingTurn,
                    p.BuffLevel, p.BuffTurns, p.hasMagicMirror, p.MagicMirrorTurn,
                    p.AtkBuffLevel, p.AtkBuffTurn, p.TensionLevel, p.rage,
                    p.SageElixirCount, p.ElfinElixirCount, p.MagicWaterCount,
                    p.speedTurn, p.speedLevel, p.PoisonTurn, p.PoisonEnable,
                    p.SpecialAntidoteCount, p.acrobaticStar, p.acrobaticStarTurn);
}

struct Node {
    Player players[2];
    uint64_t state = 0;
    int rngPosition = 1;
    int resultPosition = 0;
    int changes = 0;
    int path = NoPath;
    int action = -1;
};

struct Path {
    int parent;
    int action;
};

int candidateActions(const Player& p, int (&actions)[11], bool equipment) {
    int n = 0;
    actions[n++] = BattleEmulator::ATTACK_ALLY;
    actions[n++] = BattleEmulator::DRAGON_SLASH;
    actions[n++] = BattleEmulator::DEFENCE;
    // In particular, never exploit FLEE's pre-status skip.
    if (!p.sleeping && !p.paralysis) actions[n++] = BattleEmulator::FLEE_ALLY;
    if (p.SpecialMedicineCount > 0) actions[n++] = BattleEmulator::SPECIAL_MEDICINE;
    for (int spell : {BattleEmulator::HEAL, BattleEmulator::CRACK_ALLY,
                      BattleEmulator::WOOSH_ALLY, BattleEmulator::CRACKLE}) {
        if (p.mp >= BattleEmulator::spellMpCost(spell)) actions[n++] = spell;
    }
    if (p.specialCharge && !p.dirtySpecialCharge && p.specialChargeTurn > 0
        && !p.sleeping && !p.paralysis) {
        actions[n++] = BattleEmulator::ACROBATIC_STAR;
        if (equipment) actions[n++] = BattleEmulator::ACROBATIC_STAR | BattleEmulator::ACTION_BARE_HANDS;
    }
    return n;
}

} // namespace

// Both menus fit on one page. Dragon Slash is the only implemented skill in
// this menu and is already at row zero. Only score complete winning inputs.
int ActionOptimizer::CursorMoves(const int actions[350], int length) {
    int spell = 0, moves = 0;
    for (int i = 0; i < length; ++i) {
        int row;
        switch (actions[i] & 0xffff) {
            case BattleEmulator::HEAL: row = 0; break;
            case BattleEmulator::CRACK_ALLY: row = 1; break;
            case BattleEmulator::WOOSH_ALLY: row = 2; break;
            case BattleEmulator::CRACKLE: row = 3; break;
            default: continue;
        }
        moves += std::abs(row - spell);
        spell = row;
    }
    return moves;
}

namespace {
struct Pass {
    int width, quota, hpBand, mpBand, healthWeight, starWeight;
    bool equipment = false;
};

// Approximate DP: preserve distinct RNG alignments, enemy rotation, camera,
// charge/Star windows and Buff expiry. Within each resource band retain the
// best tradeoff, rather than letting near-identical paths fill a whole beam.
uint64_t bucket(const Node& node, const Pass& pass) {
    const Player& a = node.players[0];
    const Player& e = node.players[1];
    uint64_t key = a.specialCharge ? a.specialChargeTurn : 0;
    key = key * 8 + (a.acrobaticStar ? a.acrobaticStarTurn : 0);
    key = key * 32 + (e.BuffLevel ? e.BuffLevel * 10 + e.BuffTurns : 0);
    key = key * 64 + a.mp / pass.mpBand;
    key = key * 128 + a.hp / pass.hpBand;
    return key * 1024 + e.hp / pass.hpBand;
}

int score(const Node& node, const Pass& pass) {
    const Player& a = node.players[0];
    const Player& e = node.players[1];
    int resources = pass.healthWeight * a.hp + 60 * a.mp + 150 * a.SpecialMedicineCount;
    if (a.acrobaticStar) resources += pass.starWeight * a.acrobaticStarTurn;
    if (a.specialCharge) resources += pass.starWeight * 2;
    if (pass.hpBand > 1) {
        resources += 90 * a.mp - e.BuffLevel * 250 * std::max(0, e.BuffTurns);
        resources -= 60 * std::max(0, 32 - a.hp);
    }
    const int scale = 2 * a.defaultATK;
    return 100 * e.hp - resources * std::min(e.hp, scale) / scale;
}

struct Rank {
    int score, index;
    bool operator<(const Rank& other) const {
        return std::tie(score, index) < std::tie(other.score, other.index);
    }
};

// Online local selection: keep at most quota distinct cells per alignment.
// The dense table is indexed by the emulator's camera and enemy rotation
// fields. Layer stamps let us reuse it without clearing every RNG slot.
struct Frontier {
    struct Group { int layer, base, count; };
    struct Cell { uint64_t key; int value, index; };
    std::vector<Group> table;
    std::vector<Cell> cells;
    std::vector<Node> nodes;
    std::vector<Rank> order;
    int layer = 0;

    void reset() {
        nodes.clear();
        cells.clear();
        order.clear();
        ++layer;
    }

    void offer(const Node& child, const Pass& pass) {
        const Player& p = child.players[0];
        const int camera = (child.state >> 8) & 15;
        const int rotation = (child.state >> 4) & 3;
        const size_t slot = ((child.rngPosition * 16 + camera) * 4 + rotation) * 4
                + 2 * p.specialCharge + p.acrobaticStar;
        if (slot >= table.size()) table.resize(slot + 16384);
        Group& g = table[slot];
        if (g.layer != layer) {
            g = {layer, int(cells.size()), 0};
            cells.resize(g.base + pass.quota);
        }
        const int value = score(child, pass);
        const uint64_t key = bucket(child, pass);
        const int end = g.base + g.count;
        int worst = g.base, index = g.base;
        for (; index < end; ++index) {
            if (cells[index].key == key) break;
            if (cells[index].value > cells[worst].value) worst = index;
        }
        if (index == end && g.count < pass.quota) {
            ++g.count;
            cells[index] = {key, value, int(nodes.size())};
            order.push_back({value, int(nodes.size())});
            nodes.push_back(child);
        } else {
            Cell& cell = cells[index == end ? worst : index];
            if (value >= cell.value) return;
            cell.key = key;
            cell.value = order[cell.index].score = value;
            nodes[cell.index] = child;
        }
    }
};
} // namespace

Genome ActionOptimizer::RunAlgorithm(const Player players[2], uint64_t seed, int turns,
                                     int maxGenerations, int actions[350], int seedOffset) {
    const auto started = Clock::now();
    // Leave time for the final independent replay and the caller's dump replay.
    const auto deadline = started + std::chrono::milliseconds(1475);
    (void)turns;
    (void)maxGenerations;
    (void)seedOffset;

    Genome best{};
    best.AllyPlayer = players[0];
    best.EnemyPlayer = players[1];
    best.turn = std::numeric_limits<int>::max();
    best.fitness = std::numeric_limits<int>::max();
    std::fill(std::begin(best.actions), std::end(best.actions), -1);
    int bestMoves = std::numeric_limits<int>::max();
    Genome switched = best;
    int switchedMoves = bestMoves, switchedChanges = bestMoves;
    // Keep a verified no-switch incumbent. Taking off and restoring the
    // weapon is only worthwhile for a full turn (three rows) of savings.
    const auto winner = [&]() -> const Genome& {
        return switched.Initialized && switched.fitness + 3 <= best.fitness ? switched : best;
    };

    int prefixLength = 0;
    while (prefixLength < ActionCapacity && actions[prefixLength] != -1) {
        best.actions[prefixLength] = actions[prefixLength];
        ++prefixLength;
    }
    // The caller's array, not a separately supplied turn count, defines prefix.
    std::array<int, ActionCapacity> gene;
    gene.fill(-1);
    std::copy_n(actions, prefixLength, gene.begin());

    Node root;
    root.players[0] = players[0];
    root.players[1] = players[1];
    BattleResult log;
    lcg::init(seed, true);
    if (players[1].hp != 0 && players[0].hp > 0 && prefixLength > 0) {
        BattleEmulator::Main(&root.rngPosition, prefixLength, gene.data(), root.players,
                             &log, seed, nullptr, nullptr, -1, &root.state);
        root.resultPosition = log.position;
        for (int i = 0; i < log.position; ++i)
            root.changes += (log.actions[i] & BattleEmulator::ACTION_EQUIPMENT_CHANGED) != 0;
    }

    const auto exactCandidate = [&](const Node& candidate, int length,
                                    const std::vector<Path>& paths) {
        std::array<int, ActionCapacity> full;
        full.fill(-1);
        std::copy_n(actions, prefixLength, full.begin());
        if (length > prefixLength) {
            full[length - 1] = candidate.action;
            int at = length - 2;
            for (int id = candidate.path; id != NoPath; id = paths[id].parent)
                full[at--] = paths[id].action;
        }
        const int moves = CursorMoves(full.data(), length);
        const bool changed = candidate.changes > root.changes;
        Genome& win = changed ? switched : best;
        int& moveLimit = changed ? switchedMoves : bestMoves;
        const int limit = changed ? switchedChanges : root.changes;
        if (std::tie(candidate.resultPosition, candidate.changes, moves) >= std::tie(win.fitness, limit, moveLimit)) return;
        Player replay[2] = {players[0], players[1]};
        int cursor = 1;
        uint64_t state = 0;
        BattleResult result;
        lcg::init(seed, true);
        // One whole-sequence call from the original world, independently of
        // incremental search nodes. This branch logs at most 875 rows in 350
        // turns (two/one alternating enemy actions plus the ally action).
        if (length > 0 && replay[0].hp > 0 && replay[1].hp != 0) {
            BattleEmulator::Main(&cursor, length, full.data(), replay, &result, seed,
                                 nullptr, nullptr, -1, &state);
        }
        const int count = result.position;
        const int played = static_cast<int>((state >> 12) & 0xfffff);
        if (played != length || replay[0].hp <= 0 || replay[1].hp != 0 || count != candidate.resultPosition
            || cursor != candidate.rngPosition || state != candidate.state
            || fields(replay[0]) != fields(candidate.players[0])
            || fields(replay[1]) != fields(candidate.players[1])) return;
        int changes = 0;
        for (int i = 0; i < count; ++i)
            changes += (result.actions[i] & BattleEmulator::ACTION_EQUIPMENT_CHANGED) != 0;
        if (changes != candidate.changes || std::tie(count, changes, moves) >= std::tie(win.fitness, limit, moveLimit)) return;
        if (changed) switchedChanges = changes;
        moveLimit = moves;
        win.Initialized = true;
        win.AllyPlayer = replay[0];
        win.EnemyPlayer = replay[1];
        win.position = cursor; // Genome.position remains the RNG cursor.
        win.state = state;
        win.fitness = count;   // Only a fresh BattleResult row count ranks wins.
        win.turn = played + 1;
        win.processed = played;
        std::copy(full.begin(), full.end(), std::begin(win.actions));
    };

    if (root.players[1].hp == 0) {
        exactCandidate(root, prefixLength, {});
        return best;
    }
    if (root.players[0].hp <= 0 || prefixLength >= ActionCapacity) return best;

    std::vector<Path> paths;
    std::vector<Node> beam;
    Frontier next;
    uint64_t transitions = 0;
    // Establish the unmodified weapon route first. Wider passes also use
    // coarser HP/MP bands to explore different ways to reach critical rolls.
    constexpr Pass passes[] = {
        {128, 2, 1, 1, 35, 500}, {512, 2, 1, 1, 65, 800},
        {2048, 3, 1, 1, 15, 200}, {4096, 4, 1, 1, 45, 1100},
        {8192, 6, 1, 1, 35, 500}, {16384, 10, 1, 1, 65, 800},
        {32768, 18, 1, 1, 15, 200}, {32768, 18, 1, 1, 45, 1100},
        {16384, 10, 24, 8, 35, 1100, true}, {32768, 18, 16, 5, 45, 550, true},
        {32768, 18, 1, 1, 65, 800, true}, {32768, 18, 1, 1, 35, 500, true},
        {65536, 32, 12, 4, 18, 500, true}
    };
    for (const Pass& pass : passes) {
        const int width = pass.width;
        beam.clear();
        paths.clear();
        beam.reserve(width);
        paths.reserve(width * 32);
        next.nodes.reserve(width * 2);
        beam.push_back(root);

        for (int depth = prefixLength; depth < ActionCapacity && !beam.empty(); ++depth) {
            if (Clock::now() >= deadline) return winner();
            next.reset();
            for (const Node& current : beam) {
                if (current.resultPosition + 1 > best.fitness) continue;
                // Living turns log 3/2 rows alternately. Without an active
                // Star, one turn gives at most one hit (including a counter
                // on activation). Crackle is bounded by 57 * 2.
                const bool lastTurn = current.resultPosition + 2 + ((depth + 1) & 1) >= best.fitness;
                const bool star = current.players[0].acrobaticStar;
                if (lastTurn && !star && current.players[1].hp > std::max(114, players[0].atk * 105 / 100)) continue;
                int possible[11];
                const int n = candidateActions(current.players[0], possible, pass.equipment && current.changes < 4);
                int starCursor = -1;
                bool lethal = false;
                for (int a = 0; a < n; ++a) {
                    if ((++transitions & 255) == 0 && Clock::now() >= deadline) return winner();
                    if (lethal && possible[a] != BattleEmulator::DEFENCE) continue;
                    if (lastTurn && !star && a > 0) {
                        const int id = possible[a] & 0xffff;
                        if (id != BattleEmulator::CRACKLE && id != BattleEmulator::CRACK_ALLY
                            && id != BattleEmulator::WOOSH_ALLY && id != BattleEmulator::ACROBATIC_STAR) continue;
                    }
                    Node child = current;
                    child.action = possible[a];
                    gene[depth] = child.action;
                    log.clear();
                    BattleEmulator::Main(&child.rngPosition, 1, gene.data(), child.players,
                                         &log, seed, nullptr, nullptr, -1, &child.state);
                    child.resultPosition += log.position;
                    // A failed cast after Drain Magic now leaves MP unchanged.
                    bool insufficientMP = child.players[0].mp < 0;
                    for (int r = 0; r < log.position; ++r)
                        insufficientMP = insufficientMP || log.amp[r] < 0;
                    if (a == 0 && child.players[0].hp == 0 && !log.initiative[0]) lethal = true;
                    if (insufficientMP || child.players[0].hp <= 0) continue;
                    // Star's self-targeted damage calculation can consume
                    // fewer rolls unarmed. Ignore identical rolls and conservatively
                    // exclude any zero-damage physical that could be a counter.
                    if (child.action == BattleEmulator::ACROBATIC_STAR) starCursor = child.rngPosition;
                    if (child.action & BattleEmulator::ACTION_BARE_HANDS) {
                        if (starCursor == child.rngPosition) continue;
                        bool counter = false;
                        for (int i = 0; i < log.position; ++i)
                            if ((log.actions[i] & 0xffff) == BattleEmulator::ATTACK_ENEMY && !log.damages[i]) counter = true;
                        if (counter) continue;
                    }
                    child.changes += child.players[0].defaultATK != current.players[0].defaultATK;
                    if (child.players[1].hp == 0) {
                        if (child.resultPosition <= best.fitness)
                            exactCandidate(child, depth + 1, paths);
                        if (!star && a == 0) break;
                        continue;
                    }
                    if (child.resultPosition + 1 > best.fitness) continue;
                    next.offer(child, pass);
                }
            }
            auto& order = next.order;
            if (order.size() > size_t(width)) {
                std::nth_element(order.begin(), order.begin() + width, order.end());
                order.resize(width);
            }
            beam.clear();
            for (const Rank& r : order) {
                Node& node = next.nodes[r.index];
                paths.push_back({node.path, node.action});
                node.path = static_cast<int>(paths.size()) - 1;
                beam.push_back(node);
            }
        }
    }
    return winner();
}

void ActionOptimizer::updateCompromiseScore(Genome&) {}
