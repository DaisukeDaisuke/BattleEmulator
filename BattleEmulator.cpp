#include "BattleEmulator.h"
#include "lcg.h"
#include <algorithm>
#include <cmath>
#include <iostream>

namespace {
using B = BattleEmulator;
using CharmAilment = Player::CharmAilment;
using namespace dq9::freecam::fast;
thread_local uint64_t processed;
constexpr BattleActorRef ref(int i) {
    return i ? BattleActorRef{BattleActorSide::enemy, uint8_t(i-1)} : BattleActorRef{BattleActorSide::ally,0};
}
int first(const B::CombatState& s) {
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
    B::CombatState& s;
    B::CameraContinuation& cam;
    BattleResult* log;
    bool trace;
    Player& hero=s.players[0];
    int chain=0;
    int guardDivisor=1;
    bool commandCancelled=false;
    int pos() const { return s.position-1; }
    void mark(int lr,int offset=0) const {
        if(trace)std::cout<<"TRACE RNG consume="<<s.position+offset<<" lr=0x"<<std::hex<<lr<<std::dec<<'\n';
    }
    void skip(int lr) { mark(lr); ++s.position; }
    template<int Max=100>
    int roll(int lr) { mark(lr);return lcg::getPercent<Max>(&s.position); }
    int pick(int lr,int count) {
        if(count==1){skip(lr);return 0;}
        if(count==2)return roll<2>(lr);
        mark(lr);return lcg::getPercent(&s.position,count);
    }
    template<int Lo,int Hi,int Den>
    float range(int lr) { mark(lr);return lcg::floatRand<Lo,Hi,Den>(&s.position); }
    int physical(int atk,int def) {
        const int d=2*atk-def;
        if(d<=0)return 0;
        if(d<=atk/4){mark(0x20756e4);return int(lcg::floatRand(&s.position,0,atk/16.f));}
        mark(0x2075724);mark(0x2075738,1);
        const auto rolls=lcg::attackRolls(&s.position);
        return random_scale::attackDamage(float(d),rolls.spreadUnit,rolls.attack);
    }
    void charge(int damage,bool outgoing=false) {
        if(s.charge||s.sleep||!hero.alive()||first(s)<0)return;
        const int r=roll(outgoing?0x21edaf4:0x21ed7a8);
        constexpr int chance[]={0,1,2,4,8,16,32,64,90,90,90};
        if(r<(outgoing?1:chance[std::min(10,damage*10/hero.maxHp)]))s.charge=8;
    }
    void rage(int target,bool healing=false){
        const int r=roll(0x21eb8c8);
        if(target==1&&s.armorRage)return;
        const int duration=2+roll<3>(0x21eb8f0);
        if(healing&&target==1&&r<25)s.armorRage=duration;
    }
    void rageAll(bool healing=false){
        for(int j=1;j<s.count;j++)if(s.players[j].alive())rage(j,healing);
    }
    int selectAI(int i,int& target) {
        const auto& p=s.players[i];
        int v=roll<256>(0x208aca8);
        target=0;
        if(i==1) {
            // mons_btl_data2[281], scheme 0. Search lower slots first when
            // a skill is ineligible, without drawing a second random slot.
            static constexpr auto slots=[] {
                std::array<uint8_t,256> table{};
                for(int i=0;i<256;i++)table[i]=(i>=43)+(i>=85)+(i>=128)+(i>=171)+(i>=213);
                return table;
            }();
            // Ordinary hits are excluded once Scala makes the physical
            // base nonpositive. Blade Blunter is still a valid debuff.
            const bool attack=2*p.atk>hero.def;
            auto eligible=[&](int slot){
                if(slot==4)return !s.sleep&&!s.mirror&&p.mp>=8;
                if(slot==2)return p.mp>=4&&s.attackLevel>-2;
                if(slot==1){
                    for(int j=2;j<B::ACTOR_COUNT;j++)if(!s.players[j].alive())return true;
                    return false;
                }
                return attack;
            };
            int k=slots[v];
            while(k>=0&&!eligible(k))--k;
            if(k<0){
                k=slots[v]+1;
                while(k<6&&!eligible(k))++k;
            }
            if(k==4)return B::LARIHOMA;
            if(k==1){target=i;return B::CALL_HELP;}
            if(!s.armorRage)skip(0x2156874); // rage locks the target
            return k==2?B::BLADE_BLUNTER:B::ATTACK_ENEMY;
        } else if((v<68||2*p.atk<=hero.def) && p.mp>=24) {
            int candidates[B::ACTOR_COUNT],n=0;
            for(int j=1;j<s.count;j++) if(s.players[j].alive()&&2*s.players[j].hp<s.players[j].maxHp)candidates[n++]=j;
            if(n){target=candidates[pick(0x21ee074,n)];return B::CURESLIME_HEAL;}
        }
        skip(0x2156874);
        // With no effective move, the slime resolves fallback attack 002
        // after a separate hit-count probe. Both attacks display as 1.
        if(2*p.atk<=hero.def){skip(0x216139c);skip(0x21613b0);}
        return B::ATTACK_ENEMY;
    }
    int select(int i,int& target) {
        auto& p=s.players[i];
        // JPN 02158dfc: paralysis blocks the charm check, confusion does not.
        // Both monsters have AI timing 2 (mons_btl_data2 +0x10 bits 3..4):
        // unless charmed, select the move AND target before overriding them.
        const bool charmed=p.charmAilment!=CharmAilment::Paralysis&&roll(0x21588ec)==0;
        const int effect=charmed?roll(0x2158964):0;
        const int move=charmed?B::INACTIVE_ENEMY:selectAI(i,target);
        const bool canRecover=p.charmAilment!=CharmAilment::None&&p.charmTurns<=0;
        // 02159abc: the old status gets its recovery check before action 503
        // can apply a new one. Strict > against .625, .75, .875, 1.0.
        if(canRecover){
            constexpr int thresholds[]={63,75,88,100};
            if(roll(0x2159b10)<thresholds[-p.charmTurns]){
                target=i;
                const bool paralyzed=p.charmAilment==CharmAilment::Paralysis;
                p.setCharmAilment(CharmAilment::None);
                return paralyzed?B::CURE_PARALYSIS:B::CURE_CONFUSION;
            }
            --p.charmTurns;
        }else skip(0x2159b10);
        if(!charmed&&p.charmAilment==CharmAilment::None)return move;
        target=i;
        if(charmed){
            // 02183b58: both species pass the resistance gates, no extra roll.
            if(effect>=95)p.setCharmAilment(CharmAilment::Confusion);
            else if(effect>=90)p.setCharmAilment(CharmAilment::Paralysis);
            return B::INACTIVE_ENEMY;
        }
        if(p.charmAilment==CharmAilment::Paralysis)return B::PARALYSIS;
        // 02160dfc always draws, even if there is no other living enemy.
        if(roll<2>(0x2160e14)==0){
            int others[B::ACTOR_COUNT],n=0;
            for(int j=1;j<s.count;j++)if(j!=i&&s.players[j].alive())others[n++]=j;
            if(n){target=others[pick(0x21555a4,n)];return B::CONFUSION_PARTY_ATTACK;}
        }
        // Scripted enemy table: failed call (394), not party flee (396).
        constexpr int actions[]={B::CONFUSION_CANT_DECIDE,B::CONFUSION_TO_PARALYSIS,
                                 B::CONFUSION_FAILED_ATTACK,B::CONFUSION_FAILED_CALL};
        return actions[roll<4>(0x2160f10)];
    }
    void record(int i,int id,int t,int damage,int before,bool crit=false,bool miss=false,bool instantDeath=false) {
        // Same event boundary as the full log, without allocating HP/MP snapshots
        // for speculative turns. IDs are < 256 and damage fits in 16 bits.
        cam.hitTargets[cam.records]=uint8_t(t);
        cam.instantDeath|=instantDeath; // Only the single-hit Vital Point Thrust sets this.
        cam.events[cam.records++]={uint16_t(damage),uint8_t(i),uint8_t(id)};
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
        bool critical=group&&roll<10000>(0x2158584)<100;
        for(int j=1;j<s.count;j++){
            if((j!=t&&!(group&&t>=2&&j>=2))||!s.players[j].alive())continue;
            skip(0x21ec6f8);
            if(!group)critical=roll<10000>(0x2158584)<100;
            bool kill=roll(0x2157f58)<threshold||critical;
            if(kill){
                int dummy=physical(hero.atk,s.players[j].def);
                if(critical)skip(0x2075a10);
                if(dummy)skip(0x21e54fc);
                s.players[j].hp=0;
            }
            record(0,id,j,0,before,critical,!kill);before=pos();
        }
        if(critical)rageAll();
        charge(0,true);
    }
    bool enemyBlocks(int t){
        if(s.players[t].charmAilment==CharmAilment::Paralysis)return false;
        skip(0x21587b0);
        return roll(0x21586fc)<(t==1?8:0);
    }
    void damageEnemy(int t,int dmg,bool fatal,bool byHero){
        auto& p=s.players[t];
        const int hp=p.hp;
        p.hp=fatal?0:std::max(0,hp-dmg);
        if(!dmg)return;
        if(byHero&&p.hp&&((2*hp>=p.maxHp&&2*p.hp<p.maxHp)||(4*hp>=p.maxHp&&4*p.hp<p.maxHp)))rage(t);
        if(roll(0x2158ac4)<25&&p.charmAilment==CharmAilment::Confusion)
            p.setCharmAilment(CharmAilment::None);
        skip(0x21e54fc);
    }
    void strike(int id,int t,int before,int hits) {
        int targets[4]{t},live[B::ACTOR_COUNT],n=0;
        if(id==B::MULTITHRUST){
            for(int j=1;j<s.count;j++)if(s.players[j].alive())live[n++]=j;
            for(int j=0;j<hits;j++)targets[j]=live[pick(0x2155b24,n)];
        }
        bool anyCrit=false;
        for(int j=0;j<hits;j++){
            t=targets[j];
            if(first(s)<0)break;
            skip(0x21ec6f8);
            if(!s.players[t].alive()){
                n=0;
                for(int k=1;k<s.count;k++)if(s.players[k].alive())live[n++]=k;
                t=live[pick(0x2156694,n)];
            }
            auto& p=s.players[t];
            const int rate=id==B::ATTACK_ALLY?(s.bareHands?200:500):id==B::MULTITHRUST?250/hits:id==B::THUNDER_THRUST?0:id==B::VITAL_POINT_THRUST?125:250;
            bool crit=roll<10000>(0x2158584)<rate;
            bool miss=enemyBlocks(t);
            skip(0x2157f58);
            int base=physical(hero.atk,p.def);
            if(id==B::MULTITHRUST||id==B::VITAL_POINT_THRUST)base/=2;
            if(id==B::MERCURIAL_THRUST)base=base*3/4;
            float critical=0;
            if(id==B::THUNDER_THRUST){
                crit=!roll<2>(0x21d9f48);
                if(crit)critical=s.baseAtk()*range<95,105,100>(0x21d9f6c);
                else miss=true;
            } else if(crit)critical=hits>1||id==B::MERCURIAL_THRUST?base*range<15,20,10>(0x20759ec):s.baseAtk()*range<95,105,100>(0x20759ec);
            float boosted=base*B::TENSION_MULTIPLIER[s.tension]+5*s.tension;
            if(id==B::THUNDER_THRUST)boosted=int(critical)*B::TENSION_MULTIPLIER[s.tension]+5*s.tension;
            int dmg=miss?0:int(crit&&id!=B::THUNDER_THRUST?std::max(critical,boosted*1.2f):boosted);
            if(!miss&&!dmg)dmg=roll<2>(0x21e81a0);
            bool fatal=!miss&&id==B::VITAL_POINT_THRUST&&roll(0x21e4f04)<7;
            damageEnemy(t,dmg,fatal,true);
            anyCrit|=crit;
            record(0,id,t,dmg,before,crit,miss,fatal);before=pos();
        }
        if(anyCrit)rageAll();
        if(id==B::THUNDER_THRUST&&s.tension){
            const int k=cam.count-1;
            ++cam.childCounts[k];
            cam.childIds[k]=metadata::kTensionReleasePresentationChildActionId;
        }
        s.tension=0;charge(0,true);
    }
    void changeAttack(int delta){
        int level=std::clamp(s.attackLevel+delta,-2,2);
        if(s.attackLevel==level)return;
        s.attackLevel=level;s.attackTimer=level?6:0;s.recalc();
    }
    void changeDefense(int delta){
        int level=std::clamp(s.defenseLevel+delta,-2,2);
        if(s.defenseLevel==level)return;
        s.defenseLevel=level;s.defenseTimer=level?7:0;s.recalc();
    }
    void support(int id,int before){
        const bool variable=id==B::HEAL||id==B::MIDHEAL||id==B::MORE_HEAL;
        const bool spell=variable||id==B::FULLHEAL;
        bool crit=false;
        if(id==B::GOSPEL_SONG){skip(0x2158584);skip(0x21ec6f8);}
        else {
            skip(0x21ec6f8);
            if(variable)crit=roll<10000>(0x2158584)<100;
            else skip(0x2158584);
        }
        skip(0x2157f58);
        int heal=0;
        if(variable){
            // JPN recovery magic 230. Truncate the base plus spread before
            // applying tension or the critical multiplier.
            int base=id==B::HEAL?int(58+range<-5,5,1>(0x21e8784)):
                     id==B::MIDHEAL?int(116+range<-10,10,1>(0x21e8784)):
                                     int(200+range<-20,20,1>(0x21e8784));
            float boosted=base*B::TENSION_MULTIPLIER[s.tension]+5*s.tension;
            if(crit)boosted=std::max(boosted*1.2f,base*range<15,20,10>(0x2075a10));
            heal=int(boosted);s.tension=0;
            skip(0x21e54fc);
        }else if(id==B::SPECIAL_MEDICINE){
            skip(0x21e87c8); // fixed range [105,105] still draws
            heal=int(105+range<-15,15,1>(0x21e8808));skip(0x21e54fc);
        }else{
            int dummy=physical(s.baseAtk(),hero.def);
            if(!dummy)dummy=roll<2>(0x21e81a0);
            if(id==B::DOUBLE_UP)skip(0x21e3e7c);
            if(dummy)skip(0x21e54fc);
            switch(id){
            case B::BUFF:changeDefense(1);break;
            case B::DOUBLE_UP:changeAttack(2);changeDefense(-1);break;
            case B::MAGIC_MIRROR:s.mirror=true;s.mirrorTimer=6;break;
            case B::FULLHEAL:heal=hero.maxHp;break;
            case B::GOSPEL_SONG:
                heal=std::max(75,(hero.maxHp*2+2)/5);
                if(s.attackLevel<0)changeAttack(-s.attackLevel);
                if(s.defenseLevel<0)changeDefense(-s.defenseLevel);
                s.charge=0;break;
            }
        }
        const int recovered=std::min(heal,hero.maxHp-hero.hp);
        hero.hp+=recovered;
        if(id!=B::GOSPEL_SONG){
            charge(0);
            if(spell)rageAll(true);
            if(crit)rageAll();
            charge(0,true);
        }
        record(0,id,0,0,before,crit);
        if(log)log->records.back().recovered=recovered;
    }
    void postHero(int k){
        // The actor's own actions (including sleep) tick durations. Zero
        // is the first recovery check, then -1..-3 are the retries.
        auto expires=[&](int& timer,int lr){
            if(--timer>0)return false;
            constexpr int thresholds[]={63,75,88,100};
            if(roll(lr)>=thresholds[std::min(3,-timer)])return false;
            timer=0;return true;
        };
        // Mirror expiration leaves the hero's approach intact here. A
        // synthetic 944 cleanup would suppress the next slime's forced shot.
        if(s.mirror&&expires(s.mirrorTimer,0x215a050))s.mirror=false;
        auto recover=[&](int& level,int& timer,int lr,uint16_t child){
            if(!level||!expires(timer,lr))return;
            level=0;s.recalc();++cam.childCounts[k];cam.childIds[k]=child;
        };
        recover(s.attackLevel,s.attackTimer,0x215a804,metadata::kAttackRecoveryPresentationChildActionId);
        recover(s.defenseLevel,s.defenseTimer,0x215a8a8,metadata::kDefenseRecoveryPresentationChildActionId);
    }
    void act(int i,B::Command cmd){
        // This event battle blocks escape. Initiative still includes the
        // hero, but there is no hero action, post-action tick or camera row.
        if(!i&&cmd.action==B::FLEE_ALLY)return;
        auto& p=s.players[i];int before=pos(),t=0;
        int id=i?select(i,t):cmd.action;
        // A faster hit can wake a hero who had no queued command. There
        // is then no action record and no 02159b10 draw for the hero.
        if(!i&&!s.sleep&&(commandCancelled||id==B::TURN_SKIPPED||id==B::SLEEPING||id==B::CURE_SLEEPING))return;
        if(!i){
            if(s.sleep){
                constexpr int pct[]={0,0,38,63,88,100};
                if(roll(0x2159b10)<pct[s.sleep]){s.sleep=0;id=B::CURE_SLEEPING;}
                else{id=B::SLEEPING;++s.sleep;}
            }else{
                skip(0x2159b10);
                if(!B::SelfCommand(id))t=cmd.target<1?first(s):cmd.target;
            }
        }
        int k=cam.count++;cam.actions[k]=id;cam.actors[k]=ref(i);cam.targets[k]=ref(t);
        p.mp-=B::MpCost(id);
        int hits=1;
        if(id==B::MULTITHRUST)hits=3+roll<2>(0x216139c);
        else skip(0x216139c);
        skip(0x21613b0);
        if(id!=B::ATTACK_ENEMY)chain=0;
        if(id==B::ZAKI||id==B::ZARAKI){
            deathSpell(id,t,before);
        }else if(!i && t){
            strike(id,t,before,hits);
        }else if(!i&&B::SelfCommand(id)&&id!=B::PSYCHE_UP_ALLY){
            support(id,before);
        }else{
            const bool melee=id==B::ATTACK_ENEMY||id==B::BLADE_BLUNTER;
            int dmg=0;bool miss=false;
            if(id==B::LARIHOMA){skip(0x2158584);skip(0x21ec6f8);}
            else {skip(0x21ec6f8);skip(0x2158584);}
            if(id==B::CONFUSION_PARTY_ATTACK)miss=enemyBlocks(t);
            else if(melee&&!s.sleep)miss=roll(0x21587b0)<2||roll(0x21586fc)<7;
            int hit=0;
            if(id==B::LARIHOMA)hit=roll(0x2157f58);
            else skip(0x2157f58);
            if(id==B::CONFUSION_PARTY_ATTACK){
                const int base=physical(p.atk,s.players[t].def);
                if(!miss)dmg=base?base:roll<2>(0x21e81a0);
                damageEnemy(t,dmg,false,false);
            }else if(melee){
                int base=physical(p.atk,hero.def);
                if(!miss){
                    bool rescue=!base;
                    if(rescue)base=roll<2>(0x21e81a0);
                    constexpr int combos[]={10,12,15,20};
                    dmg=base*combos[std::min(chain,3)]/10;
                    if(id==B::ATTACK_ENEMY)chain=base?chain+1:0;
                    if(s.tension==4)dmg/=2;
                    if(!s.sleep&&!rescue)dmg/=guardDivisor;
                    if(dmg){
                        if(id==B::BLADE_BLUNTER){
                            skip(0x21e37a4); // combat+0x4f = 100
                            changeAttack(-1);
                        }
                        skip(0x2158ac4);s.sleep=0;skip(0x21e54fc);
                    }
                    hero.hp=std::max(0,hero.hp-dmg);
                }else chain=0;
                charge(dmg);
            } else if(id==B::LARIHOMA){
                if(hit<38){
                    if(physical(p.atk,hero.def))skip(0x21e54fc);
                    if(s.tension<4){s.sleep=1;s.tension=0;s.charge=0;commandCancelled=true;}
                }else miss=true;
                charge(0);
            } else if(id==B::CALL_HELP){
                physical(p.atk,p.def);
                int hp=int(165*range<8,10,10>(0x2049778)+.5f);
                int slot=2;while(slot<s.count&&s.players[slot].alive())++slot;
                cam.joined=slot;s.players[slot]={hp,hp,120,158,172,143};s.count=std::max(s.count,slot+1);
            } else if(id==B::CURESLIME_HEAL){
                skip(0x21e88d8);skip(0x21e54fc);s.players[t].hp=s.players[t].maxHp;
            } else {
                auto dummy=physical(i?p.atk:s.baseAtk(),p.def);
                if(id==B::PSYCHE_UP_ALLY){if(s.tension<3||(s.tension==3&&!roll<2>(0x2087fb4)))s.tension=std::min(4,s.tension+1);}
                else if(dummy)skip(0x21e54fc);
                // 393: monster success is fixed at 100, attribute 0. Only
                // party casters draw the extra float at 0215816c (02157dc8).
                if(id==B::CONFUSION_TO_PARALYSIS)p.setCharmAilment(CharmAilment::Paralysis);
                // Natural waking (901) clears sleep before both charge checks.
                if(!i){charge(0);charge(0,true);}
            }
            record(i,id,t,dmg,before,false,miss);
        }
        s.heroDead=!hero.alive();s.finished=s.heroDead||first(s)<0;
        if(!s.finished){
            skip(0x2159d40);
            if(!i)postHero(k);
            // 0215b174 ticks the new counter even on the inflicting action.
            else if(p.charmTurns>0)--p.charmTurns;
            if(i==1&&s.armorRage)--s.armorRage;
        }
        if(log)log->records.back().rngAfter=pos();
    }
    void run(B::Command cmd){
        if(!s.sleep)guardDivisor=cmd.action==B::DEFENDING_CHAMPION?10:cmd.action==B::DEFENCE?2:1;
        struct Speed{int actor;float value;};
        Speed q[B::ACTOR_COUNT];int n=0;
        for(int j=0;j<s.count;j++)if(s.players[j].alive()){
            mark(0x215efac);
            float sp=s.players[j].speed*lcg::floatRand051_1(&s.position);
            if(!j&&cmd.action==B::MERCURIAL_THRUST)sp+=1000;
            q[n++]={j,sp};
        }
        // Compare-exchange networks for the usual two to four living actors.
        // The nonadjacent comparisons need an explicit tie break to keep the
        // original slot order. Reinforcements beyond four join the sorted run.
        auto compare=[&](int i,int j){
            auto& a=q[i];auto& b=q[j];
            if(a.value<b.value||(a.value==b.value&&a.actor>b.actor)){
                Speed tmp=a;a=b;b=tmp;
            }
        };
        if(n>=2)compare(0,1);
        if(n==3){compare(1,2);compare(0,1);}
        if(n>=4){
            compare(2,3);compare(0,2);compare(1,3);compare(1,2);
            for(int i=4;i<n;i++){
                Speed next=q[i];int k=i;
                while(k&&q[k-1].value<next.value){q[k]=q[k-1];--k;}
                q[k]=next;
            }
        }
        for(int j=1;j<n;j++)skip(0x2160d64);
        for(int j=0;j<n&&!s.finished;j++){
            int i=q[j].actor;
            if(s.players[i].alive())act(i,cmd);
        }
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
    case HEAL:return "Heal";case MIDHEAL:return "Midheal";case MORE_HEAL:return "Moreheal";
    case FULLHEAL:return "Fullheal";case SPECIAL_MEDICINE:return "SpecialMedicine";
    case BUFF:return "Buff";case DOUBLE_UP:return "DoubleUp";case MAGIC_MIRROR:return "MagicMirror";
    case DEFENDING_CHAMPION:return "DefendingChampion";case GOSPEL_SONG:return "GospelSong";
    case FLEE_ALLY:return "Flee";
    case MULTITHRUST:return "Multithrust";case THUNDER_THRUST:return "ThunderThrust";
    case MERCURIAL_THRUST:return "MercurialThrust";case BEAST_THRUST:return "BeastThrust";
    case ZAKI:return "Zaki";case ZARAKI:return "Zaraki";case VITAL_POINT_THRUST:return "VitalPointThrust";
    case LARIHOMA:return "Kasnooze";case BLADE_BLUNTER:return "BladeBlunter";
    case CALL_HELP:return "CallCureslime";case CURESLIME_HEAL:return "Fullheal";
    case SLEEPING:return "Asleep";case CURE_SLEEPING:return "Wake";case INACTIVE_ENEMY:return "Charmed";
    case PARALYSIS:return "Paralyzed";case CURE_PARALYSIS:return "CureParalysis";
    case CONFUSION_PARTY_ATTACK:return "ConfusionPartyAttack";
    case CONFUSION_CANT_DECIDE:return "ConfusionCantDecide";
    case CONFUSION_TO_PARALYSIS:return "ConfusionToParalysis";
    case CONFUSION_FAILED_ATTACK:return "ConfusionFailedAttack";
    case CONFUSION_FAILED_CALL:return "ConfusionFailedCall";
    case CURE_CONFUSION:return "CureConfusion";
    default:return "Unsupported";}
}
int B::MpCost(int id) noexcept {
    switch(id){
    case HEAL:return 2;
    case VITAL_POINT_THRUST:case BUFF:case DEFENDING_CHAMPION:return 3;
    case MULTITHRUST:case BLADE_BLUNTER:case MIDHEAL:case MAGIC_MIRROR:return 4;
    case ZAKI:return 5;
    case THUNDER_THRUST:case LARIHOMA:case MORE_HEAL:return 8;
    case ZARAKI:return 10;
    case CURESLIME_HEAL:case FULLHEAL:return 24;
    default:return 0;
    }
}
bool B::InitializeBattle(State& s,int start){
    if(start<1||start>=6500)return false;
    s={};s.position=start;
    s.players[0]={297,297,158,SPEAR_ATTACK,278,184};s.players[1]={454,454,32,172,220,117};
    const CameraPresentationActor a[]={
        {.actor=ref(0),.worldY=12868,.worldZ=18432,.presentationFlags=2,.membershipKind=CameraMembershipKind::player,
         .membershipKeyA=0x3382,.membershipKeyB=0x5021,.battleWorldKnown=true,.battleWorldY=204,.battleWorldZ=10240,.battleRadius=4096},
        {.actor=ref(1),.worldZ=-18432,.membershipKind=CameraMembershipKind::monster,.membershipKeyA=0x79,.battleMonsterId=0x12a,
         .battleWorldKnown=true,.battleWorldY=204,.battleWorldZ=-10240,.battleRadius=6960}};
    camera::BindRuntimeState(&s.cameraRuntime);bool ok=camera::ResetBattle(a,2);camera::UnbindRuntimeState();return ok;
}
bool B::IsHeroCommandSelectable(const CombatState& s,Command c) noexcept {
    if(s.finished||s.position>=6500)return false;
    if(s.sleep)return c.action==TURN_SKIPPED||c.action==SLEEPING||c.action==CURE_SLEEPING;
    if(s.players[0].mp<MpCost(c.action))return false;
    if(SelfCommand(c.action))return c.target<0&&(c.action!=GOSPEL_SONG||s.charge>0);
    if(c.action==FLEE_ALLY)return c.target<0;
    if(c.bareHands&&c.action!=ATTACK_ALLY&&c.action!=ZAKI&&c.action!=ZARAKI)return false;
    switch(c.action){
    case MULTITHRUST:return c.target<0;
    case ATTACK_ALLY:case BEAST_THRUST:case MERCURIAL_THRUST:case THUNDER_THRUST:
    case ZAKI:case ZARAKI:case VITAL_POINT_THRUST:
        return c.target<0||(c.target>0&&c.target<s.count&&s.players[c.target].alive());
    default:return false;}
}
bool B::PrepareCombat(CombatState& s,Command c,CameraContinuation& cam,BattleResult* r,bool trace){
    if(!IsHeroCommandSelectable(s,c))return false;
    if(!s.sleep&&c.bareHands!=s.bareHands){s.bareHands=c.bareHands;s.recalc();}
    cam={};Turn{s,cam,r,trace}.run(c);++processed;return true;
}
void B::SyncEquipment(State& s) noexcept {
    constexpr auto spear=ResolvePlayerProfileFromEquipment(0x3382,0x5021);
    constexpr auto bare=ResolvePlayerProfileFromEquipment(0x3382,kNoEquipmentItemId);
    static_assert(spear!=kInvalidMembershipProfile && bare!=kInvalidMembershipProfile);
    s.cameraRuntime.presentationMembershipProfiles[0]=s.bareHands?bare:spear;
}
bool B::PrepareTurn(State& s,Command c,CameraContinuation& cam,BattleResult* r,bool trace){
    bool bare=s.bareHands;
    if(!PrepareCombat(s,c,cam,r,trace))return false;
    if(bare!=s.bareHands)SyncEquipment(s);
    return true;
}
bool B::CompleteCamera(State& s,const CameraContinuation& cam,int slot,bool flag,bool trace){
    if(slot>=s.cameraRuntime.presentationActorCount)return false;
    camera::SetBranchChoice(slot,flag);camera::BindRuntimeState(&s.cameraRuntime);
    const bool summoned=cam.joined>=0;
    camera::Main(&s.position,cam.actions.data(),cam.actors.data(),cam.targets.data(),cam.childCounts.data(),cam.childIds.data(),cam.count,&s.nowState,false,false,trace,summoned);
    const bool ok=!camera::BranchPending()&&(!summoned||(spawnCamera(cam.joined)&&ApplyTurnEndGlobalPresentationRecenter()));
    camera::UnbindRuntimeState();if(ok)++s.turn;return ok;
}
bool B::StepBattle(State& s,Command c,BattleResult* r,bool trace){
    CameraContinuation cam;if(!PrepareTurn(s,c,cam,r,trace))return false;
    if(c.cameraActor<0)return CompleteCamera(s,cam,-1,false,trace);
    camera::ScopedRow4Search search;return CompleteCamera(s,cam,c.cameraActor,c.cameraParam5,trace);
}
