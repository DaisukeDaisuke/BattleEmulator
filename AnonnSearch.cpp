#include "AnonnSearch.h"
#include "BattleEmulator.h"
#include "lcg.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstring>
#include <limits>
#include <queue>
#include <tuple>
#include <unordered_map>
#include <vector>

namespace AnonnSearch {
namespace {
using B = BattleEmulator;
using Clock = std::chrono::steady_clock;
constexpr uint32_t NoParent = std::numeric_limits<uint32_t>::max();
constexpr int MaxTurns = 349;
thread_local int selectedVariant = 0;
thread_local Statistics stats;

struct Node {
    Player p[2];
    uint64_t state = 0;
    int rng = 1;
    int turn = 0;
    int events = 0;
    int changes = 0;
    uint32_t path = NoParent;
    double priority = 0;
};
struct Link { uint32_t parent; int action; };
struct Choice { int action; };

bool resting(const Player& p) {
    return p.isStunned || p.sleeping || p.paralysis;
}
bool bare(const Player& p) { return p.defaultATK == B::ANONN_BARE_HANDS_ATK; }

// Do not hash padding, and do not merge states on a fingerprint alone.
auto fields(const Player& p) {
    return std::tie(p.hp, p.maxHp, p.atk, p.defaultATK, p.def, p.defaultDEF,
        p.speed, p.defaultSpeed, p.HealPower, p.mp, p.maxMp, p.specialCharge,
        p.dirtySpecialCharge, p.specialChargeTurn, p.paralysis, p.paralysisLevel,
        p.paralysisTurns, p.SpecialMedicineCount, p.defence, p.sleeping,
        p.sleepingTurn, p.BuffLevel, p.BuffTurns, p.hasMagicMirror,
        p.MagicMirrorTurn, p.AtkBuffLevel, p.AtkBuffTurn, p.TensionLevel,
        p.rage, p.SageElixirCount, p.ElfinElixirCount, p.MagicWaterCount,
        p.speedTurn, p.speedLevel, p.PoisonTurn, p.PoisonEnable,
        p.SpecialAntidoteCount, p.acrobaticStar, p.acrobaticStarTurn, p.isStunned, p.rageTurns);
}
uint64_t mix(uint64_t h, uint64_t x) {
    x ^= x >> 30; x *= 0xbf58476d1ce4e5b9ULL;
    x ^= x >> 27; x *= 0x94d049bb133111ebULL;
    return h ^ ((x ^ (x >> 31)) + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2));
}
template<class T> uint64_t valueBits(T v) { return static_cast<uint64_t>(v); }
uint64_t valueBits(double v) {
    uint64_t bits; std::memcpy(&bits, &v, sizeof(bits)); return bits;
}
uint64_t hashNode(const Node& n) {
    uint64_t h = mix(n.state, static_cast<uint64_t>(n.rng));
    for (const auto& p : n.p) {
        std::apply([&](const auto&... x) { ((h = mix(h, valueBits(x))), ...); }, fields(p));
    }
    return h;
}
bool sameState(const Node& a, const Node& b) {
    return a.rng == b.rng && a.state == b.state && a.turn == b.turn &&
        fields(a.p[0]) == fields(b.p[0]) && fields(a.p[1]) == fields(b.p[1]);
}
bool betterCost(const Node& a, const Node& b) {
    return std::tie(a.events, a.changes) < std::tie(b.events, b.changes);
}
bool rankedBefore(const Node& a, const Node& b) {
    return std::tie(a.priority, a.changes, a.rng) < std::tie(b.priority, b.changes, b.rng);
}

// Menu restrictions are search-side. This is not a new world validator.
bool safeCommand(const Player& p, int command) {
    const int a = command & B::ACTION_ID_MASK;
    const bool requestBare = (command & B::ACTION_BARE_HANDS) != 0;
    if (resting(p) && (a == B::FLEE_ALLY || requestBare != bare(p))) return false;
    if (command & ~(B::ACTION_ID_MASK | B::ACTION_BARE_HANDS)) return false;
    switch (a) {
    case B::MULTITHRUST: return !requestBare && p.mp >= 4;
    case B::ATTACK_ALLY: return !requestBare;
    case B::MIDHEAL: return p.mp >= 4;
    case B::HEAL: return p.mp >= 2;
    case B::BUFF: return p.mp >= 3;
    case B::SPECIAL_MEDICINE: return p.SpecialMedicineCount > 0;
    case B::MAGIC_WATER: return p.MagicWaterCount > 0;
    case B::GOSPEL_SONG: return p.specialCharge && !p.dirtySpecialCharge && p.specialChargeTurn > 0;
    case B::INACTIVE_ALLY: return true; // Also possible after a faster War Cry; checked in advance.
    case B::PSYCHE_UP_ALLY: case B::DOUBLE_UP: case B::DEFENCE: case B::FLEE_ALLY: return true;
    default: return false;
    }
}

// +/-1 stays on the page. Page changes preserve the row except when
// entering the last spell page, which has only Zaki.
template<int Size> constexpr auto menuDistances() {
    std::array<std::array<int, Size>, Size> d{};
    for (int i = 0; i < Size; ++i) {
        for (int j = 0; j < Size; ++j)
            d[i][j] = i / 4 == j / 4 ? (i < j ? j - i : i - j) : Size;
        if (i >= 4) d[i][i - 4] = 1;
        if (i / 4 < (Size - 1) / 4) d[i][std::min(i + 4, Size - 1)] = 1;
    }
    for (int k = 0; k < Size; ++k)
        for (int i = 0; i < Size; ++i)
            for (int j = 0; j < Size; ++j)
                d[i][j] = std::min(d[i][j], d[i][k] + d[k][j]);
    return d;
}
int menuMoves(const int* actions, int length) {
    static constexpr auto skills = menuDistances<12>();
    static constexpr auto spells = menuDistances<9>();
    int skill = 0, spell = 0, moves = 0;
    for (int i = 0; i < length; ++i) {
        switch (actions[i] & B::ACTION_ID_MASK) {
        case B::MULTITHRUST:    moves += skills[skill][6]; skill = 6; break;
        case B::PSYCHE_UP_ALLY: moves += skills[skill][9]; skill = 9; break;
        case B::DOUBLE_UP:      moves += skills[skill][11]; skill = 11; break;
        case B::HEAL:           moves += spells[spell][0]; spell = 0; break;
        case B::BUFF:           moves += spells[spell][3]; spell = 3; break;
        case B::MIDHEAL:        moves += spells[spell][6]; spell = 6; break;
        }
    }
    return moves;
}

int choices(const Node& n, std::array<Choice, 24>& out, bool extended = false) {
    const auto& p = n.p[0];
    const bool held = bare(p);
    // A carried rest runs the normal status processing without a menu input.
    if (resting(p)) {
        out[0].action = B::INACTIVE_ALLY | (held ? B::ACTION_BARE_HANDS : 0);
        return 1;
    }
    int count = 0;
    auto add = [&](int a) {
        for (int e = 0; e != 2; ++e) {
            bool requestBare = e == 0 ? held : !held;
            int command = a | (requestBare ? B::ACTION_BARE_HANDS : 0);
            if (safeCommand(p, command)) out[count++].action = command;
        }
    };
    if (p.TensionLevel < 4) add(B::PSYCHE_UP_ALLY);
    if (p.AtkBuffLevel < 2 || (extended && p.BuffLevel > -2)) add(B::DOUBLE_UP);
    add(B::MULTITHRUST);
    add(B::ATTACK_ALLY);
    if (p.BuffLevel < 2) add(B::BUFF);
    // A slower heal can recover damage taken this turn, even at full HP.
    if (extended && p.specialCharge) add(B::GOSPEL_SONG);
    if (extended || p.hp < p.maxHp) {
        add(B::SPECIAL_MEDICINE);
        add(B::MIDHEAL);
        add(B::HEAL);
    }
    if (p.mp < p.maxMp) add(B::MAGIC_WATER);
    add(B::DEFENCE);
    add(B::FLEE_ALLY);
    return count;
}

// This is only an ordering heuristic. It never proves victory or prunes a
// candidate on estimated damage. All damage/status/RNG transitions use Main.
double remaining(const Node& n, int policy) {
    const auto& p = n.p[0];
    const double tension[] = {1., 1.5, 2.5, 4., 6.};
    const double atkScale[] = {.5, .75, 1., 1.25, 1.5};
    double best = 1000.;
    for (int up = 0; up != 2; ++up) {
        if (up && p.AtkBuffLevel == 2) continue;
        double atk = B::ANONN_EQUIPPED_ATK * atkScale[up ? 4 : p.AtkBuffLevel + 2];
        double hit = std::max(1., (2. * atk - n.p[1].def) * .25);
        const double hits = policy == 2 ? 4. : 3.65;
        double throughput = hits * (hit * .5 * 6. + 12.) / 5.;
        for (int t = p.TensionLevel; t <= 4; ++t) {
            double damage = hits * (std::floor(hit * .5) * tension[t] + t * 3.);
            double rest = std::max(0., n.p[1].hp - damage);
            double cost = up + (t - p.TensionLevel) + 1. + rest / throughput;
            best = std::min(best, cost);
        }
    }
    const double hpRatio = p.hp / std::max(1., p.maxHp);
    double care = policy == 1 ? .9 : policy == 2 ? .12 : .4;
    double result = best + (resting(p) ? 1. : 0.) + care * (1. - hpRatio);
    result -= .055 * p.BuffLevel;
    if (p.mp < 4) result += .8;
    return result;
}

class Search {
    const Player* initial;
    uint64_t seed;
    std::array<int, 350> fixed{};
    int prefixLength = 0;
    Node root;
    Genome best{};
    int bestEvents = std::numeric_limits<int>::max();
    int bestChanges = std::numeric_limits<int>::max();
    std::vector<Link> paths;
    Clock::time_point deadline;
    std::array<int, 350> scratch{};
    BattleResult oneTurn;
    // Relaxed upper damage: no MP/survival restrictions, no buff
    // expiration, free equipment selection. Used only to rule out
    // suffixes that cannot reach the required HP even under these advantages.
    using Damage = std::array<std::array<double, 5>, 5>;
    Damage normal{}, volley{};
    std::array<Damage, 350> upperDamage{};

    bool expired() const { return Clock::now() >= deadline; }
    bool bounded(const Node& n) const {
        return n.turn >= MaxTurns || n.events >= bestEvents;
    }
    // In a volley the next critical roll is 9 draws later, plus at most
    // one critical multiplier and two rage draws. Allow every such spacing
    // and the larger 3-hit critical threshold throughout the cached stream.
    int criticalLimit() const {
        constexpr int end = 4997; // lcg::init(seed, true)
        auto hits = [](auto&& self, int i, int left) -> int {
            if (i > end) return 0;
            int cursor = i;
            int critical = lcg::getPercent<10000>(&cursor) < 83;
            if (left == 1 || (left == 4 && !critical)) return critical;
            int tail = 0;
            for (int gap = 9; gap <= 12; ++gap)
                tail = std::max(tail, self(self, i + gap, left - 1));
            return critical + tail;
        };
        int limit = 0;
        for (int i = root.rng; i <= end; ++i) limit = std::max(limit, hits(hits, i, 4));
        return limit;
    }
    void buildDamageBounds() {
        const int criticals = criticalLimit();
        constexpr double tension[] = {1., 1.5, 2.5, 4., 6.};
        constexpr double scale[] = {.5, .75, 1., 1.25, 1.5};
        const double equipped = std::max(B::ANONN_EQUIPPED_ATK, initial[0].defaultATK);
        for (int b = 0; b != 5; ++b) {
            // A negative ATK buff is allowed to disappear for free.
            const double atk = std::max<double>(initial[0].atk, equipped * scale[std::max(2, b)]);
            double base = (2. * atk - root.p[1].def) * .25;
            const double maxBase = std::floor(std::max(1., base > atk / 16. ? base * 17. / 16. + 1. : atk / 16.));
            for (int t = 0; t != 5; ++t) {
                normal[b][t] = std::max((maxBase * tension[t] + t * 3.) * 1.2, equipped * 1.05);
                double hit = std::floor(maxBase * .5) * tension[t] + t * 3.;
                volley[b][t] = (4 - criticals) * hit + criticals * std::max(hit * 1.2, maxBase);
            }
        }
        for (int turns = 1; turns <= MaxTurns; ++turns) {
            const auto& rest = upperDamage[turns - 1];
            for (int b = 0; b != 5; ++b) {
                for (int t = 0; t != 5; ++t) {
                    upperDamage[turns][b][t] = std::max({normal[b][t], volley[b][t] + rest[b][0],
                        rest[b][t], rest[b][std::min(4, t + 1)], rest[std::min(4, b + 2)][t]});
                }
            }
        }
    }
    bool advance(const Node& parent, int command, Node& child) {
        child = parent;
        scratch[parent.turn] = command;
        oneTurn.position = 0;
        oneTurn.turn = 0;
        B::Main(&child.rng, 1, scratch.data(), child.p, &oneTurn, seed,
            nullptr, nullptr, -1, &child.state);
        ++child.turn;
        child.events += oneTurn.position;
        ++stats.expanded;
        const int action = command & B::ACTION_ID_MASK;
        if (action == B::ATTACK_ALLY && child.p[1].hp != 0) return false;
        if (parent.turn >= prefixLength && parent.p[0].hp == parent.p[0].maxHp &&
            (action == B::HEAL || action == B::MIDHEAL || action == B::SPECIAL_MEDICINE || action == B::GOSPEL_SONG) &&
            (oneTurn.initiative[0] || !oneTurn.damages[0])) return false;
        for (int i = 0; i < oneTurn.position; ++i) {
            if ((oneTurn.actions[i] & B::ACTION_EQUIPMENT_CHANGED) != 0) ++child.changes;
            if ((oneTurn.actions[i] & B::ACTION_ID_MASK) == B::ATTACK_ALLY && action != B::ATTACK_ALLY) return false;
        }
        return child.p[0].hp > 0;
    }
    void saveVictory(const Node& candidate, uint32_t parent, int lastAction) {
        if (candidate.events > bestEvents ||
            (candidate.events == bestEvents && candidate.changes > bestChanges)) return;
        Genome replay{};
        std::copy(fixed.begin(), fixed.end(), replay.actions);
        int at = lastAction == -1 ? prefixLength - 1 : candidate.turn - 1;
        if (lastAction != -1) replay.actions[at--] = lastAction;
        for (uint32_t link = parent; link != NoParent; link = paths[link].parent) {
            replay.actions[at--] = paths[link].action;
        }
        if (at != prefixLength - 1) { ++stats.replayRejected; return; }
        // A prefix that has already won may contain unused commands after the
        // lethal turn. Keep them byte-for-byte; Main stops at the same victory.
        replay.actions[std::max(candidate.turn, prefixLength)] = -1;
        const int moves = menuMoves(replay.actions, candidate.turn);
        if (candidate.events == bestEvents && candidate.changes == bestChanges && moves >= stats.cursorMoves) return;
        Player p[2] = {initial[0], initial[1]};
        int rng = 1;
        uint64_t state = 0;
        BattleResult log;
        lcg::init(seed, true);
        B::Main(&rng, candidate.turn, replay.actions, p, &log, seed,
            nullptr, nullptr, -1, &state);
        int changed = 0;
        for (int i = 0; i < log.position; ++i) {
            if ((log.actions[i] & B::ACTION_EQUIPMENT_CHANGED) != 0) ++changed;
        }
        Node verified = candidate;
        verified.p[0] = p[0]; verified.p[1] = p[1];
        verified.rng = rng; verified.state = state;
        if (p[0].hp <= 0 || p[1].hp != 0 || log.turn + 1 != candidate.turn ||
            log.position != candidate.events || changed != candidate.changes ||
            !sameState(candidate, verified)) {
            ++stats.replayRejected;
            return;
        }
        replay.AllyPlayer = p[0]; replay.EnemyPlayer = p[1];
        replay.state = state; replay.position = rng;
        replay.turn = candidate.turn + 1; replay.processed = candidate.turn;
        replay.Initialized = true; replay.fitness = log.position;
        best = replay;
        bestEvents = log.position; bestChanges = changed;
        stats.victory = true;
        stats.exactPosition = bestEvents;
        stats.equipmentChanges = changed;
        stats.cursorMoves = moves;
    }
public:
    Search(const Player p[2], uint64_t s, Clock::time_point end) : initial(p), seed(s), deadline(end) {
        fixed.fill(-1);
        root.p[0] = p[0]; root.p[1] = p[1];
        best.turn = std::numeric_limits<int>::max();
        best.AllyPlayer = p[0]; best.EnemyPlayer = p[1];
    }
    bool prepare(const int prefix[350]) {
        while (prefixLength < 350 && prefix[prefixLength] != -1) {
            if (prefix[prefixLength] == 0) return false;
            fixed[prefixLength] = prefix[prefixLength];
            ++prefixLength;
        }
        stats.prefixLength = prefixLength;
        if (prefixLength >= 350) return false;
        std::copy(fixed.begin(), fixed.end(), best.actions);
        lcg::init(seed, true);
        for (int t = 0; t < prefixLength; ++t) {
            if (root.p[1].hp == 0) break;
            if (root.p[0].hp == 0 || t >= MaxTurns) return false;
            if (!safeCommand(root.p[0], fixed[t])) return false;
            Node next;
            if (!advance(root, fixed[t], next) && next.p[0].hp > 0) return false;
            root = next;
        }
        stats.inputValid = true;
        buildDamageBounds();
        if (root.p[1].hp == 0) saveVictory(root, NoParent, -1);
        return root.p[0].hp > 0 && root.p[1].hp != 0;
    }
    void beam(int width, int policy, Clock::time_point phaseEnd) {
        paths.clear();
        std::vector<Node> current{root};
        std::vector<Node> next;
        next.reserve(static_cast<size_t>(width) * 16);
        std::unordered_map<uint64_t, size_t> seen;
        seen.reserve(static_cast<size_t>(width) * 16);
        while (!current.empty() && !expired() && Clock::now() < phaseEnd) {
            next.clear(); seen.clear();
            // Path links avoid copying the 350-command array into every node.
            for (const Node& parent : current) {
                if (bounded(parent)) continue;
                std::array<Choice, 24> menu{};
                int count = choices(parent, menu);
                for (int k = 0; k < count; ++k) {
                    if ((stats.expanded & 127) == 0 && (expired() || Clock::now() >= phaseEnd)) return;
                    Node child;
                    if (!advance(parent, menu[k].action, child)) continue;
                    if (child.p[1].hp == 0) {
                        saveVictory(child, parent.path, menu[k].action);
                        continue;
                    }
                    if (bounded(child)) continue;
                    child.priority = remaining(child, policy) + .0004 * child.changes;
                    uint64_t hash = hashNode(child);
                    auto it = seen.find(hash);
                    if (it != seen.end() && sameState(child, next[it->second])) {
                        if (!betterCost(child, next[it->second])) continue;
                        child.path = next[it->second].path;
                        paths[child.path] = {parent.path, menu[k].action};
                        next[it->second] = child;
                        continue;
                    }
                    child.path = static_cast<uint32_t>(paths.size());
                    paths.push_back({parent.path, menu[k].action});
                    seen[hash] = next.size();
                    next.push_back(child);
                }
            }
            if (next.size() > static_cast<size_t>(width)) {
                std::nth_element(next.begin(), next.begin() + width, next.end(), rankedBefore);
                next.resize(width);
            }
            std::sort(next.begin(), next.end(), rankedBefore);
            current.swap(next);
        }
    }
    void bestFirst(double weight, int policy, Clock::time_point phaseEnd) {
        paths.clear();
        std::vector<Node> nodes;
        nodes.reserve(65536);
        struct Entry { double score; int changes; uint32_t id; };
        auto cmp = [](const Entry& a, const Entry& b) {
            return std::tie(a.score, a.changes, a.id) > std::tie(b.score, b.changes, b.id);
        };
        std::priority_queue<Entry, std::vector<Entry>, decltype(cmp)> open(cmp);
        std::unordered_map<uint64_t, uint32_t> seen;
        seen.reserve(65536);
        nodes.push_back(root);
        open.push({root.events + weight * 2. * remaining(root, policy), root.changes, 0});
        while (!open.empty() && !expired() && Clock::now() < phaseEnd) {
            Node parent = nodes[open.top().id];
            open.pop();
            if (bounded(parent)) continue;
            std::array<Choice, 24> menu{};
            int count = choices(parent, menu, true);
            for (int k = 0; k < count; ++k) {
                if ((stats.expanded & 127) == 0 && (expired() || Clock::now() >= phaseEnd)) return;
                Node child;
                if (!advance(parent, menu[k].action, child)) continue;
                if (child.p[1].hp == 0) {
                    saveVictory(child, parent.path, menu[k].action);
                    continue;
                }
                if (bounded(child)) continue;
                uint64_t hash = hashNode(child);
                auto it = seen.find(hash);
                if (it != seen.end() && sameState(child, nodes[it->second]) &&
                    !betterCost(child, nodes[it->second])) continue;
                if (nodes.size() >= 500000) return;
                child.path = static_cast<uint32_t>(paths.size());
                paths.push_back({parent.path, menu[k].action});
                uint32_t id = static_cast<uint32_t>(nodes.size());
                seen[hash] = id;
                nodes.push_back(child);
                double score = child.events + weight * 2. * remaining(child, policy);
                open.push({score, child.changes, id});
            }
        }
    }
    void boundedDepthFirst(Clock::time_point phaseEnd, bool extended = false) {
        if (!hasVictory() || expired()) return;
        paths.clear();
        // Each live turn logs two events. Try both finish orders in one pass
        // per horizon. Do not merge tied histories: menu cost is path dependent.
        // Establish a verified equipment budget before trying extra support
        // moves. Don't add swaps for a saving of just one or two records.
        const int referenceEvents = bestEvents, referenceChanges = bestChanges;
        bool stop = false;
        auto visit = [&](auto&& self, const Node& parent, int turns) -> void {
            const Player& p = parent.p[0];
            const int b = p.AtkBuffLevel + 2, t = p.TensionLevel, hp = parent.p[1].hp;
            if (upperDamage[turns - p.isStunned][b][t] < hp) return;
            const int earliest = parent.events + 2 * turns - 1;
            const auto& rest = upperDamage[turns - 1];
            std::array<Choice, 24> menu;
            int count = choices(parent, menu, extended);
            for (int k = 0; k < count && !stop; ++k) {
                const int cmd = menu[k].action;
                const bool unarmed = cmd & B::ACTION_BARE_HANDS;
                // Both finishers require the spear, including after a swap.
                const int changes = parent.changes + (bare(p) != unarmed) + unarmed;
                if (earliest == bestEvents && changes > bestChanges) continue;
                if (extended && earliest + 1 > referenceEvents - 3 && changes > referenceChanges) continue;
                if (changes >= 6 && changes > bestChanges && earliest + 1 >= bestEvents) continue;
                // Apply the optimistic damage plan BEFORE simulating a command.
                double bound = rest[b][t];
                switch (cmd & B::ACTION_ID_MASK) {
                case B::PSYCHE_UP_ALLY: bound = rest[b][t + 1]; break;
                case B::DOUBLE_UP: bound = rest[std::min(4, b + 2)][t]; break;
                case B::HEAL: case B::MIDHEAL: bound = rest[b][0]; break;
                case B::ATTACK_ALLY:
                    if (turns != 1) continue;
                    bound = normal[b][t];
                    break;
                case B::MULTITHRUST: bound = volley[b][t] + rest[b][0]; break;
                }
                if (bound < hp) continue;
                if ((stats.expanded & 255) == 0 && (expired() || Clock::now() >= phaseEnd)) {
                    stop = true; return;
                }
                Node child;
                if (!advance(parent, cmd, child)) continue;
                if (child.p[1].hp == 0) {
                    saveVictory(child, parent.path, cmd);
                } else if (turns > 1) {
                    child.path = static_cast<uint32_t>(paths.size());
                    paths.push_back({parent.path, cmd});
                    self(self, child, turns - 1);
                    paths.pop_back();
                }
            }
        };
        for (int turns = 1; root.events + 2 * turns - 1 <= bestEvents && !stop; ++turns)
            visit(visit, root, turns);
    }
    bool hasVictory() const { return stats.victory; }
    Genome finish() { return best; }
};
}

void SetVariant(int variant) { selectedVariant = std::clamp(variant, 0, 9); }
const Statistics& LastStatistics() { return stats; }

Genome Run(const Player initial[2], uint64_t seed, const int prefix[350], int budgetMs) {
    const auto start = Clock::now();
    const auto deadline = start + std::chrono::milliseconds(std::max(1, budgetMs));
    stats = {};
    stats.variant = selectedVariant;
    Genome answer;
    {
    // Leave room for temporary frontier destruction and the caller's dump
    // replay. Statistics below include the search object's destruction.
    const auto end = deadline - std::chrono::milliseconds(std::min(50, std::max(0, budgetMs / 20)));
    Search search(initial, seed, end);
    if (search.prepare(prefix)) {
        switch (selectedVariant) {
        case 1: search.bestFirst(1.2, 0, deadline); break;
        case 2: search.bestFirst(1.8, 1, deadline); break;
        case 3: search.beam(512, 0, deadline); break;
        case 4: search.beam(4096, 1, deadline); break;
        case 5: search.beam(16384, 2, deadline); break;
        case 6: search.bestFirst(1., 2, deadline); break;
        case 7: search.beam(32768, 0, deadline); break;
        case 8:
            search.beam(512, 0, start + std::chrono::milliseconds(budgetMs / 10));
            search.boundedDepthFirst(deadline);
            break;
        case 9: search.beam(65536, 2, deadline); break;
        default:
            search.beam(512, 0, start + std::chrono::milliseconds(budgetMs / 10));
            if (!search.hasVictory()) {
                search.bestFirst(1.8, 1, start + std::chrono::milliseconds(budgetMs * 2 / 3));
            }
            if (!search.hasVictory()) search.beam(4096, 2, deadline);
            search.boundedDepthFirst(deadline);
            search.boundedDepthFirst(deadline, true);
            break;
        }
    }
    answer = search.finish();
    }
    stats.elapsedMs = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
    return answer;
}
}