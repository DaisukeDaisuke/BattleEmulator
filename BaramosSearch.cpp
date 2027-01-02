#include "BaramosSearch.h"
#include "lcg.h"
#include "DamageSources.h"
#include <span>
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

    bool prepare(int command, BattleResult &log) {
        auto &hero = players[0];
        if (!hero.hp || !players[1].hp || !B::legal(hero, command)) return false;
        const int before = hero.defaultATK;
        log = B::resolve(players, &cursor, command);
        if (!log.position) return false;
        // Baramos returns a turn-local BattleResult, including partial KO turns.
        position += log.position;
        changes += before != hero.defaultATK;
        return true;
    }

    BaramosRow row(const BattleResult &turn) const {
        const auto &p = players[0];
        // Zero denotes an active effect already rolling for expiry.
        auto remaining = [](bool active, int turns) { return active ? std::max(0, turns) : -1; };
        return {turn, p.hp, players[1].hp, p.mp, p.defaultATK,
                remaining(p.AtkBuffLevel, p.AtkBuffTurn), remaining(p.BuffLevel, p.BuffTurns),
                remaining(p.hasMagicMirror, p.MagicMirrorTurn), remaining(p.InsulateLevel, p.InsulateTurns),
                remaining(p.specialCharge, p.specialChargeTurn)};
    }

    void finish(const BattleResult &log, int choice) {
        camera::SetBranchChoice(choice / 2, (choice & 1) != 0);
        if (players[0].hp && players[1].hp) B::finish(players, &cursor, &camera, log);
    }

    // Like Gernick, supply (0,false) up front. Only a real unresolved read
    // requires another replay, always from the same pre-camera state.
    template<class Visit>
    void outcomes(const BattleResult &log, Visit visit) const {
        State child = *this;
        child.finish(log, 0);
        visit(child, 0);
        if (!camera::UsedBranchChoice()) return;
        const int count = 2 * child.players[0].cameraRuntime.presentationActorCount;
        auto covered = camera::EquivalentBranchChoices();
        for (int choice = 1; choice < count; ++choice) {
            if (covered & (UINT32_C(1) << choice)) continue;
            child = *this;
            child.finish(log, choice);
            covered |= camera::EquivalentBranchChoices();
            visit(child, choice);
        }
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

struct Observation {
    int enemy = 0, hero = 0, amount = 0;
    bool operator==(const Observation &) const = default;

    bool accept(const BaramosInput &input, const BattleResult &turn) {
        for (int i = 0; i < turn.position; ++i) {
            const int id = turn.actions[i];
            if (B::enemy(id)) {
                if (enemy == input.enemyCount || input.enemy[enemy++] != id) return false;
            } else if (hero == input.heroCount || (input.hero[hero++] & 0xffff) != id) return false;
            if (B::damaging(id) && (amount == input.amountCount || !damage_source::matches(
                    input.amounts[amount++], turn.damages[i], id, B::enemy(id)))) return false;
        }
        return true;
    }
    bool complete(const BaramosInput &input) const {
        return hero == input.heroCount && enemy == input.enemyCount && amount == input.amountCount;
    }
};

struct History {
    State state;
    Observation seen{};
    std::array<uint8_t, B::MaxTurns> choices{};
};

// Seed scan stops at the first complete match, before its final camera. A
// search instead needs *all* compatible histories including that last camera.
int histories(const Player initial[2], uint64_t seed, const int *prefix, int length,
              const BaramosInput *input, std::vector<History> &roots, uint64_t *processed) {
    const bool scan = processed != nullptr;
    if (scan) lcg::init(seed);
    else lcg::init(seed, true);
    History first{{{initial[0], initial[1]}}};
    std::span<const History> current(&first, 1);
    std::vector<History> next;
    if (!length && !scan) roots.push_back(first);
    for (int t = 0; t < (scan ? B::MaxTurns : length); ++t) {
        next.clear();
        // An enemy-first KO can end OCR without announcing a hero action.
        const int command = t < length ? prefix[t] : B::ATTACK_ALLY;
        for (const auto &parent : current) {
            if (processed) ++*processed;
            History h = parent;
            BattleResult log;
            if (!h.state.prepare(command, log) || (input && !h.seen.accept(*input, log))) continue;
            if (scan && h.seen.complete(*input)) return t + 1;
            if (!h.state.players[0].hp || (scan && !h.state.players[1].hp)) continue;
            if (!scan && input && t + 1 == length && !h.seen.complete(*input)) continue;
            // No allocation or random-access cache for first-turn rejects.
            if (scan && t == 0) lcg::initLazy(seed);
            h.state.outcomes(log, [&](const State &child, int choice) {
                for (const auto &old : next)
                    if (old.seen == h.seen && old.state.matches(child)) return;
                h.choices[t] = uint8_t(choice);
                next.push_back({child, h.seen, h.choices});
            });
        }
        roots.swap(next);
        if (roots.empty()) return 0;
        current = roots;
    }
    return scan ? 0 : length;
}

bool sameObservation(const BaramosRow &a, const BaramosRow &b) {
    return a.hp == b.hp && (a.bossHp == 0) == (b.bossHp == 0) && a.turn.position == b.turn.position &&
           a.turn.actions == b.turn.actions && a.turn.damages == b.turn.damages &&
           a.turn.reflected == b.turn.reflected;
}

struct Node {
    State state;
    Path actions{};
    int length = 0;
    std::vector<State> others{};

    // Keep indistinguishable worlds together. Score the first visible outcome
    // only, but never recommend an illegal/lethal command in any other world.
    bool step(int command, BaramosResult *report = nullptr) {
        BattleResult log;
        if (!state.prepare(command, log) || !state.players[0].hp) return false;
        const auto primary = state.row(log);
        if (report) report->rows.push_back(primary);
        std::vector<State> next;
        State prepared = state;
        prepared.outcomes(log, [&](const State &child, int choice) {
            if (!choice) state = child;
            else retain(next, child);
        });
        for (auto &possible : others) {
            if (!possible.prepare(command, log) || !possible.players[0].hp) return false;
            const auto row = possible.row(log);
            if (!sameObservation(primary, row)) {
                if (report && (!report->publishedLength || report->publishedLength == length + 1)) {
                    if (!report->publishedLength) {
                        report->publishedLength = length + 1;
                        report->previews.push_back(primary);
                    }
                    auto &rows = report->previews;
                    if (std::none_of(rows.begin(), rows.end(), [&](const auto &r) { return sameObservation(r, row); }))
                        rows.push_back(row);
                }
                continue; // [2+] will be replanned from the cumulative observation.
            }
            possible.outcomes(log, [&](const State &child, int) { retain(next, child); });
        }
        others = std::move(next);
        actions[length++] = command;
        return true;
    }

    void retain(std::vector<State> &next, const State &child) const {
        if (state.matches(child)) return;
        for (const auto &old : next) if (old.matches(child)) return;
        next.push_back(child);
    }
};

struct Search {
    const Player *initial;
    uint64_t seed;
    const int *prefix;
    const std::vector<History> &roots;
    Clock::time_point deadline;
    BaramosResult best{};

    bool improves(int position, int changes) const {
        return !best.victory || std::tie(position, changes) < std::tie(best.position, best.equipmentChanges);
    }

    void verify(const Node &node) {
        if (!improves(node.state.position, node.state.changes)) return;
        Node checked{{{initial[0], initial[1]}}};
        auto &replay = checked.state;
        BaramosResult report;
        lcg::init(seed, true);
        for (const auto &root : roots) {
            State history{{initial[0], initial[1]}};
            for (int i = 0; i < best.prefixLength; ++i) {
                BattleResult log;
                if (node.actions[i] != prefix[i] || !history.prepare(prefix[i], log)) return;
                history.finish(log, root.choices[i]);
                if (&root == &roots.front()) report.rows.push_back(history.row(log));
            }
            if (!history.matches(root.state)) return;
            if (&root == &roots.front()) replay = history;
            else checked.others.push_back(history);
        }
        checked.length = best.prefixLength;
        for (int i = best.prefixLength; i < node.length; ++i) {
            if (!checked.step(node.actions[i], &report)) return;
            if (i == best.prefixLength) report.nextHp = {replay.players[0].hp, replay.players[1].hp};
        }
        if (replay.players[1].hp != 0 || replay.players[0].hp <= 0 || !replay.matches(node.state) ||
            !improves(replay.position, replay.changes) || Clock::now() >= deadline) return;
        best.publishedLength = report.publishedLength ? report.publishedLength : node.length;
        report.rows.resize(best.publishedLength);
        best.rows = std::move(report.rows);
        best.previews = std::move(report.previews);
        best.actions = node.actions;
        best.nextHp = report.nextHp;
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
                if (!child.step(id)) return;
                if (!s.players[1].hp) search.verify(child);
                else if (child.length < B::MaxTurns && search.improves(s.position + 1, s.changes))
                    layers[s.position % 4].insert(child, priority(s, gearCost));
            });
        }
        layer.clear();
    }
}
} // namespace

int BaramosSearch::Match(const Player initial[2], uint64_t seed, const BaramosInput &input,
                         uint64_t &turnsProcessed) {
    const camera::ScopedRow4Search row4;
    std::vector<History> roots;
    return histories(initial, seed, input.hero, input.heroCount, &input, roots, &turnsProcessed);
}

BaramosResult BaramosSearch::SearchRequest(const Player initial[2], uint64_t seed, const int *prefix,
                                          int length, int budgetMs, const BaramosInput *observed) {
    const camera::ScopedRow4Search row4;
    const auto start = Clock::now();
    if (length < 0 || length > B::MaxTurns || (length && !prefix) || budgetMs <= 0) return {};
    if (observed && (observed->heroCount != length || !length)) return {};
    std::vector<History> roots;
    histories(initial, seed, prefix, length, observed, roots, nullptr);
    if (roots.empty()) return {};
    Search search{initial, seed, prefix, roots, start + std::chrono::milliseconds(std::min(budgetMs, 1500))};
    Node root{roots.front().state};
    for (size_t i = 1; i < roots.size(); ++i) root.others.push_back(roots[i].state);
    if (length) std::copy_n(prefix, length, root.actions.begin());
    root.length = length;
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
        const camera::ScopedRow4Search row4;
        Node sample{{{initial[0], initial[1]}}};
        auto &s = sample.state;
        Path prefix{};
        const int length = 1 + random() % 5;
        lcg::init(seed, true);
        int n = 0;
        while (n < length) {
            std::vector<int> legal;
            for (int id = B::ATTACK_ALLY; id <= B::FUBAAHA; ++id)
                if (B::legal(s.players[0], id)) legal.push_back(id);
            prefix[n++] = legal[random() % legal.size()];
            if (!sample.step(prefix[n-1])) break;
        }
        const auto r = SearchRequest(initial, seed, prefix.data(), n);
        std::cout << seed << " prefix=" << n << " hp=" << s.players[0].hp << " verified=" << r.replayVerified
                  << " suffix=" << (r.victory ? r.length - n : 0) << " position=" << r.position
                  << " changes=" << r.equipmentChanges << " ms=" << r.elapsedMs << '\n';
    }
}
#endif
