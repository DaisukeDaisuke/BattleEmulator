#include "BattleEmulator.h"
#include "lcg.h"
#include <algorithm>
#include <iostream>
#include <stdexcept>

namespace {
using B = BattleEmulator;
using namespace dq9::freecam::fast;
constexpr BattleActorRef hero{BattleActorSide::ally,0}, liquid{BattleActorSide::enemy,0};
constexpr int body=0x3381, spear=0x5020;

// 58,341 EXP + 40,200 per kill. Only levels at which a menu is reachable.
// Columns are the job table before this save's skill and equipment bonuses.
struct Level {int level, str, speed, def, recovery, hp, mp;};
constexpr Level levels[]{
    {25,56, 87, 57,112,117, 88}, {28,62, 96, 63,123,129, 97},
    {31,68,105, 69,135,142,106}, {33,72,111, 73,143,150,112},
    {34,74,114, 75,147,154,115}, {36,78,120, 79,154,162,122},
    {37,80,123, 81,158,166,125}, {38,82,127, 83,162,170,128},
    {40,85,133, 87,170,179,134}, {41,87,136, 89,174,183,137},
    {42,89,139, 91,178,187,140}, {43,91,142, 93,182,191,143},
    {44,93,145, 95,186,195,146}, {45,95,148, 97,190,199,149},
    {46,97,151, 99,193,203,152}, {47,99,154,101,197,207,155}
};
constexpr auto profiles=[] {
    std::array<B::Stats,48> table{};
    for(auto l:levels) table[l.level]={l.hp+30,l.mp+3,l.str+157,l.def+103,l.speed+30,l.recovery+30};
    return table;
}();
constexpr bool thrust(int a) {
    return a==B::THUNDER_THRUST || a==B::MERCURIAL_THRUST || a==B::MULTITHRUST ||
           a==B::BEAST_THRUST || a==B::VITAL_POINT_THRUST;
}
constexpr int cost(int a) {
    switch(a) {
        case B::ATTACK_ALLY: case B::DEFENCE: case B::MERCURIAL_THRUST: case B::BEAST_THRUST:
        case B::FLEE_ALLY: case B::SPECIAL_MEDICINE: return 0;
        case B::HEAL: return 2;
        case B::BUFF: case B::VITAL_POINT_THRUST: return 3;
        case B::MULTITHRUST: case B::MIDHEAL: case B::INSULATE: return 4;
        case B::ZAKI: return 5;
        case B::MORE_HEAL: case B::THUNDER_THRUST: return 8;
        case B::ZARAKI: return 10;
        case B::FULLHEAL: return 24;
        default: return -1;
    }
}
constexpr bool offensive(int a) {
    return a==B::ATTACK_ALLY || thrust(a) || a==B::ZAKI || a==B::ZARAKI || a==B::ATTACK_ENEMY || a==B::IO;
}

struct Resolve {
    B::State& s;
    B::Stats p;
    bool trace;
    int attack() const { return p.attack-(s.bare?135:0); }
    int defense() const { return p.defense*(2+s.scala)/2; }
    void mark(int lr) const {
        if(trace) std::cout<<"C "<<s.position<<" lr=0x"<<std::hex<<lr<<std::dec<<'\n';
    }
    void skip(int lr) { mark(lr); ++s.position; }
    template<int N=100> int roll(int lr) { mark(lr); return lcg::getPercent<N>(&s.position); }
    template<int A,int Z,int D=1> float range(int lr) { mark(lr); return lcg::floatRand<A,Z,D>(&s.position); }
    void targets() { skip(0x216139c); skip(0x21613b0); }
    void rage() { skip(0x21eb8c8); skip(0x21eb8f0); }
    int physical(int atk,int def) {
        const int d=2*atk-def;
        if(d<=0) return 0;
        if(d<=atk/4) return int(range<0,1>(0x20756e4)*(atk/16.f));
        const float spread=range<0,1>(0x2075724);
        return random_scale::attackDamage(float(d),spread,range<-1,1>(0x2075738));
    }
    void charge(bool outgoing,int damage=0) {
        if(s.charge || s.finished()) return;
        constexpr int chance[]{0,1,2,4,8,16,32,64,90,90,90};
        const int rate=outgoing ? 1 : chance[std::min(10,damage*10/p.hp)];
        if(roll(outgoing?0x21edaf4:0x21ed7a8)<rate) s.charge=8;
    }
    int chooseEnemy() {
        // JPN monster 001b, not the alternate 0126. Two escape slots, three
        // normal attacks, one Bang. Only the single-target attack selects a victim.
        int n=roll<256>(0x208aca8);
        int a=n<85?B::FLEE_ENEMY:n<213?B::ATTACK_ENEMY:B::IO;
        if(a==B::ATTACK_ENEMY) skip(0x2156874);
        targets(); skip(0x2160d64);
        return a;
    }
    void enemy(B::Event& e,bool defend) {
        if(roll(0x21588ec)==0 && roll(0x2158964)<90) e.action=B::INACTIVE_ENEMY;
        skip(0x2159b10); targets();
        if(e.action==B::IO) {
            s.enemyMp-=5;
            skip(0x2158584); skip(0x21ec6f8); skip(0x2157f58);
            const int base=int(20+range<-5,5>(0x21e88d8));
            e.damage=base*63/100;
            if(defend) e.damage/=2;
        } else {
            skip(0x21ec6f8); skip(0x2158584);
            if(e.action==B::INACTIVE_ENEMY) return;
            if(e.action==B::FLEE_ENEMY) {
                skip(0x2157f58);
                if(roll<2>(0x21e81a0)) skip(0x21e54fc);
                s.escaped=true;
                return;
            }
            e.missed=roll(0x21587b0)<2 || roll(0x21586fc)<3;
            skip(0x2157f58);
            int base=physical(100,defense());
            if(!e.missed) e.damage=base?base/(defend?2:1):roll<2>(0x21e81a0);
            if(e.damage) skip(0x2158ac4);
        }
        if(e.damage) skip(0x21e54fc);
        s.hp=std::max(0,s.hp-e.damage);
        charge(false,e.damage);
    }
    void strike(B::Event& e,int hits) {
        const int a=e.action;
        if(a==B::MULTITHRUST) for(int j=0;j<hits;j++) skip(0x2155b24);
        const int rate=a==B::ATTACK_ALLY?(s.bare?200:500):a==B::MULTITHRUST?250/hits:
                       a==B::THUNDER_THRUST?0:a==B::VITAL_POINT_THRUST?125:250;
        for(int j=0;j<hits && s.enemyHp;j++) {
            skip(0x21ec6f8);
            bool crit=roll<10000>(0x2158584)<rate;
            const bool miss=roll(0x21587b0)<4;
            if(!miss) skip(0x21586fc);
            skip(0x2157f58);
            // The base calculation still runs before the metal override.
            int base=physical(attack(),256);
            int damage=0;
            if(a==B::THUNDER_THRUST) {
                crit=!roll<2>(0x21d9f48);
                if(crit) damage=int(attack()*range<95,105,100>(0x21d9f6c));
            } else if(crit) {
                if(a==B::MULTITHRUST || a==B::MERCURIAL_THRUST) {
                    base=hits>1?base/2:base*3/4;
                    damage=int(base*range<15,20,10>(0x20759ec));
                } else damage=int(attack()*range<95,105,100>(0x20759ec));
            } else if(!miss) damage=roll<2>(0x21e81a0);
            if(miss) damage=0;
            if(!miss && a==B::VITAL_POINT_THRUST) {
                // JPN 021e4e9c bypasses Death resistance on metal monsters.
                // Integer rolls 0..12 pass the strict 12.5% check.
                e.instantDeath=roll(0x21e4f04)<13 || crit;
            }
            e.critical|=crit;
            if(!e.instantDeath) e.damage+=damage;
            if(!damage) continue;
            const int before=s.enemyHp;
            s.enemyHp=e.instantDeath?0:std::max(0,before-damage);
            if(s.enemyHp && ((2*before>=s.maxEnemyHp && 2*s.enemyHp<s.maxEnemyHp) ||
                             (4*before>=s.maxEnemyHp && 4*s.enemyHp<s.maxEnemyHp))) rage();
            skip(0x2158ac4); skip(0x21e54fc);
        }
        if(e.instantDeath) s.enemyHp=0;
        e.missed=!e.damage && !e.instantDeath;
        if(e.critical && s.enemyHp) rage();
    }
    void support(B::Event& e) {
        const int a=e.action;
        const bool variable=a==B::HEAL || a==B::MIDHEAL || a==B::MORE_HEAL;
        skip(0x21ec6f8);
        e.critical=roll<10000>(0x2158584)<100 && variable;
        skip(0x2157f58);
        int heal=0;
        if(variable) {
            int base;
            if(a==B::HEAL) base=int(35+(p.recovery-50)*125/949+range<-5,5>(0x21e8784));
            else if(a==B::MIDHEAL) base=int(85+(p.recovery-100)*215/899+range<-10,10>(0x21e8784));
            else base=int(185+std::max(0,p.recovery-200)*415/799+range<-20,20>(p.recovery<=200?0x21e8668:0x21e8784));
            heal=e.critical?int(base*range<15,20,10>(0x2075a10)):base;
            skip(0x21e54fc);
        } else if(a==B::SPECIAL_MEDICINE) {
            skip(0x21e87c8); heal=int(105+range<-15,15>(0x21e8808)); skip(0x21e54fc);
        } else {
            if(physical(attack(),defense()) || roll<2>(0x21e81a0)) skip(0x21e54fc);
            if(a==B::BUFF) {s.scala=std::min(2,s.scala+1); s.scalaTurns=7;}
            if(a==B::FULLHEAL) heal=p.hp;
        }
        e.recovered=std::min(heal,p.hp-s.hp);
        s.hp+=e.recovered;
        charge(false);
        if(variable || a==B::FULLHEAL) rage();
        if(e.critical) rage();
    }
    void player(B::Event& e) {
        const int a=e.action;
        s.mp-=cost(a);
        skip(0x2159b10);
        int hits=1;
        if(a==B::MULTITHRUST) {hits=3+roll<2>(0x216139c);skip(0x21613b0);}
        else targets();
        if(a==B::ATTACK_ALLY || thrust(a)) strike(e,hits);
        else if(a==B::ZAKI || a==B::ZARAKI) {
            // Metal immunity returns at 02157f44 before the hit roll.
            if(a==B::ZAKI) skip(0x21ec6f8);
            e.critical=roll<10000>(0x2158584)<100;
            if(a==B::ZARAKI) skip(0x21ec6f8);
            if(e.critical) rage();
        } else support(e);
        charge(true);
    }
};
}

B::Stats B::stats(int level) {
    if(unsigned(level)>=profiles.size() || !profiles[level].hp) throw std::invalid_argument("地図法の到達レベルを指定してください");
    return profiles[level];
}
bool B::State::selectable(int packed) const {
    const int a=packed&~bareMask;
    if(finished() || position<1 || position>6800 || cost(a)<0 || mp<cost(a)) return false;
    if((packed&bareMask) && thrust(a)) return false;
    if((level<31 && a==MORE_HEAL) || (level<34 && a==ZARAKI) || (level<47 && a==FULLHEAL)) return false;
    return true;
}
B::Turn B::prepare(State& s,int packed,bool trace) {
    if(!s.selectable(packed)) throw std::invalid_argument("選択できない行動です");
    const int a=packed&~bareMask;
    s.bare=packed&bareMask;
    Resolve r{s,stats(s.level),trace};
    Turn t;
    const bool pre=s.preemptive;
    s.preemptive=false;
    const float speed=r.p.speed*r.range<51,100,100>(0x215efac);
    t.playerFirst=pre || speed>=179*r.range<51,100,100>(0x215efac) || a==MERCURIAL_THRUST || a==FLEE_ALLY;
    const int choice=pre?NONE:r.chooseEnemy();
    for(int i=0;i<2 && !s.finished();++i) {
        const bool foe=(i==0)!=t.playerFirst;
        if(foe) {
            if(pre) continue;
            t.enemy.action=choice;
            r.enemy(t.enemy,a==DEFENCE);
        } else {
            t.player.action=a;
            if(a==FLEE_ALLY) continue; // failed escape, no player presentation
            r.player(t.player);
        }
        if(s.finished()) break;
        r.skip(0x2159d40);
        if(!foe && s.scala && --s.scalaTurns<=0) {
            constexpr int pct[]{63,75,88,100};
            if(r.roll(0x215a8a8)<pct[-s.scalaTurns]) {
                s.scala=s.scalaTurns=0; t.scalaEnded=true;
            }
        }
    }
    if(!s.finished()) r.skip(0x215962c);
    if(s.charge) --s.charge;
    return t;
}

B::CameraState B::initialCamera() {
    CameraPresentationActor roster[]{
        {.actor=hero,.worldY=12868,.worldZ=18432,.presentationFlags=2,.membershipKind=CameraMembershipKind::player,
         .membershipKeyA=body,.membershipKeyB=spear,.battleWorldKnown=true,.battleWorldY=204,.battleWorldZ=10240,.battleRadius=4096},
        {.actor=liquid,.worldZ=-18432,.membershipKind=CameraMembershipKind::monster,.membershipKeyA=0x1b,.battleMonsterId=0x1b,
         .battleWorldKnown=true,.battleWorldY=204,.battleWorldZ=-10240,.battleRadius=5732}
    };
    if(!camera::ResetBattle(roster,2)) throw std::runtime_error("camera reset failed");
    return {camera::CaptureRuntimeState(),0};
}
bool B::present(State& s,CameraState& view,const Turn& turn,int choice,bool trace) {
    int32_t actions[2]; BattleActorRef actors[2],targets[2];
    uint8_t children[2]{}; uint16_t childIds[2]{};
    int count=0;
    for(int i=0;i<2;++i) {
        const bool foe=(i==0)!=turn.playerFirst;
        const int a=(foe?turn.enemy:turn.player).action;
        if(!a || a==FLEE_ALLY) continue;
        actions[count]=a;
        actors[count]=foe?liquid:hero;
        targets[count]=offensive(a)?(foe?hero:liquid):actors[count];
        if(!foe && turn.scalaEnded) {
            children[count]=1; childIds[count]=metadata::kDefenseRecoveryPresentationChildActionId;
        }
        ++count;
    }
    if(!count) return true;
    constexpr auto armed=ResolvePlayerProfileFromEquipment(body,spear);
    constexpr auto bare=ResolvePlayerProfileFromEquipment(body,kNoEquipmentItemId);
    static_assert(armed!=kInvalidMembershipProfile && bare!=kInvalidMembershipProfile);
    view.runtime.presentationMembershipProfiles[0]=s.bare?bare:armed;
    camera::SetBranchChoice(choice<0?-1:choice/2,choice>=0 && (choice&1));
    camera::BindRuntimeState(&view.runtime);
    camera::Main(&s.position,actions,actors,targets,children,childIds,count,&view.flags,false,false,trace);
    camera::UnbindRuntimeState();
    return !camera::BranchPending();
}
