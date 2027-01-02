// Included by Pair.cpp only for the Lv7 bandana search build.
#include <chrono>

namespace {
using Clock=std::chrono::steady_clock;
struct PairOutcome {
    Observation events;
    Nodes nodes;
};
using Outcomes=std::vector<PairOutcome>;

// Keep indistinguishable HP bands and camera choices together. A defeated A
// automatically changes the target to B, without a separate player command.
Outcomes advancePair(const Nodes& nodes,BE::Action command,const Observation* fixed=nullptr) {
    Outcomes groups;
    for (const auto& node:nodes) {
        walkBands(node.d,command,[&](const Duo& after,const Turn& t) {
            if (fixed && !matches(t,*fixed)) return false;
            auto events=visible(t);
            auto it=std::find_if(groups.begin(),groups.end(),[&](const PairOutcome& g){
                return g.events==events && g.nodes.front().d.onlyB==after.onlyB &&
                       g.nodes.front().d.s.won()==after.s.won();
            });
            if (it==groups.end()) {
                groups.push_back({std::move(events),{}});
                it=groups.end()-1;
            }
            if (after.s.finished()) it->nodes.push_back({after,node.cam});
            else present(node.cam,after,t,it->nodes);
            return false;
        });
    }
    return groups;
}

struct PairPlan {
    BE::Action command=BE::NONE;
    std::vector<PairPlan> children;
};
struct PairPlanner {
    uint64_t& transitions;
    Clock::time_point deadline;
    bool limited=false;

    // OR over commands, AND over visible outcomes. One possible death rejects
    // the command even when another camera or a low-HP roll would win.
    bool solve(const Nodes& nodes,int depth,PairPlan& plan) {
        if (!depth || (depth==1 && !nodes.front().d.onlyB)) return false;
        for (const auto command:{BE::ATTACK_ALLY,BE::DRAGON_SLASH,BE::HEAL,BE::HERB,BE::DEFENCE}) {
            if (transitions>=100000 || (!(transitions%64) && Clock::now()>=deadline)) {
                limited=true;
                return false;
            }
            ++transitions;
            bool feasible=true;
            for (const auto& n:nodes) {
                if (!n.d.s.selectable(command)) { feasible=false; break; }
                auto probe=n.d;
                prepare(probe,command);
                if (!probe.s.hp || (depth==1 && !probe.s.won()) || (depth==2 && !probe.onlyB)) {
                    feasible=false;
                    break;
                }
            }
            if (!feasible) continue;
            auto groups=advancePair(nodes,command);
            std::vector<PairPlan> children(groups.size());
            for (size_t i=0;i<groups.size();++i) {
                const auto& next=groups[i].nodes;
                if (!next.front().d.s.won() && !solve(next,depth-1,children[i])) {
                    feasible=false;
                    break;
                }
            }
            if (limited) return false;
            if (feasible && !groups.empty()) {
                plan={command,std::move(children)};
                return true;
            }
        }
        return false;
    }
};

void describeEvents(std::ostream& out,const PairOutcome& g) {
    for (const auto& [id,value]:g.events) {
        const auto action=static_cast<BE::Action>(id%1000);
        const bool enemy=action==BE::ATTACK_ENEMY || action==BE::HELM_SPLITTER;
        out<<' '<<(enemy?(id>=1000?"B:":"A:"):"自:")<<BE::name(action)<<'('<<value<<')';
    }
    const auto& d=g.nodes.front().d;
    out<<"  HP="<<d.s.hp<<" MP="<<d.s.mp;
    if (d.s.won()) out<<" 撃破";
    else if (d.onlyB) out<<" 残りB";
    out<<'\n';
}

// Replay every child, but display only the moves before the first visible fork.
bool replayPair(const Nodes& nodes,const PairPlan& plan,size_t turn,std::ostream* out) {
    for (const auto& node:nodes) if (!node.d.s.selectable(plan.command)) return false;
    auto groups=advancePair(nodes,plan.command);
    if (groups.empty() || groups.size()!=plan.children.size()) return false;
    const bool fork=groups.size()>1;
    if (out) {
        if (fork) *out<<'T'<<turn<<" 共通手: ";
        else {
            if (!out->tellp()) *out<<"turn  aAct  target  行動順\n";
            *out<<turn<<"     ";
        }
        *out<<BE::name(plan.command);
        if (plan.command==BE::ATTACK_ALLY || plan.command==BE::DRAGON_SLASH) {
            const bool a=std::any_of(nodes.begin(),nodes.end(),[](const Node& n){return !n.d.onlyB;});
            *out<<(a?" → A（撃破後B）":" → B");
        }
        if (fork) *out<<'\n';
    }
    for (size_t i=0;i<groups.size();++i) {
        const auto& g=groups[i];
        if (out) {
            if (fork) *out<<"  ["<<i+1<<']';
            describeEvents(*out,g);
        }
        const auto& child=plan.children[i];
        if (g.nodes.front().d.s.won()) {
            if (child.command!=BE::NONE) return false;
            if (out && !fork) *out<<"SEARCH_STATUS complete\n";
        } else if (!replayPair(g.nodes,child,turn+1,fork?nullptr:out)) return false;
    }
    return true;
}

std::string searchPair(const Duo& root,uint64_t seed,const std::vector<BE::Action>& commands,
                       const std::vector<Observation>& observations,uint64_t& transitions,
                       int budgetMs=1470,BE::Action* next=nullptr) {
    camera::ScopedRow4Search policy;
    lcg::init(seed);
    PairPlanner planner{transitions,Clock::now()+std::chrono::milliseconds(budgetMs)};
    Nodes nodes{{root,initialCamera()}};
    std::ostringstream out;
    out<<"seed=0x"<<std::hex<<seed<<std::dec<<"  Lv7 がいこつ×2\n";
    for (size_t i=0;i<commands.size();++i) {
        auto groups=advancePair(nodes,commands[i],&observations[i]);
        nodes.clear();
        for (const auto& g:groups) nodes.insert(nodes.end(),g.nodes.begin(),g.nodes.end());
        if (nodes.empty()) return out.str()+"SEARCH_STATUS observation_mismatch\n";
    }
    std::erase_if(nodes,[](const Node& n){return n.d.s.won();});
    if (nodes.empty()) out<<"SEARCH_STATUS complete\n";
    else {
        PairPlan plan;
        for (int depth=1;depth<=16 && !planner.limited;++depth) {
            if (planner.solve(nodes,depth,plan)) break;
        }
        std::ostringstream table;
        if (plan.command!=BE::NONE && replayPair(nodes,plan,commands.size()+1,&table)) {
            if (next) *next=plan.command;
            out<<table.str();
        } else out<<"SEARCH_STATUS no_verified_win_within_budget\n";
    }
    out<<"startturn="<<commands.size()-1<<'\n';
    return out.str();
}
}
