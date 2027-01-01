#include "Search.h"
#include "DamageSources.h"
#include "lcg.h"
#include <algorithm>
#include <exception>
#include <iostream>
#include <stdexcept>
#include <thread>

namespace gaikotu {
bool Input::matches(const BE::Turn& t, BE::State& s) const {
    if ((enemy >= 0 && enemy != t.enemy.action) || (taken >= 0 && taken != t.enemy.damage)
        || (dealt >= 0 && dealt != t.player.damage) || (first >= 0 && first != t.playerFirst)
        || (unplayed && t.player.action != BE::NONE)) return false;
    for (int i = 0; i < 2 && s.observedDamage < int(damageLog.size()); ++i) {
        const bool foe = (i == 0) != t.playerFirst;
        const auto& e = foe ? t.enemy : t.player;
        if (e.action == BE::ATTACK_ENEMY || e.action == BE::HELM_SPLITTER ||
            e.action == BE::ATTACK_ALLY || e.action == BE::DRAGON_SLASH) {
            if (!damage_source::matches(damageLog[s.observedDamage++],e.damage,e.action,foe)) return false;
        }
    }
    return !lastObserved || s.observedDamage == int(damageLog.size());
}

namespace {
using Nodes = std::vector<Node>;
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

bool match(const Node& node, std::span<const Input> observations, uint64_t& turns) {
    const auto& in = observations.front();
    ++turns;
    if (in.command == BE::NONE) {
        // A final enemy announcement can precede the hero's command in OCR.
        // Defence is the only command that can change this incoming hit.
        for (const auto a : {BE::ATTACK_ALLY,BE::DEFENCE}) {
            auto s = node.battle;
            if (!s.selectable(a)) continue;
            const auto t = BE::prepare(s,a);
            if (!t.playerFirst && in.matches(t,s)) return true;
        }
        return false;
    }
    return prepareBands(node.battle,in,false,[&](const auto& s, const auto& t) {
        if ((t.player.action == BE::NONE) != in.unplayed) return false;
        // No camera state is needed for a rejected or final observation.
        if (observations.size() == 1) return true;
        if (s.finished()) return false;
        return cameras(node,s,t,in,nullptr,false,[&](const Node& child) {
            return match(child,observations.subspan(1),turns);
        });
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
                auto same = [&](const Node& old) {
                    return child.battle == old.battle && child.camera.flags == old.camera.flags &&
                           child.camera.runtime == old.camera.runtime;
                };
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

// A common move must work in all indistinguishable states. Once outcomes
// visibly diverge, each group can use its own continuation. Return just the
// common prefix; the caller can then append what it saw and search again.
struct Planner {
    Result& result;
    uint64_t budget;
    bool solve(const Nodes& nodes, int depth, Path& path) {
        if (!depth) return false;
        const auto& first = nodes.front().battle;
        const Input moves[] = {{BE::ATTACK_ALLY}, {BE::DRAGON_SLASH}, {BE::HEAL,first.off},
            {BE::HERB,first.off}, {BE::DEFENCE,first.off}, {BE::ATTACK_ALLY,true}, {BE::DEFENCE,!first.off}};
        for (const auto& move : moves) {
            if (depth == 1 && move.command != BE::ATTACK_ALLY && move.command != BE::DRAGON_SLASH) continue;
            if (!first.selectable(move.command,move.off)) continue;
            if (result.transitions >= budget) { result.limited = true; return false; }
            ++result.transitions;
            // The last action must win in every remaining HP/camera state.
            if (depth == 1) {
                if (std::all_of(nodes.begin(),nodes.end(),[&](const auto& node) {
                    auto s = node.battle;
                    BE::prepare(s,move.command,false,move.off);
                    return s.won();
                })) { path.push_back(move); return true; }
                continue;
            }
            auto groups = step(nodes,move,&result,false);
            if (groups.empty() || std::any_of(groups.begin(),groups.end(),[](const auto& g){ return !g.after.hp; })) continue;
            const auto mark = path.size();
            path.push_back(move);
            bool ok = true;
            for (const auto& group : groups) {
                if (!group.after.won() && !solve(group.histories,depth-1,path)) { ok = false; break; }
                if (groups.size() > 1) path.resize(mark+1);
            }
            if (ok) return true;
            path.resize(mark);
            if (result.limited) return false;
        }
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
            for (auto seed = start + width * i; seed < stop; ++seed) {
                lcg::init(seed);
                if (!match(initial,observations,found.turns)) continue;
                ++found.count;
#ifdef __EMSCRIPTEN__
                // worker.js merges decimal hits across variants, including
                // ambiguous windows; the native preview below is capped.
                std::cout << std::dec << seed << '\n';
#endif
                if (found.seeds.size() < 32) found.seeds.push_back(seed);
            }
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
    camera::ScopedRow4Search policy;
    lcg::init(seed);
    Result result;
    Nodes nodes{initial};
    for (const auto& in : prefix) {
        auto groups = step(nodes,in,&result,false);
        std::erase_if(groups,[&](const auto& g){ return (g.turn.player.action == BE::NONE) != in.unplayed; });
        nodes = flatten(groups);
        if (nodes.empty()) return result;
    }
    result.prefixMatched = true;
    result.path.assign(prefix.begin(),prefix.end());
    std::erase_if(nodes,[](const Node& n){return n.battle.won();});
    if (nodes.empty()) { result.won = true; return result; }
    if (!nodes.front().battle.hp) return result;
    Planner planner{result,budget};
    for (int depth = 1; depth <= maxExtraTurns && !result.limited; ++depth) {
        if (planner.solve(nodes,depth,result.path)) { result.won = true; break; }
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
