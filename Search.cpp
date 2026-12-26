#include "Search.h"
#include "DamageSources.h"
#include "lcg.h"
#include <algorithm>
#include <exception>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <thread>
#include <unordered_map>

namespace metaru {
bool Input::matches(const BE::Turn& t, BE::State& s) const {
    if ((enemy >= 0 && enemy != t.enemy.action) || (taken >= 0 && taken != t.enemy.damage)
        || (dealt >= 0 && dealt != t.player.damage) || (first >= 0 && first != t.playerFirst)) return false;
    if (damageLog.empty()) return true;
    for (int i = 0; i < 2 && s.observedDamage < int(damageLog.size()); ++i) {
        const auto& e = (i == 0) == t.playerFirst ? t.player : t.enemy;
        // Frontend observations are chronological, including a physical miss
        // (0) but excluding recovery, self-target dummies and immune spells.
        if (e.action == BE::ATTACK_ENEMY || e.action == BE::MERA || e.action == BE::ATTACK_ALLY
            || e.action == BE::METAL_SLASH || e.action == BE::DRAGON_SLASH) {
            if (!damage_source::matches(damageLog[s.observedDamage++], e.damage, e.action,
                                        (i == 0) != t.playerFirst)) return false;
        }
    }
    return !lastObserved || s.observedDamage == int(damageLog.size());
}

namespace {
// Same row+4 policy as Gerunikku. Prepare once; every hypothesis must start
// from the same C-table cursor AND the same full pre-presentation snapshot.
template<class Visitor>
bool expand(const Node& parent, const BE::State& prepared, const BE::Turn& turn,
            Input input, Result* stats, Visitor visit) {
    const int count = 2 * parent.camera.runtime.presentationActorCount;
    uint32_t covered = 0;
    std::vector<Node> siblings;
    for (int id = 0; id < count; ++id) {
        if (input.choice >= 0 && id != input.choice) continue;
        if (covered & (1u << id)) continue;
        Node child{prepared, parent.camera};
        BE::present(child.battle, child.camera, turn, false, id);
        if (stats) ++stats->cameraReplays;
        const bool used = camera::UsedBranchChoice();
        covered |= camera::EquivalentBranchChoices();
        if (used) {
            if (std::any_of(siblings.begin(), siblings.end(), [&](const Node& prev) {
                return prev.battle.position == child.battle.position &&
                       prev.camera.flags == child.camera.flags && prev.camera.runtime == child.camera.runtime;
            })) continue;
            if (stats && !siblings.empty()) ++stats->forks;
            siblings.push_back(child);
        }
        Input resolved = input;
        resolved.choice = used ? id : -1;
        if (visit(child, resolved)) return true;
        if (!used) break;
    }
    return false;
}

// Match only visible records. On the final observation no subsequent RNG
// is needed, so a seed scan need not build a camera state for that turn.
bool match(const Node& node, std::span<const Input> observations, uint64_t& turns) {
    const auto& in = observations.front();
    if (!node.battle.selectable(in.command, in.off)) return false;
    auto s = node.battle;
    auto t = BE::prepare(s, in.command, false, in.off);
    ++turns;
    // Every observed turn supplies a hero action. A faster enemy may end
    // the battle before it; failed party escape already has its own event.
    if (t.player.action == BE::NONE || !in.matches(t, s)) return false;
    if (observations.size() == 1) return true;
    if (s.finished()) return false;
    return expand(node, s, t, in, nullptr, [&](const Node& child, Input) {
        return match(child, observations.subspan(1), turns);
    });
}

struct Search {
    Result result;
    Path stack;
    uint64_t budget;
    std::vector<Path>* paths = nullptr;
    struct Dead { Node node; int depth; };
    std::unordered_multimap<int, Dead> dead;

    bool dfs(const Node& node, std::span<const Input> fixed, int remaining,
             std::span<const Node> alternatives = {}) {
        const auto& s = node.battle;
        if (fixed.empty()) {
            result.prefixMatched = true;
            if (paths) { paths->push_back(stack); return false; }
            if (s.won()) { result.path = stack; result.won = true; return true; }
            if (s.finished() || !remaining) return false;
            const auto [start,end] = dead.equal_range(s.position);
            for (auto it = start; it != end; ++it) {
                const auto& old = it->second;
                if (alternatives.empty() && old.depth >= remaining && old.node.battle == s && old.node.camera.flags == node.camera.flags
                    && old.node.camera.runtime == node.camera.runtime) return false;
            }
        }
        // Weapon-neutral actions can retain the parent's weapon: changing
        // before the next physical action has identical cost and effect.
        const size_t count = fixed.empty() ? BE::commands.size()+2 : 1;
        for (size_t index = 0; index < count; ++index) {
            Input in = fixed.empty() ? Input{BE::METAL_SLASH} : fixed.front();
            if (fixed.empty()) {
                if (index < BE::commands.size()) {
                    in.command = BE::commands[index];
                    in.off = s.off && in.command != BE::METAL_SLASH && in.command != BE::DRAGON_SLASH;
                } else {
                    in.command = index == BE::commands.size() ? BE::ATTACK_ALLY : BE::DEFENCE;
                    in.off = !s.off;
                }
            }
            const auto cmd = in.command;
            if (!s.selectable(cmd, in.off)) continue;
            if (fixed.empty() && remaining == 1 && cmd != BE::METAL_SLASH &&
                cmd != BE::ATTACK_ALLY && cmd != BE::DRAGON_SLASH) continue;
            if (result.transitions >= budget) { result.limited = true; return true; }
            ++result.transitions;
            auto prepared = s;
            const auto turn = BE::prepare(prepared, cmd, false, in.off);
            if (!in.matches(turn, prepared)) continue;
            // A faster enemy escaping before the first command is independent
            // of the player's choice. No other command can act before it.
            if (fixed.empty() && prepared.escaped && turn.player.action == BE::NONE) break;
            // Follow [1], never choose a luckier camera as an input. All
            // indistinguishable worlds must accept and survive the common
            // command. Only worlds still showing [1] enter the continuation.
            std::vector<Node> nextAlternatives;
            if (!alternatives.empty()) {
                bool safe = true;
                for (const auto& other : alternatives) {
                    if (!other.battle.selectable(cmd, in.off)) { safe = false; break; }
                    auto possible = other.battle;
                    const auto event = BE::prepare(possible,cmd,false,in.off);
                    if (possible.hp <= 0) { safe = false; break; }
                    if (event == turn && possible.hp == prepared.hp && !possible.finished()) {
                        expand(other,possible,event,in,&result,[&](const Node& branch,Input) {
                            nextAlternatives.push_back(branch);
                            return false;
                        });
                    }
                }
                if (!safe) continue;
            }
            // Once the last hit is known, its camera cannot change the win.
            // The verification replay still runs that camera in full.
            if (fixed.empty() && prepared.won()) {
                result.path = stack;
                result.path.push_back(in);
                result.won = true;
                return true;
            }
            if (fixed.empty() && (remaining == 1 || prepared.finished())) continue;
            auto descend = [&](const Node& child, Input resolved) {
                stack.push_back(resolved);
                bool stop = fixed.empty() ? dfs(child, {}, remaining - 1, nextAlternatives)
                                          : dfs(child, fixed.subspan(1), remaining);
                stack.pop_back();
                return stop;
            };
            // On an unknown row, gather the siblings before descending. Do
            // not pay for a second camera snapshot in deterministic battles.
            std::vector<Node> choices;
            Input first = in;
            if (expand(node, prepared, turn, in, &result, [&](const Node& child, Input resolved) {
                if (resolved.choice < 0 || paths || fixed.size() > 1) return descend(child,resolved);
                if (choices.empty()) first = resolved;
                choices.push_back(child);
                return false;
            })) return true;
            if (!choices.empty()) {
                nextAlternatives.insert(nextAlternatives.end(), choices.begin()+1,choices.end());
                if (fixed.empty()) {
                    if (descend(choices.front(),first)) return true;
                } else {
                    stack.push_back(first);
                    bool stop = dfs(choices.front(),{},remaining,nextAlternatives);
                    stack.pop_back();
                    if (stop) return true;
                }
            }
        }
        // Exact transpositions only. Never memoize a partially visited node.
        if (fixed.empty() && alternatives.empty() && dead.size() < 8192) dead.emplace(s.position, Dead{node,remaining});
        return false;
    }
};
}

std::vector<Outcome> outcomes(std::span<const Node> nodes, Input input) {
    camera::ScopedRow4Search policy;
    std::vector<Outcome> groups;
    for (const auto& node : nodes) {
        auto after = node.battle;
        if (!after.selectable(input.command, input.off)) continue;
        auto turn = BE::prepare(after, input.command, false, input.off);
        if (!input.matches(turn, after)) continue;
        auto g = std::find_if(groups.begin(), groups.end(), [&](const auto& group) {
            return group.turn == turn && group.after.hp == after.hp;
        });
        if (g == groups.end()) {
            groups.push_back({turn,after,{}});
            g = groups.end()-1;
        }
        expand(node, after, turn, input, nullptr, [&](const Node& next, Input) {
            auto equivalent = [&](const Node& old) {
                return next.battle == old.battle && next.camera.flags == old.camera.flags &&
                       next.camera.runtime == old.camera.runtime;
            };
            if (std::none_of(g->histories.begin(),g->histories.end(),equivalent)) g->histories.push_back(next);
            return false;
        });
    }
    return groups;
}

Matches bruteForce(const Node& initial, uint64_t start, uint64_t end,
                   std::span<const Input> observations, int threads) {
    if (start >= end || observations.empty() || threads < 1 || threads > 64)
        throw std::invalid_argument("invalid range, observation list or thread count");
    threads = int(std::min<uint64_t>(threads, end-start));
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
                if (!match(initial, observations, found.turns)) continue;
                ++found.count;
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
        for (int i = 0; i < threads; ++i) workers.emplace_back(scan, i);
#endif
    } // join before merging in seed order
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
    Search search{};
    search.budget = budget;
    // Iterative deepening across ALL compatible prefix camera histories, not
    // a shortest path from just the first history that matched the display.
    for (int depth = 0; depth <= maxExtraTurns; ++depth) {
        if (search.dfs(initial, prefix, depth) || !search.result.prefixMatched) break;
    }
    if (search.result.won && !replay(initial, seed, search.result.path, false, false).battle.won())
        throw std::logic_error("winning path did not survive fresh replay");
    return search.result;
}

std::vector<Path> branches(const Node& initial, uint64_t seed, std::span<const Input> inputs) {
    camera::ScopedRow4Search policy;
    lcg::init(seed);
    std::vector<Path> out;
    Search search{};
    search.paths = &out;
    search.budget = 100000;
    search.dfs(initial, inputs, 0);
    if (search.result.limited) throw std::runtime_error("too many camera histories; pin a choice with @0..3");
    return out;
}

Node replay(const Node& initial, uint64_t seed, std::span<const Input> inputs, bool print, bool trace) {
    Node node = initial;
    lcg::init(seed);
    int n = 0;
    auto show = [](std::string_view label, const BE::Event& e) {
        std::cout << label << ':' << BE::name(e.action);
        if (e.critical) std::cout << "(会心)";
        if (e.evaded) std::cout << "(回避)";
        else if (e.guarded) std::cout << "(盾)";
        else if (e.damage) std::cout << '(' << e.damage << ')';
        else if (e.action == BE::ATTACK_ALLY || e.action == BE::ATTACK_ENEMY || e.action == BE::DRAGON_SLASH)
            std::cout << "(0)";
    };
    for (const auto& in : inputs) {
        auto& s = node.battle;
        if (!s.selectable(in.command, in.off)) throw std::invalid_argument("command unavailable at turn " + std::to_string(n+1));
        const auto turn = BE::prepare(s, in.command, trace, in.off);
        if (!in.matches(turn, s)) throw std::invalid_argument("observation mismatch at turn " + std::to_string(n+1));
        if (in.choice >= 0) {
            camera::ScopedRow4Search policy;
            BE::present(s, node.camera, turn, trace, in.choice);
        } else BE::present(s, node.camera, turn, trace);
        ++n;
        if (!print) continue;
        const auto live = lcg::stateAt(s.position-1);
        std::cout << "T" << n << (s.off ? " off " : " ");
        const bool first = turn.playerFirst;
        if (first) show("あ", turn.player); else show("敵", turn.enemy);
        std::cout << " → ";
        if (first) show("敵", turn.enemy); else show("あ", turn.player);
        std::cout << " HP=" << s.hp << " MP=" << s.mp << " 敵HP=" << s.enemyHp
                  << " C=" << s.position-1 << " live=0x" << std::hex << live << std::dec;
        if (in.choice >= 0) std::cout << " camera=@" << in.choice;
        std::cout << '\n';
    }
    if (print) {
        const auto& s = node.battle;
        std::cout << (s.won() ? "撃破" : s.escaped ? "敵逃走" :
                      !s.hp ? "全滅" : "継続") << '\n';
    }
    return node;
}
}
