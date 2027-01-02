#include "BaramosSearch.h"
#include "lcg.h"
#include <algorithm>
#include <chrono>
#include <tuple>
#include <vector>
#ifdef DEBUG3
#include <iostream>
#include <random>
#endif

namespace {
using B = BattleEmulator;
using Clock = std::chrono::steady_clock;
using Path = std::array<int, B::MaxTurns>;

struct State {
    Player players[2];
    uint64_t camera = 0;
    int cursor = 1;
    int position = 0, changes = 0;

    bool step(int command) {
        auto &hero = players[0];
        if (!hero.hp || !players[1].hp || !B::legal(hero, command)) return false;
        const int before = hero.defaultATK;
        const auto log = B::resolve(players, &cursor, command);
        if (!hero.hp || !log.position) return false;
        // Baramos returns a turn-local BattleResult, including partial KO turns.
        position += log.position;
        changes += before != hero.defaultATK;
        if (players[1].hp) B::finish(players, &cursor, &camera, log);
        return true;
    }

    bool matches(const State &other) const {
        auto fields = [](const Player &p) {
            return std::tie(p.hp, p.mp, p.atk, p.defaultATK, p.def, p.defence,
                p.specialCharge, p.dirtySpecialCharge, p.specialChargeTurn,
                p.BuffLevel, p.BuffTurns, p.hasMagicMirror, p.MagicMirrorTurn,
                p.AtkBuffLevel, p.AtkBuffTurn, p.TensionLevel, p.rage, p.rageTurns,
                p.InsulateLevel, p.InsulateTurns, p.cameraRuntime);
        };
        return position == other.position && changes == other.changes &&
            cursor == other.cursor && camera == other.camera &&
            fields(players[0]) == fields(other.players[0]) && fields(players[1]) == fields(other.players[1]);
    }
};

struct Node {
    State state;
    Path actions{};
    int length = 0;
};

struct Search {
    const Player *initial;
    uint64_t seed;
    const int *prefix;
    Clock::time_point deadline;
    BaramosResult best{};

    bool improves(int position, int changes) const {
        return !best.victory || std::tie(position, changes) < std::tie(best.position, best.equipmentChanges);
    }

    void verify(const Node &node) {
        if (!improves(node.state.position, node.state.changes)) return;
        State replay{{initial[0], initial[1]}};
        std::array<int, 2> nextHp{};
        lcg::init(seed, true);
        for (int i = 0; i < node.length; ++i) {
            if (i < best.prefixLength && node.actions[i] != prefix[i]) return;
            if (!replay.step(node.actions[i])) return;
            if (i == best.prefixLength) nextHp = {replay.players[0].hp, replay.players[1].hp};
        }
        if (replay.players[1].hp != 0 || replay.players[0].hp <= 0 || !replay.matches(node.state) ||
            !improves(replay.position, replay.changes) || Clock::now() >= deadline) return;
        best.actions = node.actions;
        best.nextHp = nextHp;
        best.length = node.length;
        best.position = replay.position;
        best.equipmentChanges = replay.changes;
        best.victory = best.replayVerified = true;
    }
};

// Compare progress at equal event cost, not equal turn. Value stored tension
// against a successful thrust, and keep mirror duration for reflected damage.
int priority(const State &s, int gearCost) {
    const Player &p = s.players[0];
    constexpr int energy[] = {0, 208, 545, 1000, 1620};
    const int reserve = energy[p.TensionLevel] * (p.mp >= 8 ? 4 : p.mp >= 4 ? 3 : 1) / 4;
    const int mirror = p.hasMagicMirror ? 105 + 32 * std::max(0, p.MagicMirrorTurn) : 0;
    return -s.players[1].hp + reserve + mirror + p.hp * 3 / 4 + std::min(60, p.mp) * 2
        + p.BuffLevel * 32 + p.AtkBuffLevel * 24 + p.specialCharge * 28 - gearCost * s.changes;
}

// A bounded, approximate frontier. A cursor fixes the upcoming speed and
// enemy rolls. Compete locally within that cursor and tactical setup first,
// then select the best lanes globally. Collisions are heuristic pruning.
struct Layer {
    struct Slot { int score, index; };
    std::vector<Slot> slots;
    std::vector<int> active;
    std::vector<Node> nodes;

    explicit Layer(int width) : slots(4 * width, {0, -1}) {
        nodes.reserve(slots.size());
        active.reserve(slots.size());
    }

    void insert(const Node &node, int score) {
        const State &s = node.state;
        const auto &p = s.players[0];
        unsigned key = ((s.cursor * 5 + p.TensionLevel) * 2 + p.hasMagicMirror) * 2 + (p.AtkBuffLevel > 0);
        // On wider passes also keep a healthier alternative to a fragile lead.
        if (slots.size() >= 2048) key = 2 * key + (p.hp >= 150);
        key = (key * 2654435761u) % slots.size();
        auto &slot = slots[key];
        if (slot.index < 0) {
            active.push_back(key);
            slot.index = int(nodes.size());
            nodes.push_back(node);
        } else {
            auto &old = nodes[slot.index];
            if (score < slot.score || (score == slot.score && s.changes >= old.state.changes)) return;
            old = node;
        }
        slot.score = score;
    }

    void select(int width) {
        if (int(active.size()) > width)
            std::nth_element(active.begin(), active.begin() + width, active.end(),
                [&](int a, int b) { return slots[a].score > slots[b].score; });
    }

    void clear() {
        for (int key : active) slots[key].index = -1;
        nodes.clear();
        active.clear();
    }
};

template<class Visit>
void commands(const Player &p, Visit visit) {
    for (int id : {B::THUNDER_THRUST, B::MULTITHRUST, B::PSYCHE_UP_ALLY, B::MAGIC_MIRROR,
                   B::DOUBLE_UP, B::DEFENDING_CHAMPION, B::MERCURIAL_THRUST, B::BUFF,
                   B::DEFENCE, B::INSULATE, B::MORE_HEAL, B::FULLHEAL, B::GOSPEL_SONG}) {
        visit(id);
    }
    if (p.mp < 8 || p.hp > p.maxHp - 110) visit(B::MIDHEAL);
    if (p.mp < 4 || p.hp > p.maxHp - 58) visit(B::HEAL);
    for (int gear : {B::ACTION_SPEAR, B::ACTION_GANANN, B::ACTION_UMINARI, B::ACTION_BARE_HANDS}) {
        const int weapon = B::requestedAttack(gear, p.defaultATK);
        visit(B::ATTACK_ALLY | (weapon == p.defaultATK ? 0 : gear));
    }
    // At raised defence, changing the weapon selects different discarded
    // physical rolls on self-target actions, including tension attempts.
    if (p.BuffLevel > 0) {
        for (int gear : {B::ACTION_BARE_HANDS, B::ACTION_GANANN, B::ACTION_SPEAR}) {
            if (B::requestedAttack(gear, p.defaultATK) == p.defaultATK) continue;
            for (int id : {B::PSYCHE_UP_ALLY, B::MAGIC_MIRROR, B::DEFENDING_CHAMPION, B::FULLHEAL})
                visit(id | gear);
        }
    }
}

void explore(Search &search, const Node &root, int width, int gearCost) {
    // A continuing turn records exactly two or three events. A terminal
    // reflection or first strike can cost just one, so still test ties.
    Layer layers[] = {Layer(width), Layer(width), Layer(width), Layer(width)};
    layers[root.state.position % 4].insert(root, 0);
    for (int pos = root.state.position; pos < 3 * B::MaxTurns && search.improves(pos + 1, 0); ++pos) {
        auto &layer = layers[pos % 4];
        layer.select(width);
        const int count = std::min(width, int(layer.active.size()));
        for (int i = 0; i < count; ++i) {
            if (Clock::now() >= search.deadline) return;
            const auto &node = layer.nodes[layer.slots[layer.active[i]].index];
            if (!search.improves(pos + 1, node.state.changes)) continue;
            commands(node.state.players[0], [&](int id) {
                Node child = node;
                auto &s = child.state;
                if (!s.step(id)) return;
                child.actions[child.length++] = id;
                if (!s.players[1].hp) search.verify(child);
                else if (child.length < B::MaxTurns && search.improves(s.position + 1, s.changes))
                    layers[s.position % 4].insert(child, priority(s, gearCost));
            });
        }
        layer.clear();
    }
}
} // namespace

BaramosResult BaramosSearch::SearchRequest(const Player initial[2], uint64_t seed, const int *prefix,
                                          int length, int budgetMs) {
    const auto start = Clock::now();
    if (length < 0 || length > B::MaxTurns || (length && !prefix) || budgetMs <= 0) return {};
    Search search{initial, seed, prefix, start + std::chrono::milliseconds(std::min(budgetMs, 1500))};
    Node root{{{initial[0], initial[1]}}};
    lcg::init(seed, true);
    for (int i = 0; i < length; ++i) {
        if (!root.state.step(prefix[i])) return {};
        root.actions[root.length++] = prefix[i];
    }
    search.best.inputValid = true;
    search.best.prefixLength = length;
    if (!root.state.players[1].hp) search.verify(root);
    else if (length < B::MaxTurns) {
        // Alternate damage-oriented lanes with passes favouring fewer swaps.
        // Only the exact replay pair, never these weights, selects a winner.
        struct Pass { int width, gearCost; };
        constexpr Pass passes[] = {{64, 6}, {256, 55}, {512, 0}, {768, 120}, {1024, 6}};
        for (auto pass : passes) {
            if (Clock::now() >= search.deadline) break;
            explore(search, root, pass.width, pass.gearCost);
        }
    }
    search.best.elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start).count();
    return search.best;
}

#ifdef DEBUG3
void BaramosSearch::Benchmark(const Player initial[2]) {
    std::mt19937 random(1234);
    for (uint64_t seed = 95000000; seed < 95000016; ++seed) {
        State s{{initial[0], initial[1]}};
        Path prefix{};
        const int length = 1 + random() % 5;
        lcg::init(seed, true);
        int n = 0;
        while (n < length) {
            std::vector<int> legal;
            for (int id = B::ATTACK_ALLY; id <= B::FUBAAHA; ++id)
                if (B::legal(s.players[0], id)) legal.push_back(id);
            prefix[n++] = legal[random() % legal.size()];
            if (!s.step(prefix[n-1])) break;
        }
        const auto r = SearchRequest(initial, seed, prefix.data(), n);
        std::cout << seed << " prefix=" << n << " hp=" << s.players[0].hp << " verified=" << r.replayVerified
                  << " suffix=" << (r.victory ? r.length - n : 0) << " position=" << r.position
                  << " changes=" << r.equipmentChanges << " ms=" << r.elapsedMs << '\n';
    }
}
#endif
