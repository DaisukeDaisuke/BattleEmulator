#include "BaramosSearch.h"
#include "lcg.h"
#include <algorithm>
#include <chrono>
#include <numeric>
#include <vector>

namespace {
using B = BattleEmulator;
using Clock = std::chrono::steady_clock;
constexpr std::array commands = {
    B::THUNDER_THRUST, B::PSYCHE_UP_ALLY, B::MULTITHRUST, B::MAGIC_MIRROR,
    B::MORE_HEAL, B::GOSPEL_SONG, B::DOUBLE_UP, B::BUFF, B::MIDHEAL,
    B::DEFENDING_CHAMPION, B::DEFENCE, B::ATTACK_ALLY, B::MERCURIAL_THRUST,
    B::HEAL, B::FULLHEAL, B::INSULATE, B::FUBAAHA
};

struct Node {
    Player players[2];
    int position = 1;
    uint64_t cameraState = 0;
    std::array<int, B::MaxTurns> path{};
    int score = 0;

    bool step(int turn, int id) {
        if (!players[0].hp || !players[1].hp || !B::legal(players[0], id)) return false;
        path[turn] = id;
        auto log = B::resolve(players, &position, id);
        if (!players[0].hp) return false;
        if (players[1].hp) B::finish(players, &position, &cameraState, log);
        return true;
    }
};

// Search preferences must never reject a legal user-supplied prefix.
bool useful(const Player &p, int id) {
    switch (id) {
        case B::HEAL: case B::MIDHEAL: case B::MORE_HEAL: case B::GOSPEL_SONG:
            return p.hp < p.maxHp;
        case B::FULLHEAL: return p.hp < 120;
        case B::DOUBLE_UP: return p.AtkBuffLevel < 2;
        case B::BUFF: return p.BuffLevel < 2;
        case B::MAGIC_MIRROR: return !p.hasMagicMirror || p.MagicMirrorTurn < 2;
        case B::INSULATE: case B::FUBAAHA: return p.InsulateLevel < 2;
        case B::PSYCHE_UP_ALLY: return p.TensionLevel < 4;
        default: return true;
    }
}

int rank(const Node &node) {
    const auto &p = node.players[0];
    // With a spear, a stored tension stage is valuable only if the hero can
    // still spend it. Avoid sacrificing every surviving path for immediate HP loss.
    constexpr int tensionValue[] = {0, 165, 440, 860, 1410};
    const int reserve = p.mp >= 8 ? tensionValue[p.TensionLevel] : 0;
    return -node.players[1].hp + reserve + p.hp + 2*p.mp + 140*p.hasMagicMirror
           + 45*p.BuffLevel + 60*p.specialCharge;
}

bool verify(BaramosResult &result, const Player *initial, uint64_t seed) {
    Node replay{{initial[0], initial[1]}};
    lcg::init(seed, true);
    for (int i = 0; i < result.length; ++i) {
        if (!replay.step(i, result.actions[i])) return false;
        if (i == result.prefixLength)
            result.nextHp = {replay.players[0].hp, replay.players[1].hp};
    }
    return replay.players[1].hp == 0 && replay.players[0].hp > 0;
}
} // namespace

BaramosResult BaramosSearch::Run(const Player initial[2], uint64_t seed, const int *prefix,
                                 int length, int budgetMs) {
    BaramosResult result;
    if (length < 0 || length >= B::MaxTurns || budgetMs <= 0) return result;
    const auto start = Clock::now();
    const auto deadline = start + std::chrono::milliseconds(budgetMs);
    Node root{{initial[0], initial[1]}};
    lcg::init(seed, true);
    for (int i = 0; i < length; ++i)
        if (!root.step(i, prefix[i])) return result;
    result.inputValid = true;
    result.prefixLength = length;

    // Rank indices, not the camera snapshots. Keep only the best few paths
    // for each RNG position so a single very similar family cannot fill a layer.
    for (int width : {32, 128, 512}) {
        std::vector<Node> layer{root}, next;
        std::vector<int> order;
        next.reserve(width * commands.size());
        for (int turn = length; turn < B::MaxTurns && !layer.empty(); ++turn) {
            next.clear();
            for (const auto &node : layer) {
                if (Clock::now() >= deadline) break;
                for (int id : commands) {
                    if (!useful(node.players[0], id) || !B::legal(node.players[0], id)) continue;
                    Node &child = next.emplace_back(node);
                    if (!child.step(turn, id)) {
                        next.pop_back();
                        continue;
                    }
                    if (!child.players[1].hp) {
                        result.actions = child.path;
                        result.length = turn + 1;
                        result.victory = result.replayVerified = verify(result, initial, seed);
                        break;
                    }
                    child.score = rank(child);
                }
                if (result.victory) break;
            }
            if (result.victory || Clock::now() >= deadline) break;
            order.resize(next.size());
            std::iota(order.begin(), order.end(), 0);
            std::sort(order.begin(), order.end(), [&](int i, int j) { return next[i].score > next[j].score; });
            layer.clear();
            std::array<unsigned char, 8192> atPosition{};
            for (int i : order) {
                auto &node = next[i];
                auto &count = atPosition[node.position % atPosition.size()];
                if (count >= 3) continue;
                ++count;
                layer.push_back(node);
                if (int(layer.size()) == width) break;
            }
        }
        if (result.victory || Clock::now() >= deadline) break;
    }
    result.elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start).count();
    return result;
}
