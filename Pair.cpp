// Pair adapter: reuse the single skeleton's rolls, action resolution and camera engine.
#include "BattleEmulator.cpp"
#include <set>
#include <sstream>
#include <vector>

namespace {
#ifdef PAIR_SINGLE
constexpr bool single=true;
#else
constexpr bool single=false;
#endif
constexpr BattleActorRef rosterIds[]{player,skeleton,{BattleActorSide::enemy,1}};
BE::CameraState initialCamera() {
    if (single) return BE::initialCamera();
    CameraPresentationActor list[3]{};
    for (int i=0;i<3;i++) {
        auto& a=list[i];
        a.actor=rosterIds[i];
        a.worldX=i==0?0:i==1?-10641:10641;
        a.worldY=i?0:12868;
        a.worldZ=i?-18432:18432;
        a.battleWorldKnown=true;
        a.battleWorldX=i==0?0:i==1?-4505:4506;
        a.battleWorldY=204;
        a.battleWorldZ=i?-10240:10240;
        a.battleRadius=i?6144:4096;
        if (i) {
            a.membershipKind=CameraMembershipKind::monster;
            a.membershipKeyA=a.battleMonsterId=0x55;
        } else a.presentationFlags=2;
    }
    if (!camera::ResetBattle(list,3)) throw std::runtime_error("pair camera");
    ThreadContext().presentationMembershipProfiles[0]=ResolvePlayerProfile(2,1);
    return {camera::CaptureRuntimeState(),0};
}

// s holds the shared hero and current focus (A until dead); b holds the reserve.
struct Duo {
    BE::State s,b;
    bool onlyB=false;
    std::array<int,3> hp() const { return {s.hp,onlyB?0:s.enemyHp,onlyB?s.enemyHp:b.enemyHp}; }
};
Duo initial() {
    BE::Setup setup;
    setup.level=PAIR_LEVEL; setup.leatherCap=PAIR_CAP; setup.preemptive=PAIR_PRE;
    Duo d{setup.state(),setup.state()};
#ifdef ERU_REPLAY
    // Known fixture HP is for offline replay only. Matching starts with both bands 34..42.
    d.s.minMaxHp=d.s.maxEnemyHp=d.s.enemyHp=PAIR_HP_A;
    d.b.minMaxHp=d.b.maxEnemyHp=d.b.enemyHp=PAIR_HP_B;
#endif
    return d;
}
struct Action {
    int actor, target;
    BE::Event event;
    int id() const { return event.action+(actor==2?1000:0); }
    int amount() const { return event.action==BE::HEAL || event.action==BE::HERB ? event.recovered : event.damage; }
};
struct Turn {
    Action actions[3]{};
    int count=0;
    int lower=0;
};
Turn prepare(Duo& d, BE::Action command) {
    auto& s=d.s;
    if (!s.selectable(command)) throw std::runtime_error("unavailable command");
    Draws rng{s.position,false};
    struct Move {int id; float speed; BE::Action action;};
    Move order[3]; int n=0;
    for (int id=0;id<(single?2:3);id++) {
        if ((id && s.preemptive) || (id==1 && d.onlyB)) continue;
        order[n++]={id,(id?54:s.hero().agility)*rng.range<51,100,100>(0x0215efac),command};
    }
    s.preemptive=false;
    std::stable_sort(order,order+n,[](auto a,auto b){return a.speed>b.speed;});
    // Only the first skeleton can reserve Helm Splitter this turn. A second
    // roll in the same range becomes an attack, including both targeting draws.
    bool helmReserved=false;
    for (int i=0;i<n;i++) if (order[i].id) {
        auto& m=order[i];
        const bool reserve=m.id==2 && !d.onlyB;
        if (reserve) std::swap(s.rage,d.b.rage);
        m.action=enemyChoice(s,rng,helmReserved);
        helmReserved |= m.action==BE::HELM_SPLITTER;
        if (reserve) std::swap(s.rage,d.b.rage);
    }
    Turn t;
    bool chain=false;
    for (int i=0;i<n && !s.finished();i++) {
        const auto [id,speed,action]=order[i];
        if (id==1 && d.onlyB) continue;
        const bool attack=action==BE::ATTACK_ALLY || action==BE::DRAGON_SLASH;
        auto& a=t.actions[t.count++];
        a.actor=id; a.target=attack?(d.onlyB?2:1):0; a.event.action=action;
        const bool reserve=id==2 && !d.onlyB;
        if (reserve) std::swap(s.rage,d.b.rage);
        act(s,a.event,id!=0,command==BE::DEFENCE,rng,(single || d.onlyB)?nullptr:&d.b,chain && action==BE::ATTACK_ENEMY);
        if (reserve) std::swap(s.rage,d.b.rage);
        chain=action==BE::ATTACK_ENEMY && a.event.damage>0;
        if (attack) t.lower=s.minMaxHp;
        if (!single && !s.enemyHp && !d.onlyB) {
            d.onlyB=true;
            s.minMaxHp=d.b.minMaxHp; s.maxEnemyHp=d.b.maxEnemyHp; s.enemyHp=d.b.enemyHp; s.rage=d.b.rage;
        }
    }
    if (!s.finished()) rng.skip(0x0215962c);
    return t;
}
struct Node { Duo d; BE::CameraState cam; };
using Nodes=std::vector<Node>;
void present(const BE::CameraState& parent,const Duo& after,const Turn& t,Nodes& out) {
    int32_t actions[3]; BattleActorRef actors[3],targets[3];
    uint8_t children[3]{}; uint16_t childIds[3]{};
    for (int i=0;i<t.count;i++) {
        const auto& a=t.actions[i];
        actions[i]=a.event.action; actors[i]=rosterIds[a.actor]; targets[i]=rosterIds[a.target];
        if (a.event.defenceRecovered) {
            children[i]=1; childIds[i]=metadata::kDefenseRecoveryPresentationChildActionId;
        }
    }
    // Both tracking-only and free-then-tracking are observed at 0x6d.
    // Keep both hypotheses without inspecting the emulator's live camera.
    const bool helm=!single && actions[0]==BE::HELM_SPLITTER;
    unsigned covered=0;
    for (int k=0;k<(single?4:6);k++) {
        if (covered & (1u<<k)) continue;
        unsigned equivalent=~0u;
        for (int trackingOnly=0;trackingOnly<=int(helm);trackingOnly++) {
            Node child{after,parent};
            camera::SetBranchChoice(k/2,k%2);
            camera::BindRuntimeState(&child.cam.runtime);
            camera::Main(&child.d.s.position,actions,actors,targets,children,childIds,t.count,&child.cam.flags,false,false,false,trackingOnly);
            camera::UnbindRuntimeState();
            if (camera::BranchPending()) throw std::runtime_error("unresolved camera");
            equivalent &= camera::EquivalentBranchChoices();
            const auto same=[&](const Node& n){return n.d.s==child.d.s && n.d.b==child.d.b && n.d.onlyB==child.d.onlyB &&
                n.cam.flags==child.cam.flags && n.cam.runtime==child.cam.runtime;};
            if (std::none_of(out.begin(),out.end(),same)) out.push_back(std::move(child));
        }
        covered|=equivalent;
        if (!camera::UsedBranchChoice()) break;
    }
}
using Observation=std::vector<std::pair<int,int>>;
Observation visible(const Turn& t) {
    Observation obs;
    for (int i=0;i<t.count;i++) {
        const auto& a=t.actions[i];
#if defined(PAIR_WEB) && !defined(GAIKOTU_PAIR_SEARCH)
        // Standalone browser matcher uses unsuffixed IDs.
        obs.emplace_back(a.event.action,a.amount());
#else
        obs.emplace_back(a.id(),a.amount());
#endif
    }
    return obs;
}
#ifndef ERU_REPLAY
// Walk lower bands only at a half/quarter/KO boundary, never once per HP pair.
template<class Visit>
bool walkBands(Duo band,BE::Action command,Visit visit) {
    if (!band.s.selectable(command)) return false;
    for (;;) {
        auto after=band;
        const auto t=prepare(after,command);
        if (visit(after,t)) return true;
        if (t.lower<=band.s.minMaxHp) return false;
        band.s.enemyHp-=band.s.maxEnemyHp-t.lower+1;
        band.s.maxEnemyHp=t.lower-1;
    }
}
bool matches(const Turn& t,const Observation& obs) {
#ifdef GAIKOTU_PAIR_SEARCH
    if (size_t(t.count)!=obs.size()) return false;
    for (int i=0;i<t.count;++i) {
        const auto [id,amount]=obs[i];
        const auto& a=t.actions[i];
        // 2000+action means the A/B suffix could not be read.
        if (id!=a.id() && id!=2000+a.event.action) return false;
        if (amount>=0 && amount!=a.amount()) return false;
    }
    return true;
#else
    return visible(t)==obs;
#endif
}
bool match(const Duo& before,const BE::CameraState& cam,const std::vector<BE::Action>& commands,
           const std::vector<Observation>& obs,size_t turn) {
    return walkBands(before,commands[turn],[&](const Duo& after,const Turn& t) {
        if (!matches(t,obs[turn])) return false;
        if (turn+1==commands.size()) return true;
        if (after.s.finished()) return false;
        Nodes children;
        present(cam,after,t,children);
        for (const auto& child:children) if (match(child.d,child.cam,commands,obs,turn+1)) return true;
        return false;
    });
}
std::vector<Observation> parse(std::string text) {
    // The first two fields are v5's side lists. The third preserves exact OCR
    // order, actor, amount and menu boundaries, including unplayed commands.
    auto start=text.find('-');
    if (start==text.npos || (start=text.find('-',start+1))==text.npos) throw std::runtime_error("bad OCR");
    std::istringstream input(text.substr(start+1));
    std::vector<Observation> out;
    for (std::string line;std::getline(input,line,'/');) {
        std::istringstream row(line);
        Observation obs;
        for (int id,damage;row>>id>>damage;) obs.emplace_back(id,damage);
        if (obs.empty() || obs.size()>3) throw std::runtime_error("bad menu");
        out.push_back(obs);
    }
    return out;
}
#endif
}

#ifdef GAIKOTU_PAIR_SEARCH
#include "PairSearch.h"
#endif
#ifdef PAIR_WEB
#include "webassembly/PairApi.h"
#else
int main(int argc,char** argv) try {
    camera::ScopedRow4Search policy;
    const Node root{initial(),initialCamera()};
#ifdef ERU_REPLAY
    if (argc<3 || argc>62) return 2;
    lcg::init(std::stoull(argv[1]));
    Nodes states{root};
    for (int i=2;i<argc;i++) {
        const std::string arg=argv[i];
        const auto cmd=static_cast<BE::Action>(std::stoi(arg));
        Nodes next;
        Observation obs;
        std::array<int,3> hp{};
        for (auto node:states) {
            const auto t=prepare(node.d,cmd);
            if (!obs.empty() && (visible(t)!=obs || node.d.hp()!=hp)) return 0;
            obs=visible(t); hp=node.d.hp();
            present(node.cam,node.d,t,next);
        }
        states=std::move(next);
        std::set<int> candidates;
        for (const auto& node:states) candidates.insert(node.d.s.position-1);
        // Offline only: retain the full prediction for auditing, then use the
        // previous menu's C to resolve the camera for the next replay step.
        if (auto pos=arg.find(':');pos!=arg.npos && candidates.size()>1) {
            const auto endC=std::stoull(arg.substr(pos+1),nullptr,16);
            std::erase_if(states,[&](const Node& n){return lcg::stateAt(n.d.s.position-1)!=endC;});
        }
        std::cout<<"{\"drawCandidates\":[";
        for (int n:candidates) std::cout<<(n==*candidates.begin()?"":",")<<n;
        std::cout<<"],\"draws\":"<<(candidates.size()>1?"null":std::to_string(*candidates.begin()))
                 <<",\"cameraPending\":"<<(candidates.size()>1?"true":"false")
                 <<",\"hp\":["<<hp[0]<<','<<hp[1];
        if (!single) std::cout<<','<<hp[2];
        std::cout<<"],\"actions\":[";
        bool comma=false;
        for (auto [id,n]:obs) { std::cout<<(comma?",":"")<<'['<<id<<','<<n<<']'; comma=true; }
        std::cout<<"]}\n";
        if (states.empty() || states.front().d.s.finished()) break;
    }
#else
    if (argc<6 || argc>65) return 2;
    const auto lo=std::stoull(argv[1]),hi=std::stoull(argv[2]);
    if (lo>=hi || hi-lo>2000000) return 2;
    const auto obs=parse(argv[4]);
    std::vector<BE::Action> commands;
    for (int i=5;i<argc;i++) commands.push_back(static_cast<BE::Action>(std::stoi(argv[i])));
    if (obs.size()!=commands.size()) throw std::runtime_error("menu count mismatch");
    int hits=0; uint64_t seed=0;
    for (auto x=lo;x<hi;x++) {
        lcg::init(x);
        if (match(root.d,root.cam,commands,obs,0)) { ++hits; seed=x; }
    }
    std::cout<<"{\"hits\":"<<hits<<",\"seed\":"<<(hits==1?seed:0);
    if (hits==1 && std::stoi(argv[3])>0) {
#ifdef GAIKOTU_PAIR_SEARCH
        uint64_t transitions=0;
        BE::Action next=BE::NONE;
        searchPair(root.d,seed,commands,obs,transitions,std::stoi(argv[3]),&next);
        std::cout<<",\"transitions\":"<<transitions;
        if (next!=BE::NONE) std::cout<<",\"status\":\"next\",\"verified\":true,\"partial\":true,\"packed\":"<<next;
        else
#endif
        std::cout<<",\"status\":\"next\",\"policy\":\"focus-A\",\"packed\":25";
    } else std::cout<<",\"status\":\""<<(hits==1?"matched":hits?"multiple":"range")<<'"';
    std::cout<<"}\n";
#endif
} catch (const std::exception& e) { std::cerr<<e.what()<<'\n'; return 2; }
#endif
