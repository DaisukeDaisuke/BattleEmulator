#include "HagureSearch.h"
#include "lcg.h"
#include <deque>
#include <iomanip>
#include <ostream>
#include <string>
#include <tuple>
#include <unordered_map>
#ifdef DEBUG3
#include <iostream>
#include <random>
#endif

namespace hagure {
namespace {
using B=BattleEmulator;
// Only these commands can end the fight this turn. In particular, a faster
// fleeing enemy is NOT a reason to omit the priority strike.
constexpr int attacks[]{B::MERCURIAL_THRUST,B::THUNDER_THRUST,B::VITAL_POINT_THRUST,
                        B::ATTACK_ALLY,B::MULTITHRUST,B::BEAST_THRUST};
// No stock information for special medicine. Ally flee can end the battle
// and must never be used as a way to shift subsequent draws.
constexpr int support[]{B::DEFENCE,B::BUFF,B::HEAL,B::MIDHEAL,B::MORE_HEAL,
                        B::FULLHEAL,B::INSULATE,B::ZAKI,B::ZARAKI};

bool same(const B::Event& a,const B::Event& b) {
    return a.action==b.action && a.damage==b.damage && a.recovered==b.recovered &&
           a.critical==b.critical && a.missed==b.missed && a.instantDeath==b.instantDeath;
}
struct World {
    B::State state;
    B::CameraState view;
    bool operator==(const World& other) const {
        const auto fields=[](const B::State& s) {
            return std::tie(s.position,s.level,s.hp,s.mp,s.enemyHp,s.maxEnemyHp,s.enemyMp,
                            s.charge,s.scala,s.scalaTurns,s.preemptive,s.escaped,s.bare);
        };
        return fields(state)==fields(other.state) && view.flags==other.view.flags &&
               view.runtime==other.view.runtime;
    }
};
struct Frame {
    World world;
    int command=0,choice=-1;
    B::Turn turn;
    int changes=0;
};
struct Visit {
    World world;
    size_t depth;
    int changes;
};

struct Search {
    uint64_t seed;
    B::State initial;
    std::span<const int> prefix;
    std::span<const B::Turn> observed;
    Clock::time_point deadline;
    std::optional<BattleResult> best;
    std::deque<Frame> path; // keep the camera snapshots off the Wasm stack
    std::unordered_multimap<int,Visit> seen;
    bool reachedHorizon=false;

    bool matches(size_t i,const B::Turn& t) const {
        if(i>=observed.size()) return true;
        const auto& o=observed[i];
        return o.playerFirst==t.playerFirst && (!o.player.action || same(o.player,t.player)) &&
               (!o.enemy.action || same(o.enemy,t.enemy));
    }

    bool better(size_t turns,int changes) const {
        return !best || std::pair{turns,changes}<std::pair{best->steps.size(),best->equipmentChanges};
    }

    void verify(size_t depth) {
        if(depth<prefix.size() || depth<observed.size()) return;
        lcg::init(seed);
        World w{initial,B::initialCamera()};
        BattleResult replay;
        replay.steps.reserve(depth);
        for(size_t i=0;i<depth;++i) {
            const auto& next=path[i+1];
            const auto& expected=next.turn;
            const int cmd=next.command;
            if((i<prefix.size() && cmd!=prefix[i]) || !w.state.selectable(cmd)) return;
            const bool bare=w.state.bare;
            // Gerunikku's amp is the record immediately before the hero.
            const int amp=(i || !expected.playerFirst)?w.state.mp:-1;
            const auto turn=B::prepare(w.state,cmd);
            if(!matches(i,turn) || turn.playerFirst!=expected.playerFirst ||
               turn.scalaEnded!=expected.scalaEnded || !same(turn.player,expected.player) ||
               !same(turn.enemy,expected.enemy) || !B::present(w.state,w.view,turn,next.choice) ||
               !(w==next.world)) return;
            replay.steps.push_back({cmd,next.choice,turn,w.state,amp,bare!=w.state.bare});
            if(turn.player.action) ++replay.position;
            if(turn.enemy.action) ++replay.position;
            replay.equipmentChanges+=bare!=w.state.bare;
        }
        replay.finalState=w.state;
        if(!replay.won() || replay.equipmentChanges!=path[depth].changes) return;
        if(better(replay.steps.size(),replay.equipmentChanges)) best=std::move(replay);
    }

    bool dominated(const Frame& node,size_t depth) {
        const auto& s=node.world.state;
        const int key=s.position*256+s.mp;
        const auto [first,end]=seen.equal_range(key);
        for(auto it=first;it!=end;++it) {
            auto& old=it->second;
            if(old.depth!=depth || !(old.world==node.world)) continue;
            if(old.changes<=node.changes) return true;
            old.changes=node.changes;
            return false;
        }
        // A full cache only costs us reuse, never a continuation.
        if(seen.size()<8192) seen.emplace(key,Visit{node.world,depth,node.changes});
        return false;
    }

    void advance(size_t depth,int cmd,size_t limit) {
        const auto& parent=path[depth];
        auto prepared=parent.world.state;
        if((cmd&~B::bareMask)==B::FLEE_ALLY || !prepared.selectable(cmd)) return;
        const auto turn=B::prepare(prepared,cmd);
        if(prepared.escaped || !prepared.hp || !matches(depth,turn)) return;
        const int changes=parent.changes+(parent.world.state.bare!=prepared.bare);
        // Optimistic bound: a survivor needs at least one more turn and
        // future equipment changes cannot undo those already made.
        if(!better(depth+1+bool(prepared.enemyHp),changes)) return;
        if(prepared.enemyHp && depth+1==limit) return;
        if(!prepared.enemyHp && depth+1<prefix.size()) return;

        if(path.size()==depth+1) path.emplace_back();
        auto& next=path[depth+1];
        unsigned covered=0;
        for(int choice=-1;choice<4;++choice) {
            if(choice>=0 && (covered&(1u<<choice))) continue;
            next.world={prepared,parent.world.view};
            if(!B::present(next.world.state,next.world.view,turn,choice)) continue;
            covered|=camera::EquivalentBranchChoices();
            next.command=cmd;
            next.choice=choice;
            next.turn=turn;
            next.changes=changes;
            if(!prepared.enemyHp) verify(depth+1);
            else if(depth<prefix.size()) fixed(depth+1);
            else explore(depth+1,limit);
            if(choice<0 || Clock::now()>=deadline) break;
        }
    }

    void explore(size_t depth,size_t limit) {
        const auto& node=path[depth];
        if(!better(depth+1,node.changes) || Clock::now()>=deadline) return;
        const auto& s=node.world.state;
        const bool last=depth+1==limit;
        if(last) reachedHorizon=true;
        else if(dominated(node,depth)) return;
        for(bool bare:{s.bare,!s.bare}) {
            const int mask=bare?B::bareMask:0;
            if(!better(depth+1,node.changes+(bare!=s.bare))) continue;
            for(int a:attacks) advance(depth,mask|a,limit);
            if(!last) for(int a:support) advance(depth,mask|a,limit);
        }
    }

    void fixed(size_t depth) {
        if(Clock::now()>=deadline) return;
        if(depth<prefix.size()) {
            advance(depth,prefix[depth],0);
            return;
        }
        // Resolve the entire next-turn kill frontier before considering
        // preparations. Only the last turn can omit non-damaging commands.
        for(size_t limit=depth+1;;++limit) {
            seen.clear();
            reachedHorizon=false;
            explore(depth,limit);
            if((best && best->steps.size()<=limit) || !reachedHorizon || Clock::now()>=deadline) break;
        }
    }
};
}

std::optional<BattleResult> SearchRequest(uint64_t seed,B::State initial,std::span<const int> prefix,
    std::span<const B::Turn> observed,Clock::time_point deadline) {
    camera::ScopedRow4Search scope;
    lcg::init(seed);
    Search search{seed,initial,prefix,observed,deadline};
    search.path.emplace_back().world={initial,B::initialCamera()};
    search.fixed(0);
    return std::move(search.best);
}

namespace {
const char* actionName(int action) {
    switch(action) {
        case B::NONE: return "";
        case B::ATTACK_ALLY: case B::ATTACK_ENEMY: return "Attack";
        case B::INACTIVE_ENEMY: return "Inactive";
        case B::IO: return "Io";
        case B::DEFENCE: return "Defence";
        case B::MERCURIAL_THRUST: return "sippuu Thrust";
        case B::THUNDER_THRUST: return "Issenn Thrust";
        case B::VITAL_POINT_THRUST: return "kilyusilyo Thrust";
        case B::BEAST_THRUST: return "Kemono Thrust";
        case B::MULTITHRUST: return "Multithrust";
        case B::HEAL: return "Heal";
        case B::MIDHEAL: return "Mid Heal(behoimi)";
        case B::MORE_HEAL: return "More Heal(hoimu)";
        case B::FULLHEAL: return "Full heal(behoma)";
        case B::BUFF: return "Buff";
        case B::INSULATE: return "Insulate";
        case B::ZAKI: return "Zaki";
        case B::ZARAKI: return "?Zaraki";
        case B::SPECIAL_MEDICINE: return "Special Medicine";
        case B::FLEE_ALLY: case B::FLEE_ENEMY: return "Flee";
        default: return "Unknown Action";
    }
}
}

void dumpTable(std::ostream& out,const BattleResult& result,size_t pastTurns) {
    if(!result.won() || pastTurns>=result.steps.size()) return;
    out<<std::left<<std::setw(6)<<"turn"<<std::setw(8)<<"equip"<<std::setw(32)<<"aAct"<<std::setw(8)<<"target";
    for(auto name:{"eAct1","eAct2","eAct3","eAct4"}) out<<std::setw(18)<<name;
    for(auto name:{"aD","eD1","eD2","eD3","eD4","ahp","ehp","AB","amp","ini","ATT","DET","Sct"})
        out<<std::setw(6)<<name;
    out<<'\n'<<std::string(219,'-')<<'\n';
    for(size_t i=pastTurns;i<result.steps.size();++i) {
        const auto& row=result.steps[i];
        const auto& t=row.turn;
        const auto& s=row.after;
        const int a=t.player.action;
        bool hostile=a==B::ZAKI || a==B::ZARAKI;
        for(int attack:attacks) if(a==attack) hostile=true;
        // Preserve the four enemy slots and AB column of the Gerunikku table.
        out<<std::setw(6)<<i+1<<std::setw(8)<<(row.equipmentChanged?(s.bare?"sude":"on"):"")
           <<std::setw(32)<<actionName(a)<<std::setw(8)<<(hostile?"Hagure":"")
           <<std::setw(18)<<actionName(t.enemy.action)<<std::setw(54)<<""
           <<std::setw(6)<<t.player.damage<<std::setw(6)<<t.enemy.damage;
        for(int j=0;j<3;++j) out<<std::setw(6)<<0;
        out<<std::setw(6)<<s.hp<<std::setw(6)<<s.enemyHp<<std::setw(6)<<""<<std::setw(6)<<row.amp
           <<std::setw(6)<<(t.playerFirst?"yes":"")<<std::setw(6)<<""
           <<std::setw(6)<<(s.scala?std::to_string(s.scalaTurns>0?s.scalaTurns:0):"")
           <<std::setw(6)<<(s.charge?std::to_string(s.charge):"")<<std::setw(11)<<""<<'\n';
    }
}

#ifdef DEBUG3
int debug3() {
    camera::ScopedRow4Search scope;
    std::mt19937_64 random(2027);
    for(int trial=0;trial<256;++trial) {
        const auto seed=random();
        B::State initial;
        initial.preemptive=random()&1;
        auto s=initial;
        lcg::init(seed);
        auto view=B::initialCamera();
        std::vector<int> prefix;
        const int n=std::uniform_int_distribution<int>(1,5)(random);
        for(int i=0;i<n && !s.finished();++i) {
            std::vector<int> legal;
            for(int mask:{0,B::bareMask}) {
                for(int a:attacks) if(s.selectable(mask|a)) legal.push_back(mask|a);
                for(int a:support) if(s.selectable(mask|a)) legal.push_back(mask|a);
            }
            int cmd=legal[std::uniform_int_distribution<size_t>(0,legal.size()-1)(random)];
            prefix.push_back(cmd);
            auto t=B::prepare(s,cmd);
            if(!B::present(s,view,t,0)) return 1;
        }
        const auto start=Clock::now();
        auto result=SearchRequest(seed,initial,prefix);
        const auto ms=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
        std::cout<<"seed="<<seed<<" pre="<<initial.preemptive<<" requested="<<n<<" prefix="<<prefix.size()
                 <<" status="<<(s.escaped?"escaped":!s.hp?"lost":!s.enemyHp?"won":result?"solved":"unsolved");
        if(result) std::cout<<" suffix="<<result->steps.size()-prefix.size()<<" ehp="<<result->finalState.enemyHp
                            <<" position="<<result->position<<" changes="<<result->equipmentChanges;
        std::cout<<" ms="<<ms<<'\n';
        if(result) dumpTable(std::cout,*result,prefix.size());
    }
    return 0;
}
#endif
}
