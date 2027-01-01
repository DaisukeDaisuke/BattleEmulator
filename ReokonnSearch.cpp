#include "ReokonnSearch.h"
#include "lcg.h"
#include <algorithm>
#include <bit>
#include <chrono>
#include <tuple>
#include <vector>

namespace {
using Clock = std::chrono::steady_clock;
using B = BattleEmulator;
#if !defined(reo_lv6) && !defined(reo_lv7)
constexpr uint32_t NoPath = UINT32_MAX;
constexpr int BareDefence = B::DEFENCE | B::ACTION_BARE_HANDS;
constexpr int Actions[] = {
    B::ATTACK_ALLY, B::DRAGON_SLASH, B::DEFENCE, B::FLEE_ALLY,
    B::MEDICINAL_HERBS, B::HEAL, B::CRACK_ALLY, BareDefence
};
#endif

auto fields(const Player &p) {
    return std::tie(p.hp, p.maxHp, p.atk, p.defaultATK, p.def, p.defaultDEF,
        p.speed, p.defaultSpeed, p.HealPower, p.mp, p.maxMp, p.specialCharge,
        p.dirtySpecialCharge, p.specialChargeTurn, p.paralysis,
        p.SpecialMedicineCount, p.defence, p.sleeping, p.sleepingTurn,
        p.BuffLevel, p.BuffTurns, p.TensionLevel, p.rage, p.MagicWaterCount,
        p.speedLevel, p.PoisonTurn, p.PoisonEnable, p.SpecialAntidoteCount,
        p.acrobaticStar, p.acrobaticStarTurn, p.medicinal_herbs_count);
}

#if !defined(reo_lv6) && !defined(reo_lv7)
// At 57 ATK vs 50 DEF, non-critical physical hits are 14..18,
// critical slashes are >= 21. Crack does at most 17 without a critical.
int criticals(const BattleResult &log) {
    int hits = 0;
    for (int i = 0; i < log.position; ++i) {
        if (log.isEnemy[i]) continue;
        const int id = log.actions[i] & B::ACTION_ID_MASK;
        if (id == B::ATTACK_ALLY || id == B::DRAGON_SLASH) hits += log.damages[i] > 18;
        if (id == B::CRACK_ALLY) hits += log.damages[i] > 17;
    }
    return hits;
}

// Only spells have two selectable slots here. The single skill, equipment
// changes, items and other commands leave the remembered spell slot alone.
int cursorMoves(const int32_t *actions, int length) {
    int last = B::HEAL, moves = 0;
    for (int i = 0; i < length; ++i) {
        const int a = actions[i] & B::ACTION_ID_MASK;
        if (a != B::HEAL && a != B::CRACK_ALLY) continue;
        moves += last != a;
        last = a;
    }
    return moves;
}

struct Link { uint32_t parent; int action; };
struct Node {
    ReokonnState state;
    uint32_t path = NoPath;
    int hits = 0;
};

struct Context {
    const Player *initial;
    uint64_t seed;
    int maxTurns;
    Clock::time_point start, deadline;
    ReokonnResult result{};
    BattleResult transitionLog{}, verificationLog{};
    int prefixHits = 0;
    int bestPosition = INT32_MAX;

    double elapsed() const {
        return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
    }
    bool expired() const { return Clock::now() >= deadline; }
    void step(Node &n, int action) {
        auto &s = n.state;
        const int32_t one[2] = {action, -1};
        const int atk = s.players[0].defaultATK;
        transitionLog.clear();
        B::Main(&s.rngPosition, 1, one, s.players, &transitionLog,
            seed, nullptr, nullptr, -1, &s.nowState, true);
        s.resultPosition += transitionLog.position;
        s.equipmentChanges += atk != s.players[0].defaultATK;
        n.hits += criticals(transitionLog);
        ++result.expanded;
    }
    void consider(const Node &n, int action, int length, const std::vector<Link> &links) {
        const auto best = std::tuple{bestPosition, result.finalState.equipmentChanges,
                                     -result.criticalHits, result.cursorMoves};
        const auto rank = [&](int moves) {
            return std::tuple{n.state.resultPosition, n.state.equipmentChanges, -n.hits, moves};
        };
        if (rank(0) >= best) return;
        auto actions = result.actions;
        int i = length;
        actions[--i] = action;
        for (auto p = n.path; p != NoPath; p = links[p].parent) actions[--i] = links[p].action;
        if (i != result.prefixLength) return;
        std::fill(actions.begin() + length, actions.end(), -1);
        const int moves = cursorMoves(actions.data(), length);
        if (rank(moves) >= best || expired()) return;
        ReokonnState exact;
        if (!ReokonnSearch::Replay(initial, seed, actions.data(), length, exact, verificationLog)
            || !ReokonnSearch::SameState(exact, n.state) || exact.players[1].hp != 0
            || exact.players[0].hp <= 0 || verificationLog.turn + 1 != length
            || criticals(verificationLog) != n.hits) {
            ++result.rejectedReplay;
            return;
        }
        if (expired()) return;
        const double when = elapsed();
        if (!result.victory) result.firstVictoryMs = when;
        bestPosition = verificationLog.position;
        result.victory = result.replayVerified = true;
        result.actions = actions;
        result.length = length;
        result.finalState = exact;
        result.replay = verificationLog;
        result.criticalHits = n.hits;
        result.cursorMoves = moves;
        result.bestVictoryMs = when;
        ++result.updates;
    }
};

// Enemy rotation is fixed within a layer. Camera history and crossing an
// enemy HP threshold can both change the next RNG offset. Keep exact enemy
// HP in the key, but approximate the tradeoff between HP and healing stock.
struct Entry {
    uint32_t key, parent;
    int action, score, survival;
};

enum class Lane { Preview, Damage, Stock, Physical, Equipment };

void frontier(Context &ctx, size_t width, Lane lane) {
    if (ctx.expired()) return;
    const bool equipment = lane == Lane::Equipment;
    const bool preview = lane == Lane::Preview;
    std::vector<Node> current{{ctx.result.root, NoPath, ctx.prefixHits}}, next;
    std::vector<Link> links;
    std::vector<Entry> candidates;
    // At most eight proposals per survivor; keep the table <= half full.
    std::vector<uint32_t> slots(std::bit_ceil(width * std::size(Actions) * 2));
    next.reserve(width); current.reserve(width);
    links.reserve(width * (ctx.maxTurns - ctx.result.prefixLength));
    candidates.reserve(width * std::size(Actions));
    // Only open the equipment lane for a substantial saving over the
    // verified no-swap solution, or when that lane could not win at all.
    const int target = equipment && ctx.result.victory ? ctx.bestPosition - 3 : INT32_MAX;
    for (int turn = ctx.result.prefixLength + 1; turn <= ctx.maxTurns && !current.empty(); ++turn) {
        if (ctx.expired()) return;
        std::fill(slots.begin(), slots.end(), NoPath);
        candidates.clear();
        for (uint32_t id = 0; id < current.size(); ++id) {
            if ((id & 63) == 0 && ctx.expired()) return;
            const Node &parent = current[id];
            const auto &hero = parent.state.players[0];
            const bool bare = hero.defaultATK == B::BareHandsATK;
            if (parent.state.resultPosition >= std::min(target, ctx.bestPosition)) continue;
            for (int action : Actions) {
                if (lane == Lane::Physical && action == B::CRACK_ALLY) continue;
                // Defence rolls against our own DEF. With 28 instead of 57
                // ATK it can consume one fewer draw. Keep the current weapon
                // for neutral commands and always re-equip before attacking.
                if (action == BareDefence && (!equipment ||
                    (!bare && parent.state.equipmentChanges >= ctx.result.root.equipmentChanges + 4))) continue;
                if (bare && (action == B::HEAL || action == B::MEDICINAL_HERBS || action == B::FLEE_ALLY))
                    action |= B::ACTION_BARE_HANDS;
                if (!ReokonnSearch::Legal(hero, action) || !ReokonnSearch::Safe(hero, action)) continue;
                Node n = parent;
                ctx.step(n, action);
                const auto &s = n.state;
                const auto &p = s.players[0];
                const int limit = std::min(target, ctx.bestPosition);
                if (p.hp <= 0 || s.resultPosition > limit) continue;
                const int enemy = s.players[1].hp;
                if (enemy == 0) {
                    ctx.consider(n, action, turn, links);
                    continue;
                }
                // 59 is the largest hit at 57 ATK. Only the finishing turn
                // can omit the enemy event (a first-strike kill).
                if (limit != INT32_MAX && enemy > 59 * ((limit - s.resultPosition + 1) / 2)) continue;
                const int resources = std::min(4, p.mp / 2) + std::min(3, p.medicinal_herbs_count);
                const int survival = p.hp * 10 + resources * 8 + n.hits * (lane == Lane::Physical ? 100 : 3)
                    - s.equipmentChanges * 25;
                int score = -enemy * 100 + p.hp * 24 + resources * 10 + n.hits * 10;
                if (preview) {
                    Node attack = n;
                    ctx.step(attack, B::ATTACK_ALLY);
                    const int danger = std::max(0, 24 - p.hp);
                    score = -enemy * 100 + p.hp * 8 + p.mp * 5 + p.medicinal_herbs_count * 6
                        - danger * danger + (enemy - attack.state.players[1].hp) * 75;
                }
                const int camera = int((s.nowState >> 8) & 15);
                uint32_t key = ((s.rngPosition * 16 + camera) * (setting::ENEMY_MAX_HP + 1) + enemy);
                if (preview || lane == Lane::Stock)
                    key = (key * (setting::Ally_MAX_MP + 1) + p.mp) * (setting::herbcount + 1) + p.medicinal_herbs_count;
                if (equipment) key = key * 2 + (p.defaultATK == B::BareHandsATK);
                size_t slot = ((key * 2654435761u) ^ (key >> 8)) & (slots.size() - 1);
                while (slots[slot] != NoPath && candidates[slots[slot]].key != key)
                    slot = (slot + 1) & (slots.size() - 1);
                Entry e{key, id, action, score, survival};
                if (slots[slot] == NoPath) {
                    slots[slot] = uint32_t(candidates.size());
                    candidates.push_back(e);
                } else {
                    ++ctx.result.duplicates;
                    auto &old = candidates[slots[slot]];
                    if (e.survival > old.survival) old = e;
                }
            }
        }
        if (candidates.size() > width) {
            std::nth_element(candidates.begin(), candidates.begin() + width, candidates.end(),
                [](const Entry &a, const Entry &b){ return a.score > b.score; });
            candidates.resize(width);
        }
        // Store only a predecessor and action for discarded proposals. The
        // survivors are advanced by Main again, never by a projected state.
        next.clear();
        for (const auto &e : candidates) {
            if ((ctx.result.expanded & 511) == 0 && ctx.expired()) return;
            Node n = current[e.parent];
            ctx.step(n, e.action);
            links.push_back({n.path, e.action});
            n.path = uint32_t(links.size() - 1);
            next.push_back(n);
        }
        current.swap(next);
    }
    ctx.result.completedWidth = int(width);
}

// Recover ties lost when merging states. Reopen a short window of the
// verified suffix, then play the rest unchanged. No cursor data in the beam.
void polish(Context &ctx) {
    if (!ctx.result.victory || ctx.expired()) return;
    Node anchor{ctx.result.root, NoPath, ctx.prefixHits};
    std::vector<Link> links;
    links.reserve(ctx.result.length);
    for (int start = ctx.result.prefixLength; start < ctx.result.length && !ctx.expired(); ++start) {
        const auto original = ctx.result.actions;
        const int end = ctx.result.length;
        bool stop = false;
        auto visit = [&](auto &self, const Node &parent, int turn) -> void {
            if ((ctx.result.expanded & 511) == 0 && ctx.expired()) {
                stop = true;
                return;
            }
            const bool fixed = turn >= start + 5;
            for (int a : Actions) {
                if (a == BareDefence) continue;
                const int action = fixed ? original[turn] : a | (original[turn] & B::ACTION_BARE_HANDS);
                if (turn == start && action == original[turn]) continue;
                const auto &p = parent.state.players[0];
                if (ReokonnSearch::Legal(p, action) && ReokonnSearch::Safe(p, action)) {
                    Node n = parent;
                    ctx.step(n, action);
                    const auto &s = n.state;
                    if (s.players[0].hp > 0 && s.equipmentChanges <= ctx.result.finalState.equipmentChanges) {
                        if (s.players[1].hp == 0) ctx.consider(n, action, turn + 1, links);
                        else if (turn + 1 < end && s.players[1].hp <= 59 * (end - turn - 1)) {
                            links.push_back({n.path, action});
                            n.path = uint32_t(links.size() - 1);
                            self(self, n, turn + 1);
                            links.pop_back();
                        }
                    }
                }
                if (stop || fixed) break;
            }
        };
        visit(visit, anchor, start);
        const int action = ctx.result.actions[start];
        ctx.step(anchor, action);
        links.push_back({anchor.path, action});
        anchor.path = uint32_t(links.size() - 1);
    }
}
#endif
} // namespace

bool ReokonnSearch::SamePlayer(const Player &a, const Player &b) { return fields(a) == fields(b); }
bool ReokonnSearch::SameState(const ReokonnState &a, const ReokonnState &b) {
    return a.rngPosition == b.rngPosition && a.nowState == b.nowState &&
        a.resultPosition == b.resultPosition && a.equipmentChanges == b.equipmentChanges &&
        SamePlayer(a.players[0], b.players[0]) && SamePlayer(a.players[1], b.players[1]);
}
bool ReokonnSearch::Legal(const Player &p, int a) {
    if (a & B::ACTION_BARE_HANDS) {
        if (p.sleeping || p.paralysis) return false;
        a ^= B::ACTION_BARE_HANDS;
        if (a != B::DEFENCE && a != B::FLEE_ALLY && a != B::HEAL && a != B::MEDICINAL_HERBS) return false;
    }
#if defined(reo_lv6) || defined(reo_lv7)
    if (a == B::CRACK_ALLY || (a == B::DRAGON_SLASH && !AllowDragonSlash)) return false;
#endif
    switch (a) {
        case BattleEmulator::ATTACK_ALLY:
        case BattleEmulator::DRAGON_SLASH:
        case BattleEmulator::DEFENCE:
        case BattleEmulator::FLEE_ALLY: return true;
        case BattleEmulator::MEDICINAL_HERBS: return p.medicinal_herbs_count >= 1;
        case BattleEmulator::HEAL: return p.mp >= 2;
        case BattleEmulator::CRACK_ALLY: return p.mp >= 3;
        default: return false;
    }
}
bool ReokonnSearch::Safe(const Player &p, int a) {
    return (a & B::ACTION_ID_MASK) != B::FLEE_ALLY || (!p.sleeping && !p.paralysis);
}
bool ReokonnSearch::Replay(const Player initial[2], uint64_t seed,
        const int32_t actions[350], int length, ReokonnState &state, BattleResult &log) {
    if (!initial || !actions || !seed || length < 0 || length >= 350) return false;
    // This encounter has no way to replenish MP or herbs. Check the
    // command set before execution and actual consumption after replay.
    int herbs = initial[0].medicinal_herbs_count;
    for (int i = 0; i < length; ++i) {
        if (!Legal(initial[0], actions[i]) || !Safe(initial[0], actions[i])) return false;
        // The item must be selectable even when the enemy would act first and KO us.
        if ((actions[i] & B::ACTION_ID_MASK) == B::MEDICINAL_HERBS && --herbs < 0) return false;
    }
    state = ReokonnState{}; state.players[0] = initial[0]; state.players[1] = initial[1];
    log.clear(); lcg::init(seed, true);
    if (length && initial[0].hp > 0 && initial[1].hp > 0)
        BattleEmulator::Main(&state.rngPosition, length, actions, state.players,
            &log, seed, nullptr, nullptr, -1, &state.nowState);
    state.resultPosition = log.position;
    for (int i = 0; i < log.position; ++i)
        state.equipmentChanges += (log.actions[i] & B::ACTION_EQUIPMENT_CHANGED) != 0;
    return state.players[0].mp >= 0 && state.players[0].medicinal_herbs_count >= 0;
}
#if !defined(reo_lv6) && !defined(reo_lv7)
const char *ReokonnSearch::VariantName(int) { return "rng-frontier"; }
int ReokonnSearch::VariantCount() { return 1; }
ReokonnResult ReokonnSearch::Run(const Player initial[2], uint64_t seed,
        const int32_t prefix[350], int prefixLength, int budgetMs, int, int maxTotalTurns) {
    const auto start = Clock::now();
    const auto budget = std::chrono::microseconds(int64_t(std::max(0, budgetMs)) * 1000);
    const auto reserve = budget / 50;
    const int horizon = std::min(99, maxTotalTurns < 0 ? prefixLength + 40 : maxTotalTurns);
    Context ctx{initial, seed, horizon, start, start + budget - reserve};
    ctx.result.actions.fill(-1);
    if (!initial || !prefix || prefixLength < 0 || prefixLength >= 350 || !seed) return ctx.result;
    ctx.result.prefixLength = ctx.result.length = prefixLength;
    std::copy_n(prefix, prefixLength, ctx.result.actions.begin());
    if (!Replay(initial, seed, ctx.result.actions.data(), prefixLength, ctx.result.root, ctx.result.replay))
        return ctx.result;
    ctx.result.inputValid = true;
    ctx.result.finalState = ctx.result.root;
    ctx.prefixHits = criticals(ctx.result.replay);
    if (ctx.result.root.players[1].hp == 0 && ctx.result.root.players[0].hp > 0 &&
        (!prefixLength || ctx.result.replay.turn + 1 == prefixLength)) {
        ctx.result.victory = ctx.result.replayVerified = true;
        ctx.result.criticalHits = ctx.prefixHits;
        ctx.result.cursorMoves = cursorMoves(prefix, prefixLength);
        ctx.result.firstVictoryMs = ctx.result.bestVictoryMs = 0;
    } else if (ctx.result.root.players[0].hp > 0 && ctx.result.root.players[1].hp > 0 &&
               prefixLength < horizon && budgetMs > 0) {
        frontier(ctx, 512, Lane::Preview);
        frontier(ctx, 32768, Lane::Damage);
        frontier(ctx, 32768, Lane::Stock);
        frontier(ctx, 8192, Lane::Preview);
        // Revisit ties with physical offence and a single healing spell.
        // No spell-cursor states are added to the transposition table.
        frontier(ctx, 16384, Lane::Physical);
        frontier(ctx, 65536, Lane::Equipment);
        polish(ctx);
    }
    ctx.result.elapsedMs = ctx.elapsed();
    return ctx.result;
}
#endif
