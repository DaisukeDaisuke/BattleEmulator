#include "Search.h"
#include "DamageSources.h"
#include "lcg.h"
#include <algorithm>
#include <chrono>
#include <exception>
#include <iostream>
#include <stdexcept>
#include <thread>
#include <unordered_map>

namespace gaikotu {
bool Input::matches(const BE::Turn& t, BE::State& s) const {
    if ((enemy >= 0 && enemy != t.enemy.action) || (taken >= 0 && taken != t.enemy.damage)
        || (dealt >= 0 && dealt != t.player.damage) || (first >= 0 && first != t.playerFirst)
        || (recovery >= 0 && !t.player.matchesRecovery(recovery))
        || (unplayed && t.player.action != BE::NONE)) return false;
    for (int i = 0; i < 2 && s.observedDamage < int(damageLog.size()); ++i) {
        const bool foe = (i == 0) != t.playerFirst;
        const auto& e = foe ? t.enemy : t.player;
        if (logRecovery && (e.action == BE::HEAL || e.action == BE::HERB)) {
            const int observed = damageLog[s.observedDamage++];
            if ((observed >> 16) != e.action ||
                ((observed & 0xffff) != unknownRecovery && !e.matchesRecovery(observed & 0xffff))) return false;
        } else if (e.action == BE::ATTACK_ENEMY || e.action == BE::HELM_SPLITTER ||
            e.action == BE::ATTACK_ALLY || e.action == BE::DRAGON_SLASH) {
            if (!damage_source::matches(damageLog[s.observedDamage++],e.damage,e.action,foe)) return false;
        }
    }
    return !lastObserved || s.observedDamage == int(damageLog.size());
}

void BattleResult::record(const BE::State& before, const BE::Turn& turn, const BE::State& after) {
    position += (turn.player.action != BE::NONE) + (turn.enemy.action != BE::NONE);
    equipmentChanges += before.off != after.off;
}

namespace {
using Nodes = std::vector<Node>;

bool sameNode(const Node& a, const Node& b) {
    return a.battle == b.battle && a.camera.flags == b.camera.flags && a.camera.runtime == b.camera.runtime;
}
// All HP in a band share the same RNG cursor and camera. A hit can split
// it at death, 1/4 or 1/2. Never scan once per HP or count a seed twice.
template<class Visit>
bool prepareBands(BE::State before, const Input& in, bool trace, Visit visit) {
    if (!before.selectable(in.command,in.off)) return false;
    for (;;) {
        auto after = before;
        const auto t = BE::prepare(after,in.command,trace,in.off);
        if (in.matches(t,after) && visit(after,t)) return true;
        if (after.minMaxHp == before.minMaxHp) return false;
        before.enemyHp -= before.maxEnemyHp - after.minMaxHp + 1;
        before.maxEnemyHp = after.minMaxHp - 1;
    }
}

template<class Visit>
bool cameras(const Node& parent, const BE::State& s, const BE::Turn& t, const Input& in,
             Result* stats, bool trace, Visit visit) {
    uint32_t covered = 0;
    for (int id = 0; id < 2 * parent.camera.runtime.presentationActorCount; ++id) {
        if ((in.choice >= 0 && id != in.choice) || (covered & (1u << id))) continue;
        Node child{s,parent.camera};
        BE::present(child.battle,child.camera,t,trace,id);
        if (stats) ++stats->cameraReplays;
        const bool used = camera::UsedBranchChoice();
        covered |= camera::EquivalentBranchChoices();
        if (visit(child)) return true;
        if (!used) break;
    }
    return false;
}

// A path fixes the parent geometry, command, equipment and camera policy. Only
// the actions actually executed, order, cleanup and branch can vary at this step.
// Never reuse the first seed's cursor or camera counter for a different seed.
struct CameraEdge {
    BE::Action player, enemy;
    bool first, cleanup;
    int choice;
    camera::DrawPlan draws{};
    BE::CameraState after;
    uint32_t covered;
    std::vector<CameraEdge> next;
};
struct Scan {
    uint64_t turns = 0;
    std::vector<CameraEdge> root;
    int room = 128; // bound retained geometry even for unconstrained native scans

    bool match(const BE::State& before, const BE::CameraState& parent, uint64_t flags,
               std::span<const Input> observations, std::vector<CameraEdge>& edges);
};

bool Scan::match(const BE::State& before, const BE::CameraState& parent, uint64_t flags,
                 std::span<const Input> observations, std::vector<CameraEdge>& edges) {
    const auto& in = observations.front();
    ++turns;
    if (in.command == BE::NONE) {
        // A final enemy announcement can precede the hero's command in OCR.
        // Defence is the only command that can change this incoming hit.
        for (const auto a : {BE::ATTACK_ALLY,BE::DEFENCE}) {
            auto s = before;
            if (!s.selectable(a)) continue;
            const auto t = BE::prepare(s,a);
            if (!t.playerFirst && in.matches(t,s)) return true;
        }
        return false;
    }
    return prepareBands(before,in,false,[&](const auto& s, const auto& t) {
        if ((t.player.action == BE::NONE) != in.unplayed) return false;
        // No camera state is needed for a rejected or final observation.
        if (observations.size() == 1) return true;
        if (s.finished()) return false;
        uint32_t covered = 0;
        for (int id = 0; id < 2 * parent.runtime.presentationActorCount; ++id) {
            if ((in.choice >= 0 && id != in.choice) || (covered & (1u << id))) continue;
            auto child = s;
            auto counter = flags;
            auto it = std::find_if(edges.begin(),edges.end(),[&](const CameraEdge& e) {
                return e.choice == id && e.player == t.player.action && e.enemy == t.enemy.action &&
                       e.first == t.playerFirst && e.cleanup == t.player.defenceRecovered;
            });
            const bool temporary = it == edges.end() && !room;
            if (it == edges.end()) {
                if (!temporary) --room;
                auto& e = edges.emplace_back();
                e.player = t.player.action; e.enemy = t.enemy.action;
                e.first = t.playerFirst; e.cleanup = t.player.defenceRecovered; e.choice = id;
                e.after = parent;
                e.after.flags = flags;
                BE::present(child,e.after,t,false,id,&e.draws);
                e.covered = camera::UsedBranchChoice() ? camera::EquivalentBranchChoices() : ~0u;
                counter = e.after.flags;
                it = edges.end()-1;
            } else it->draws.replay(child.position,counter);
            covered |= it->covered;
            const bool hit = match(child,it->after,counter,observations.subspan(1),it->next);
            if (temporary) edges.pop_back();
            if (hit) return true;
        }
        return false;
    });
}

std::vector<Outcome> step(std::span<const Node> nodes, const Input& in, Result* stats, bool trace) {
    std::vector<Outcome> groups;
    for (const auto& node : nodes) {
        prepareBands(node.battle,in,trace,[&](const auto& s, const auto& t) {
            auto it = std::find_if(groups.begin(),groups.end(),[&](const Outcome& g) {
                return g.turn == t && g.after.hp == s.hp && g.after.won() == s.won();
            });
            if (it == groups.end()) {
                groups.push_back({t,s,{}});
                it = groups.end()-1;
            }
            cameras(node,s,t,in,stats,trace,[&](const Node& child) {
                auto same = [&](const Node& old) { return sameNode(child,old); };
                auto& histories = it->histories;
                if (std::none_of(histories.begin(),histories.end(),same)) histories.push_back(child);
                return false;
            });
            return false;
        });
    }
    if (stats && groups.size()>1) ++stats->forks;
    return groups;
}

Nodes flatten(const std::vector<Outcome>& groups) {
    Nodes nodes;
    for (const auto& g : groups) nodes.insert(nodes.end(),g.histories.begin(),g.histories.end());
    return nodes;
}

using Clock = std::chrono::steady_clock;

struct Start {
    Nodes nodes;
    BattleResult cost;
};

Start fixed(const SearchRequest& request, Result* stats, Clock::time_point deadline) {
    lcg::init(request.seed);
    Start start{{request.initial},{}};
    for (const auto& in : request.prefix) {
        if (Clock::now() >= deadline) return {};
        auto groups = step(start.nodes,in,stats,false);
        std::erase_if(groups,[&](const auto& g){ return (g.turn.player.action == BE::NONE) != in.unplayed; });
        if (groups.empty()) return {};
        // A continued turn has both actions (only the hero on the opener).
        // A terminal first strike can be one event shorter.
        BattleResult worst;
        for (const auto& g : groups) {
            auto cost = start.cost;
            cost.record(start.nodes.front().battle,g.turn,g.after);
            worst = std::max(worst,cost);
        }
        start.cost = worst;
        start.nodes = flatten(groups);
    }
    return start;
}

// OR over legal commands, AND over distinct observations. Keep the complete
// policy until replay, even though dumpTable stops at the first visible fork.
struct Plan {
    Input move{BE::NONE};
    std::vector<Outcome> groups;
    std::vector<Plan> children;
};

bool legal(const Nodes& nodes, const Input& move) {
    return std::all_of(nodes.begin(),nodes.end(),[&](const Node& n) {
        return n.battle.selectable(move.command,move.off);
    });
}

struct Replay {
    Path actions, worstPath;
    BattleResult worst;
    Clock::time_point deadline;
};

bool verify(const Nodes& nodes, const Plan& plan, BattleResult cost, Replay& replay) {
    if (Clock::now() >= replay.deadline || !legal(nodes,plan.move)) return false;
    replay.actions.push_back(plan.move);
    auto groups = step(nodes,plan.move,nullptr,false);
    if (groups.empty() || groups.size() != plan.groups.size()) return false;
    for (size_t i = 0; i < groups.size(); ++i) {
        const auto& g = groups[i];
        const auto& expected = plan.groups[i];
        if (g.turn != expected.turn || g.after != expected.after ||
            !std::ranges::equal(g.histories,expected.histories,sameNode)) return false;
        auto next = cost;
        next.record(nodes.front().battle,g.turn,g.after);
        if (g.after.won()) {
            if (plan.children[i].move.command != BE::NONE) return false;
            if (next > replay.worst) {
                replay.worst = next;
                replay.worstPath = replay.actions;
            }
        } else if (!verify(g.histories,plan.children[i],next,replay)) return false;
    }
    replay.actions.pop_back();
    return true;
}

struct Planner {
    Result& result;
    uint64_t budget;
    Clock::time_point deadline;
    bool quick;
    struct Failure { Nodes nodes; BattleResult allowance; };
    std::unordered_multimap<uint64_t,Failure> failed;

    // Only failures under a fully explored lexicographic allowance are reusable.
    // The key selects a bucket; compare every battle and camera field on a hit.
    bool solve(const Nodes& nodes, BattleResult left, Plan& plan) {
        const auto& s = nodes.front().battle;
        const uint64_t key = (uint64_t(s.position) << 32) ^ (s.enemyHp << 16) ^ (s.hp << 8)
                           ^ (s.mp << 4) ^ s.herbs ^ nodes.front().camera.flags;
        // Only a lethal first strike can suppress the enemy after the opener.
        // Lv6 agility is below even the skeleton's minimum initiative roll.
        const int last = s.level == 6 ? 2 : 1;
        const int full = s.preemptive ? 1 : 2;
        const bool cache = !quick && left.position >= full + last;
        if (cache) {
            auto [it,end] = failed.equal_range(key);
            for (; it != end; ++it) {
                if (it->second.allowance >= left && std::ranges::equal(nodes,it->second.nodes,sameNode)) return false;
            }
        }
        const Input moves[] = {{BE::ATTACK_ALLY}, {BE::DRAGON_SLASH}, {BE::HERB,s.off},
            {BE::HEAL,s.off}, {BE::DEFENCE,s.off}, {BE::ATTACK_ALLY,true}, {BE::DEFENCE,!s.off},
            {BE::HERB,!s.off}, {BE::HEAL,!s.off}};
        bool mustDefend = false;
        for (const auto& move : moves) {
            const bool attack = move.command == BE::ATTACK_ALLY || move.command == BE::DRAGON_SLASH;
            if (quick && (attack ? move.off : move.off != s.off)) continue;
            if (mustDefend && move.command != BE::DEFENCE) continue;
            const int change = move.off != s.off;
            const bool finish = left < BattleResult{full + last,change};
            // Normal sword uses the same damage roll as Slash, has a superset
            // of its crit rolls and a stronger crit. Bare can save a switch.
            if (finish && (move.command != BE::ATTACK_ALLY || (move.off && !s.off))) continue;
            if (left < BattleResult{s.preemptive ? 1 : last,change} || !legal(nodes,move)) continue;
            if (result.transitions >= budget || (!(result.transitions % 128) && Clock::now() >= deadline)) {
                result.limited = true;
                return false;
            }
            ++result.transitions;
            // Probe the upper HP endpoint before paying for camera branches.
            // Successful probes still go through the full step and fresh replay.
            if (finish && !std::all_of(nodes.begin(),nodes.end(),[&](const Node& node) {
                auto after = node.battle;
                auto t = BE::prepare(after,move.command,false,move.off);
                BattleResult cost;
                cost.record(node.battle,t,after);
                return after.won() && cost <= left;
            })) continue;
            auto groups = step(nodes,move,&result,false);
            if (groups.empty()) continue;
            if (std::any_of(groups.begin(),groups.end(),[](const auto& g){ return !g.after.hp; })) {
                // Before the hero can act, only defending changes incoming damage.
                if (std::any_of(groups.begin(),groups.end(),[](const auto& g){ return g.turn.player.action == BE::NONE; })) {
                    if (move.command == BE::DEFENCE) break;
                    mustDefend = true;
                }
                continue;
            }
            std::vector<Plan> children(groups.size());
            bool ok = true;
            for (size_t i = 0; i < groups.size(); ++i) {
                const auto& g = groups[i];
                BattleResult cost;
                cost.record(s,g.turn,g.after);
                BattleResult remaining{left.position-cost.position,left.equipmentChanges-cost.equipmentChanges};
                if (cost > left || (!g.after.won() && !solve(g.histories,remaining,children[i]))) {
                    ok = false;
                    break;
                }
            }
            if (result.limited) return false;
            if (ok) {
                plan = {move,std::move(groups),std::move(children)};
                return true;
            }
        }
        if (cache && failed.size() < 8192 && nodes.size() <= 4) failed.emplace(key,Failure{nodes,left});
        return false;
    }
};
}

std::vector<Outcome> outcomes(std::span<const Node> nodes, Input in) {
    camera::ScopedRow4Search policy;
    return step(nodes,in,nullptr,false);
}

Matches bruteForce(const Node& initial, uint64_t start, uint64_t end,
                   std::span<const Input> observations, int threads) {
    if (start >= end || observations.empty() || threads < 1 || threads > 64)
        throw std::invalid_argument("invalid range, observation list or thread count");
    threads = int(std::min<uint64_t>(threads,end-start));
    std::vector<Matches> local(threads);
    std::vector<std::exception_ptr> errors(threads);
    const uint64_t width = (end - start) / threads;
    auto scan = [&](int i) {
        try {
            camera::ScopedRow4Search policy;
            const auto stop = i+1 == threads ? end : start + width * (i+1);
            auto& found = local[i];
            Scan scan;
            for (auto seed = start + width * i; seed < stop; ++seed) {
                lcg::init(seed);
                if (!scan.match(initial.battle,initial.camera,initial.camera.flags,observations,scan.root)) continue;
                ++found.count;
#ifdef __EMSCRIPTEN__
                // worker.js merges decimal hits across variants, including
                // ambiguous windows; the native preview below is capped.
                std::cout << std::dec << seed << '\n';
#endif
                if (found.seeds.size() < 32) found.seeds.push_back(seed);
            }
            found.turns = scan.turns;
        } catch (...) { errors[i] = std::current_exception(); }
    };
    if (threads == 1) scan(0);
    else {
#ifdef __EMSCRIPTEN__
        throw std::invalid_argument("partition ranges across web workers");
#else
        std::vector<std::jthread> workers;
        for (int i = 0; i < threads; ++i) workers.emplace_back(scan,i);
#endif
    }
    Matches out;
    for (int i = 0; i < threads; ++i) {
        if (errors[i]) std::rethrow_exception(errors[i]);
        out.count += local[i].count;
        out.turns += local[i].turns;
        for (auto seed : local[i].seeds) if (out.seeds.size() < 32) out.seeds.push_back(seed);
    }
    return out;
}

Result shortest(const Node& initial, uint64_t seed, std::span<const Input> prefix,
                int maxExtraTurns, uint64_t budget) {
    return SearchRequest{initial,seed,prefix,maxExtraTurns,budget}.run();
}

Result SearchRequest::run() const {
    const auto begin = Clock::now();
    const auto deadline = begin + std::chrono::milliseconds(1470);
    camera::ScopedRow4Search policy;
    Result result;
    auto start = fixed(*this,&result,deadline);
    if (start.nodes.empty()) {
        result.limited = Clock::now() >= deadline;
        return result;
    }
    result.prefixMatched = true;
    result.path.assign(prefix.begin(),prefix.end());
    auto won = [](const Node& n){ return n.battle.won(); };
    auto live = start.nodes;
    std::erase_if(live,won);
    if (std::any_of(live.begin(),live.end(),[](const Node& n){ return !n.battle.hp; })) return result;

    auto accept = [&](const Plan& plan) {
        auto fresh = fixed(*this,nullptr,deadline);
        if (fresh.cost != start.cost || !std::ranges::equal(fresh.nodes,start.nodes,sameNode)) return false;
        std::erase_if(fresh.nodes,won);
        Replay replay{Path(prefix.begin(),prefix.end()),{},fresh.cost,deadline};
        if (fresh.nodes.empty()) replay.worstPath = replay.actions;
        else if (!verify(fresh.nodes,plan,fresh.cost,replay)) return false;
        if (result.won && replay.worst >= result.exact) return false;
        result.exact = replay.worst;
        result.path = std::move(replay.worstPath);
        result.won = true;
        return true;
    };
    if (live.empty()) {
        accept({});
        return result;
    }

    // First secure a replayable upper bound without exploring optional
    // switches. Never carry restricted failures into the full search.
    const auto& s = live.front().battle;
    Planner quick{result,budget/5,begin+std::chrono::milliseconds(50),true,{}};
    for (int depth = 1; depth <= maxExtraTurns && !result.limited; ++depth) {
        Plan plan;
        if (quick.solve(live,{2*depth - s.preemptive,depth},plan) && accept(plan)) break;
    }
    result.limited = false;
    Planner planner{result,budget,deadline,false,{}};
    // Every non-terminal turn consumes two events except a preemptive opener.
    // If a policy exists, search directly below its exact worst leaf instead
    // of enumerating all the shallower bands again.
    for (int depth = 1; depth <= maxExtraTurns && !result.limited; ++depth) {
        BattleResult limit{2*depth - s.preemptive,depth};
        for (;;) {
            if (result.won) {
                limit = {result.exact.position-start.cost.position,
                         result.exact.equipmentChanges-start.cost.equipmentChanges-1};
            }
            Plan plan;
            if (!planner.solve(live,limit,plan) || !accept(plan)) break;
        }
        if (result.won) break;
    }
    return result;
}

void replay(const Node& initial, uint64_t seed, std::span<const Input> inputs, bool trace) {
    camera::ScopedRow4Search policy;
    lcg::init(seed);
    Nodes nodes{initial};
    int turn = 0;
    for (const auto& in : inputs) {
        ++turn;
        auto groups = step(nodes,in,nullptr,trace);
        if (groups.empty()) throw std::invalid_argument("no matching history at turn " + std::to_string(turn));
        for (const auto& g : groups) for (const auto& node : g.histories) {
            const auto& s = node.battle;
            const auto& t = g.turn;
            std::cout << "T" << turn << (s.off ? " off" : "") << " [" << s.minMaxHp << ".." << s.maxEnemyHp << "]";
            for (const auto& e : {t.playerFirst ? t.player : t.enemy,t.playerFirst ? t.enemy : t.player}) {
                if (e.action == BE::NONE) continue;
                std::cout << ' ' << BE::name(e.action) << ':' << e.damage;
                if (e.critical) std::cout << "!";
                if (e.evaded) std::cout << "(回避)";
                if (e.defenceRecovered) std::cout << "(守備回復)";
            }
            std::cout << " HP=" << s.hp << " MP=" << s.mp << " DEF=" << s.defence() << " 敵HP=" << s.lowHp()
                      << ".." << s.enemyHp << " C=" << s.position-1 << " live=0x" << std::hex << lcg::stateAt(s.position-1)
                      << std::dec << (s.won() ? " 撃破" : !s.hp ? " 全滅" : "") << '\n';
        }
        nodes = flatten(groups);
    }
}
}
