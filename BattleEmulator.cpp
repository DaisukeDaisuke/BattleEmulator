#include "BattleEmulator.h"
#include "lcg.h"
#include <algorithm>
#include <cmath>
#include <iostream>

namespace {
using B = BattleEmulator;
using namespace dq9::freecam::fast;
thread_local uint64_t processed;
constexpr BattleActorRef ref(int i) {
    return i ? BattleActorRef{BattleActorSide::enemy, uint8_t(i-1)} : BattleActorRef{BattleActorSide::ally,0};
}
int first(const B::State& s) {
    for(int i=1;i<s.count;i++) if(s.players[i].alive()) return i;
    return -1;
}
// Raw actor IDs remain stable across deaths. Do not reset the renderer or the
// existing actors' routes when appending a monster after its summon animation.
bool spawnCamera(int slot) {
    auto& a=ThreadContext().presentationActors;
    constexpr int xs[][5]={{0},{0},{-3071,4914},{-5121,1842,6963},
                           {-5325,67,3617,7167},{-7370,-1843,1842,5527,9212}};
    for(int i=1;i<=slot;i++) {
        int x=slot<=5?xs[slot][i-1]:(2*i-slot-1)*1536;
        if(i<slot) a[i].battleWorldX=a[i].baseBattleWorldX=x;
        else {
            // The summon enters at node 13 *before* the whole roster is
            // recentered. The same cell can consequently end up at 12..14
            // or 30..32, and its presence can change the shift itself.
            constexpr uint8_t node=13;
            constexpr auto world=dq9::freecam::detail::kPresentationNodePositions[node];
            if(!SetPresentationActor(i,{.actorId=Dq9ActorId(ref(i)),.startNode=node,
                .movementEnabled=true,.worldX=world.x,.worldZ=world.z,
                .battleWorldKnown=true,.battleWorldX=x,.battleWorldY=204,.battleWorldZ=-10240,.battleRadius=3276,
                .baseBattleWorldKnown=true,.baseBattleWorldX=x,.baseBattleWorldY=204,.baseBattleWorldZ=-10240}))return false;
            if(!SetMonsterMembershipProfile(i,0x13)||!SetMonsterPresentationMetadata(i,0x13))return false;
        }
    }
    return true;
}

// One evaluator owns the next draw index. LR tags are for comparison with the
// JPN overlay trace; even the discarded and fixed-range draws are explicit.
struct Turn {
    B::State& s;
    B::CameraContinuation& cam;
    BattleResult* log;
    bool trace;
    Player& hero=s.players[0];
    int chain=0;
    bool defend=false;
    int pos() const { return s.position-1; }
    void mark(int lr) const {
        if(trace)std::cout<<"TRACE RNG consume="<<s.position<<" lr=0x"<<std::hex<<lr<<std::dec<<'\n';
    }
    void skip(int lr) { mark(lr); ++s.position; }
    int roll(int lr,int max=100) {
        mark(lr);
        switch(max){
        case 100:return lcg::getPercent<100>(&s.position);
        case 2:return lcg::getPercent<2>(&s.position);
        case 256:return lcg::getPercent<256>(&s.position);
        default:return lcg::getPercent(&s.position,max);
        }
    }
    float range(int lr,float lo,float hi) { mark(lr);return lcg::floatRand(&s.position,lo,hi); }
    int physical(int atk,int def) {
        const int d=2*atk-def;
        if(d<=0)return 0;
        if(d<=atk/4)return int(range(0x20756e4,0,atk/16.f));
        float v=range(0x2075724,-d/64.f,d/64.f);
        return int(d/4.f+v+range(0x2075738,-1,1));
    }
    void charge(int damage,bool outgoing=false) {
        if(s.charge||s.sleep||!hero.alive()||first(s)<0)return;
        const int r=roll(outgoing?0x21edaf4:0x21ed7a8);
        constexpr int chance[]={0,1,2,4,8,16,32,64,90,90,90};
        if(r<(outgoing?1:chance[std::min(10,damage*10/hero.maxHp)]))s.charge=8;
    }
    void rage(){skip(0x21eb8c8);skip(0x21eb8f0);}
    int select(int i,int& target) {
        if(roll(0x21588ec)==0 && roll(0x2158964)<90){target=i;return B::INACTIVE_ENEMY;}
        const auto& p=s.players[i];
        int v=roll(0x208aca8,256);
        target=0;
        if(i==1) {
            // mons_btl_data2[281], scheme 0. Search lower slots first when
            // a skill is ineligible, without drawing a second random slot.
            static constexpr auto slots=[] {
                std::array<uint8_t,256> table{};
                for(int i=0;i<256;i++)table[i]=(i>=43)+(i>=85)+(i>=128)+(i>=171)+(i>=213);
                return table;
            }();
            const int k=slots[v];
            if(k==4 && !s.sleep && p.mp>=8)return B::LARIHOMA;
            if(k==2 && p.mp>=4 && s.attackDown<2){skip(0x2156874);return B::BLADE_BLUNTER;}
            if(k==1||k==2)for(int slot=2;slot<B::ACTOR_COUNT;slot++)if(!s.players[slot].alive()){target=i;return B::CALL_HELP;}
        } else if(v<68 && p.mp>=24) {
            int candidates[B::ACTOR_COUNT],n=0;
            for(int j=1;j<s.count;j++) if(s.players[j].alive()&&2*s.players[j].hp<s.players[j].maxHp)candidates[n++]=j;
            if(n){target=candidates[roll(0x21ee074,n)];return B::CURESLIME_HEAL;}
        }
        skip(0x2156874);return B::ATTACK_ENEMY;
    }
    void record(int i,int id,int t,int damage,int before,bool crit=false,bool miss=false,bool instantDeath=false) {
        // Same event boundary as the full log, without allocating HP/MP snapshots
        // for speculative turns. IDs are < 256 and damage fits in 16 bits.
        cam.events[cam.records++]=(uint32_t(i)<<24)|(uint32_t(id)<<16)|uint32_t(damage);
        if(!log)return;
        BattleRecord r{s.turn+1,i,id,t,damage,before,pos(),crit,miss,instantDeath};
        for(int j=0;j<s.count;j++){r.hp[j]=s.players[j].hp;r.mp[j]=s.players[j].mp;}
        log->records.push_back(r);
    }
    void deathSpell(int id,int t,int before) {
        const bool group=id==B::ZARAKI;
        // JPN actdata_b: recovery magic 230; resistance byte +0x48 is 50
        // on both species. Interpolation truncates before resistance rounds.
        int minMagic=group?100:50;
        int threshold=(50+(230-minMagic)*50/(999-minMagic)+1)/2;
        bool critical=group&&roll(0x2158584,10000)<100;
        for(int j=1;j<s.count;j++){
            if((j!=t&&!(group&&t>=2&&j>=2))||!s.players[j].alive())continue;
            skip(0x21ec6f8);
            if(!group)critical=roll(0x2158584,10000)<100;
            bool kill=roll(0x2157f58)<threshold||critical;
            if(kill){
                int dummy=physical(hero.atk,s.players[j].def);
                if(critical)skip(0x2075a10);
                if(dummy)skip(0x21e54fc);
                s.players[j].hp=0;
            }
            record(0,id,j,0,before,critical,!kill);before=pos();
        }
        if(critical)for(int j=1;j<s.count;j++)if(s.players[j].alive())rage();
        charge(0,true);
    }
    void strike(int id,int t,int before,int hits) {
        int targets[4]{t},live[B::ACTOR_COUNT],n=0;
        if(id==B::MULTITHRUST){
            for(int j=1;j<s.count;j++)if(s.players[j].alive())live[n++]=j;
            for(int j=0;j<hits;j++)targets[j]=live[roll(0x2155b24,n)];
        }
        bool anyCrit=false;
        for(int j=0;j<hits;j++){
            t=targets[j];
            if(first(s)<0)break;
            skip(0x21ec6f8);
            if(!s.players[t].alive()){
                n=0;
                for(int k=1;k<s.count;k++)if(s.players[k].alive())live[n++]=k;
                t=live[roll(0x2156694,n)];
            }
            auto& p=s.players[t];
            const int rate=id==B::ATTACK_ALLY?(s.bareHands?200:500):id==B::MULTITHRUST?250/hits:id==B::THUNDER_THRUST?0:id==B::VITAL_POINT_THRUST?125:250;
            bool crit=roll(0x2158584,10000)<rate;
            skip(0x21587b0);
            bool miss=roll(0x21586fc)<(t==1?8:0);
            skip(0x2157f58);
            int base=physical(hero.atk,p.def);
            if(id==B::MULTITHRUST||id==B::VITAL_POINT_THRUST)base/=2;
            if(id==B::MERCURIAL_THRUST)base=base*3/4;
            float critical=0;
            if(id==B::THUNDER_THRUST){
                crit=!roll(0x21d9f48,2);
                if(crit)critical=s.baseAtk()*range(0x21d9f6c,.95f,1.05f);
                else miss=true;
            } else if(crit)critical=hits>1||id==B::MERCURIAL_THRUST?base*range(0x20759ec,1.5f,2.f):s.baseAtk()*range(0x20759ec,.95f,1.05f);
            constexpr float mul[]={1,1.5f,2.5f,4,6};
            float boosted=base*mul[s.tension]+5*s.tension;
            if(id==B::THUNDER_THRUST)boosted=int(critical)*mul[s.tension]+5*s.tension;
            int dmg=miss?0:int(crit&&id!=B::THUNDER_THRUST?std::max(critical,boosted*1.2f):boosted);
            if(!miss&&!dmg)dmg=roll(0x21e81a0,2);
            bool fatal=!miss&&id==B::VITAL_POINT_THRUST&&roll(0x21e4f04)<7;
            const int hp=p.hp;
            p.hp=fatal?0:std::max(0,hp-dmg);
            if(dmg){
                if(p.hp && ((2*hp>=p.maxHp&&2*p.hp<p.maxHp)||(4*hp>=p.maxHp&&4*p.hp<p.maxHp)))rage();
                skip(0x2158ac4);skip(0x21e54fc);
            }
            anyCrit|=crit;
            record(0,id,t,dmg,before,crit,miss,fatal);before=pos();
        }
        if(anyCrit)for(int j=1;j<s.count;j++)if(s.players[j].alive())rage();
        s.tension=0;charge(0,true);
    }
    void act(int i,B::Command cmd){
        auto& p=s.players[i];int before=pos(),t=0;
        int id=i?select(i,t):cmd.action;
        // A faster hit can wake a hero who had no queued command. There
        // is then no action record and no 02159b10 draw for the hero.
        if(!i&&!s.sleep&&(id==B::TURN_SKIPPED||id==B::SLEEPING||id==B::CURE_SLEEPING))return;
        const int wake=roll(0x2159b10);
        if(!i){
            if(s.sleep){
                constexpr int pct[]={0,0,38,63,88,100};
                if(wake<pct[s.sleep]){s.sleep=0;id=B::CURE_SLEEPING;}
                else{id=B::SLEEPING;++s.sleep;}
            }else if(id!=B::DEFENCE&&id!=B::PSYCHE_UP_ALLY){
                t=cmd.target<1?first(s):cmd.target;
            }
        }
        int k=cam.count++;cam.actions[k]=id;cam.actors[k]=ref(i);cam.targets[k]=ref(t);
        p.mp-=B::MpCost(id);
        int hits=3+roll(0x216139c,2);skip(0x21613b0);
        if(id!=B::ATTACK_ENEMY)chain=0;
        if(id==B::ZAKI||id==B::ZARAKI){
            deathSpell(id,t,before);
        }else if(!i && t){
            strike(id,t,before,id==B::MULTITHRUST?hits:1);
        }else{
            const bool melee=id==B::ATTACK_ENEMY||id==B::BLADE_BLUNTER;
            int dmg=0;bool miss=false;
            if(id==B::LARIHOMA){skip(0x2158584);skip(0x21ec6f8);}
            else {skip(0x21ec6f8);skip(0x2158584);}
            if(melee&&!s.sleep)miss=roll(0x21587b0)<2||roll(0x21586fc)<7;
            int hit=roll(0x2157f58);
            if(melee){
                int base=physical(p.atk,hero.def);
                if(!miss){
                    bool rescue=!base;
                    if(rescue)base=roll(0x21e81a0,2);
                    constexpr int combos[]={10,12,15,20};
                    dmg=base*combos[std::min(chain,3)]/10;
                    if(id==B::ATTACK_ENEMY)chain=base?chain+1:0;
                    if(s.tension==4)dmg/=2;
                    if(defend&&!s.sleep&&!rescue)dmg/=2;
                    if(dmg){
                        if(id==B::BLADE_BLUNTER){
                            skip(0x21e37a4); // combat+0x4f = 100
                            s.attackDown=std::min(2,s.attackDown+1);s.recalc();s.attackTimer=6;
                        }
                        skip(0x2158ac4);s.sleep=0;skip(0x21e54fc);
                    }
                    hero.hp=std::max(0,hero.hp-dmg);
                }else chain=0;
                charge(dmg);
            } else if(id==B::LARIHOMA){
                if(hit<38){
                    if(physical(p.atk,hero.def))skip(0x21e54fc);
                    if(s.tension<4){s.sleep=1;s.tension=0;s.charge=0;}
                }else miss=true;
                charge(0);
            } else if(id==B::CALL_HELP){
                physical(p.atk,p.def);
                int hp=int(165*range(0x2049778,.8f,1.f)+.5f);
                int slot=2;while(slot<s.count&&s.players[slot].alive())++slot;
                cam.joined=slot;s.players[slot]={hp,hp,120,158,172,143};s.count=std::max(s.count,slot+1);
            } else if(id==B::CURESLIME_HEAL){
                skip(0x21e88d8);skip(0x21e54fc);s.players[t].hp=s.players[t].maxHp;
            } else {
                auto dummy=physical(i?p.atk:s.baseAtk(),p.def);
                if(id==B::PSYCHE_UP_ALLY){if(s.tension<3||(s.tension==3&&!roll(0x2087fb4,2)))s.tension=std::min(4,s.tension+1);}
                else if(dummy)skip(0x21e54fc);
                if(!i && id!=B::SLEEPING && id!=B::CURE_SLEEPING){charge(0);charge(0,true);}
            }
            record(i,id,t,dmg,before,false,miss);
        }
        s.heroDead=!hero.alive();s.finished=s.heroDead||first(s)<0;
        if(!s.finished){
            skip(0x2159d40);
            // +6e counts the affected character's actions, including 503;
            // after expiry +91 selects the four post-action recovery rolls.
            if(!i&&s.attackDown&&--s.attackTimer<=0){
                constexpr int thresholds[]={63,75,88,100};
                if(roll(0x215a804)<thresholds[std::min(3,-s.attackTimer)]){
                    s.attackTimer=s.attackDown=0;s.recalc();
                    cam.childCounts[k]=1;cam.childIds[k]=metadata::kAttackRecoveryPresentationChildActionId;
                }
            }
        }
        if(log)log->records.back().rngAfter=pos();
    }
    void run(B::Command cmd){
        defend=!s.sleep&&cmd.action==B::DEFENCE;
        struct Speed{int actor;float value;};
        Speed q[B::ACTOR_COUNT];int n=0;
        for(int j=0;j<s.count;j++)if(s.players[j].alive()){
            float sp=s.players[j].speed*range(0x215efac,.51f,1.f);
            if(!j&&cmd.action==B::MERCURIAL_THRUST)sp+=1000;
            int k=n++;while(k>0&&q[k-1].value<sp){q[k]=q[k-1];--k;}q[k]={j,sp};
        }
        for(int j=1;j<n;j++)skip(0x2160d64);
        for(int j=0;j<n&&!s.finished;j++)if(s.players[q[j].actor].alive())act(q[j].actor,cmd);
        if(!s.finished)skip(0x215962c);
        if(s.charge)--s.charge;
    }
};
}

void B::ResetTurnProcessed() noexcept {processed=0;}
uint64_t B::getTurnProcessed() noexcept {return processed;}
int B::RawActorId(int actor) noexcept {return actor?191+actor:0;}
const char* B::getActorName(int i) noexcept {return !i?"Hero":i==1?"KillerArmor":"Cureslime";}
const char* B::getActionName(int id) noexcept {
    switch(id){
    case ATTACK_ENEMY:case ATTACK_ALLY:return "Attack";
    case DEFENCE:return "Defend";case PSYCHE_UP_ALLY:return "PsycheUp";
    case MULTITHRUST:return "Multithrust";case THUNDER_THRUST:return "ThunderThrust";
    case MERCURIAL_THRUST:return "MercurialThrust";case BEAST_THRUST:return "BeastThrust";
    case ZAKI:return "Zaki";case ZARAKI:return "Zaraki";case VITAL_POINT_THRUST:return "VitalPointThrust";
    case LARIHOMA:return "Kasnooze";case BLADE_BLUNTER:return "BladeBlunter";
    case CALL_HELP:return "CallCureslime";case CURESLIME_HEAL:return "Fullheal";
    case SLEEPING:return "Asleep";case CURE_SLEEPING:return "Wake";case INACTIVE_ENEMY:return "Charmed";
    default:return "Unsupported";}
}
int B::MpCost(int id) noexcept {
    switch(id){case VITAL_POINT_THRUST:return 3;case ZAKI:return 5;case ZARAKI:return 10;case MULTITHRUST:case BLADE_BLUNTER:return 4;case THUNDER_THRUST:case LARIHOMA:return 8;case CURESLIME_HEAL:return 24;default:return 0;}
}
bool B::InitializeBattle(State& s,int start){
    if(start<1||start>=6500)return false;
    s={};s.position=start;
    s.players[0]={297,297,158,306,278,184};s.players[1]={454,454,32,172,220,117};
    const CameraPresentationActor a[]={
        {.actor=ref(0),.worldY=12868,.worldZ=18432,.presentationFlags=2,.membershipKind=CameraMembershipKind::player,
         .membershipKeyA=0x3382,.membershipKeyB=0x5021,.battleWorldKnown=true,.battleWorldY=204,.battleWorldZ=10240,.battleRadius=4096},
        {.actor=ref(1),.worldZ=-18432,.membershipKind=CameraMembershipKind::monster,.membershipKeyA=0x79,.battleMonsterId=0x12a,
         .battleWorldKnown=true,.battleWorldY=204,.battleWorldZ=-10240,.battleRadius=6960}};
    camera::BindRuntimeState(&s.cameraRuntime);bool ok=camera::ResetBattle(a,2);camera::UnbindRuntimeState();return ok;
}
bool B::IsHeroCommandSelectable(const State& s,Command c) noexcept {
    if(s.finished||s.position>=6500)return false;
    if(c.bareHands&&c.action!=ATTACK_ALLY&&c.action!=DEFENCE&&c.action!=PSYCHE_UP_ALLY&&c.action!=ZAKI&&c.action!=ZARAKI)return false;
    if(s.sleep)return c.action==TURN_SKIPPED||c.action==SLEEPING||c.action==CURE_SLEEPING;
    if(s.players[0].mp<MpCost(c.action))return false;
    switch(c.action){
    case MULTITHRUST:case PSYCHE_UP_ALLY:case DEFENCE:return c.target<0;
    case ATTACK_ALLY:case BEAST_THRUST:case MERCURIAL_THRUST:case THUNDER_THRUST:
    case ZAKI:case ZARAKI:case VITAL_POINT_THRUST:
        return c.target<0||(c.target>0&&c.target<s.count&&s.players[c.target].alive());
    default:return false;}
}
bool B::PrepareTurn(State& s,Command c,CameraContinuation& cam,BattleResult* r,bool trace){
    if(!IsHeroCommandSelectable(s,c))return false;
    if(!s.sleep&&c.bareHands!=s.bareHands){
        auto profile=ResolvePlayerProfileFromEquipment(0x3382,c.bareHands?0xffff:0x5021);
        if(profile==kInvalidMembershipProfile)return false;
        s.cameraRuntime.presentationMembershipProfiles[0]=profile;
        s.bareHands=c.bareHands;s.recalc();
    }
    cam={};Turn{s,cam,r,trace}.run(c);++processed;return true;
}
bool B::CompleteCamera(State& s,const CameraContinuation& cam,int slot,bool flag,bool trace){
    if(slot>=s.cameraRuntime.presentationActorCount)return false;
    camera::SetBranchChoice(slot,flag);camera::BindRuntimeState(&s.cameraRuntime);
    camera::Main(&s.position,cam.actions.data(),cam.actors.data(),cam.targets.data(),cam.childCounts.data(),cam.childIds.data(),cam.count,&s.nowState,false,false,trace);
    const bool ok=!camera::BranchPending()&&(cam.joined<0||spawnCamera(cam.joined))
        &&ApplyTurnEndGlobalPresentationRecenter();
    camera::UnbindRuntimeState();if(ok)++s.turn;return ok;
}
bool B::StepBattle(State& s,Command c,BattleResult* r,bool trace){
    CameraContinuation cam;if(!PrepareTurn(s,c,cam,r,trace))return false;
    if(c.cameraActor<0)return CompleteCamera(s,cam,-1,false,trace);
    camera::ScopedRow4Search search;return CompleteCamera(s,cam,c.cameraActor,c.cameraParam5,trace);
}
