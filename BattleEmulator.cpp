#include "BattleEmulator.h"
#include "lcg.h"
#include <algorithm>
#include <iostream>
#include <stdexcept>

namespace {
using BE = BattleEmulator;
using namespace dq9::freecam::fast;
constexpr BattleActorRef player{BattleActorSide::ally, 0}, skeleton{BattleActorSide::enemy, 0};

// LR labels are the outermost calls in the JPN C trace. Skips only move the cursor.
struct Draws {
    int& pos;
    bool trace;
    void log(uint32_t lr) const {
        if (trace) std::cout << "TRACE rng lr=0x" << std::hex << lr << std::dec << " consume=" << pos << '\n';
    }
    void skip(uint32_t lr) const { log(lr); ++pos; }
    template<int Max> int roll(uint32_t lr) const {
        log(lr);
        return lcg::getPercent<Max>(&pos);
    }
    template<int Min, int Max, int Scale=1> float range(uint32_t lr) const {
        log(lr);
        return lcg::floatRand<Min,Max,Scale>(&pos);
    }
    void targeting() const { skip(0x0216139c); skip(0x021613b0); }
    int physical(int attack, int defence) const {
        const int base = 2 * attack - defence;
        if (base <= 0) return 0;
        if (base <= attack / 4) return int(range<0,1>(0x020756e4) * (attack / 16.f));
        const float spread = range<0,1>(0x02075724);
        return random_scale::attackDamage(float(base),spread,range<-1,1>(0x02075738));
    }
    void rage(BE::State& s, bool half = false) const {
        const int rollValue = roll<100>(0x021eb8c8);
        if (s.rage) return;
        const int duration = 2 + roll<3>(0x021eb8f0);
        if (half && rollValue < 25) s.rage = duration;
    }
};

BE::Action enemyChoice(const BE::State& s, Draws rng, bool helmReserved = false) {
    // At these levels the flee slots fall back to attack. Only the last
    // 43/256 selects 0x6d, which ignores formation at selection time.
    const bool helm = rng.roll<256>(0x0208aca8) >= 213 && s.defenceDown < 2 && !helmReserved;
    if (!s.rage) rng.skip(0x02156874);
    if (!helm) rng.targeting();
    rng.skip(0x02160d64);
    return helm ? BE::HELM_SPLITTER : BE::ATTACK_ENEMY;
}

void hurtEnemy(BE::State& s, int damage, Draws rng) {
    const int before = s.enemyHp, max = s.maxEnemyHp;
    s.enemyHp = std::max(0, before - damage);
    if (!s.enemyHp) return; // every smaller HP in this band is lethal too
    // Partition only when the hidden max HP changes a threshold decision.
    // Keep the highest band here. Search replays any lower bands separately.
    const int lost = max - s.enemyHp;
    const int lower = (2 * lost <= max) ? 2 * lost :
                      (4 * lost <= 3 * max) ? (4 * lost + 2) / 3 : lost + 1;
    s.minMaxHp = std::max(s.minMaxHp,lower);
    const bool half = 2 * before >= max && 2 * s.enemyHp < max;
    const bool quarter = 4 * before >= max && 4 * s.enemyHp < max;
    if (half || quarter) rng.rage(s,half && !quarter);
}

void act(BE::State& s, BE::Event& event, bool enemy, bool defend, Draws rng,
         BE::State* partner = nullptr, bool combo = false) {
    const auto a = event.action;
    const auto& hero = s.hero();
    const int attack = s.off ? hero.bareAttack : hero.attack;
    if (enemy) rng.skip(0x021588ec);
    rng.skip(0x02159b10);
    rng.targeting();
    rng.skip(0x021ec6f8);
    const int crit = a == BE::ATTACK_ALLY ? 200 : (a == BE::DRAGON_SLASH || a == BE::HEAL) ? 100 : 0;
    event.critical = rng.roll<10000>(0x02158584) < crit;
    const bool physical = enemy || a == BE::ATTACK_ALLY || a == BE::DRAGON_SLASH;
    if (physical) {
        event.evaded = rng.roll<100>(0x021587b0) < 2 && enemy;
        if (!event.evaded) rng.skip(0x021586fc); // leather shield: 0%
    }
    rng.skip(0x02157f58);
    if (physical) {
        int damage = enemy ? rng.physical(48,s.defence()) : rng.physical(attack,40);
        if (event.critical) {
            if (a == BE::ATTACK_ALLY) damage = int(attack * rng.range<95,105,100>(0x020759ec));
            else damage = int(damage * rng.range<15,20,10>(0x02075a10));
        }
        if (event.evaded) damage = 0;
        else if (!damage) damage = rng.roll<2>(0x021e81a0);
        else if (enemy && defend) damage /= 2;
        if (combo) damage = damage * 6 / 5;
        event.damage = damage;
        if (damage) {
            if (a == BE::HELM_SPLITTER) {
                rng.skip(0x021e3e7c); // hero combat+0x50 = 100
                s.defenceDown = std::min(2,s.defenceDown + 1);
                s.defenceTurns = 7;
            }
            if (enemy) s.hp = std::max(0,s.hp - damage);
            else hurtEnemy(s,damage,rng);
            rng.skip(0x02158ac4);
            rng.skip(0x021e54fc);
        }
    } else if (a == BE::DEFENCE) {
        // A self-target dummy hit is calculated but never applied.
        if (rng.physical(attack,s.defence()) || rng.roll<2>(0x021e81a0)) rng.skip(0x021e54fc);
    } else {
        float amount;
        if (a == BE::HEAL) {
            s.mp -= 2;
            amount = 35.f + rng.range<-5,5>(0x021e8668);
            if (event.critical) amount *= rng.range<15,20,10>(0x02075a10);
        } else {
            --s.herbs;
            rng.skip(0x021e87c8);
            amount = 35.f + rng.range<-5,5>(0x021e8808);
        }
        event.damage = int(amount);
        event.recovered = std::min(hero.hp - s.hp,event.damage);
        s.hp += event.recovered;
        event.fullHeal = s.hp == hero.hp;
        rng.skip(0x021e54fc);
        if (a == BE::HEAL) {
            rng.rage(s);
            if (partner) rng.rage(*partner);
        }
    }
    if (event.critical) {
        if (s.enemyHp) rng.rage(s);
        if (partner) rng.rage(*partner);
    }
    if (enemy && s.rage) --s.rage;
    if (!s.hp || (!s.enemyHp && !partner)) return;
    rng.skip(0x02159d40);
    // Like Gerunikku, tick the recipient's own actions, not whole turns.
    if (!enemy && s.defenceDown && --s.defenceTurns <= 0) {
        constexpr int recover[] = {63,75,88,100};
        if (rng.roll<100>(0x0215a8a8) < recover[std::min(-s.defenceTurns,3)]) {
            s.defenceDown = s.defenceTurns = 0;
            event.defenceRecovered = true;
        }
    }
}
}

BattleEmulator::State BattleEmulator::Setup::state() const {
    State s;
    s.level = level;
    s.hp = hp == -1 ? s.hero().startingHp : hp;
    s.mp = mp;
    s.herbs = herbs == -1 ? (level == 6 ? 7 : 6) : herbs;
    s.preemptive = preemptive;
    s.leatherCap = leatherCap;
    if (leatherCap && level != 6) throw std::invalid_argument("leather cap is a Lv6 preset");
    if (enemyHp != -1) s.minMaxHp = s.maxEnemyHp = s.enemyHp = enemyHp;
    if ((level != 6 && level != 7) || s.hp < 1 || s.hp > s.hero().hp || mp < 0 || mp > s.hero().mp ||
        s.herbs < 0 || s.herbs > 8 || s.minMaxHp < minHP || s.maxEnemyHp > maxHP)
        throw std::invalid_argument("invalid level, HP, MP, herbs or enemy HP");
    return s;
}

bool BattleEmulator::State::selectable(Action action, bool bare) const {
    return !finished() && !(bare && action == DRAGON_SLASH) && (action != HEAL || mp >= 2)
        && (action != HERB || herbs > 0) && std::find(commands.begin(),commands.end(),action) != commands.end();
}

BattleEmulator::Turn BattleEmulator::prepare(State& s, Action command, bool trace, bool off) {
    if (!s.selectable(command, off)) throw std::invalid_argument("command unavailable");
    if (s.position < 1 || s.position > 6800) throw std::invalid_argument("C-table exhausted");
    s.off = off;
    Draws rng{s.position,trace};
    Turn t;
    const float speed = s.hero().agility * rng.range<51,100,100>(0x0215efac);
    const bool freeTurn = s.preemptive;
    s.preemptive = false;
    t.playerFirst = freeTurn || speed >= 54 * rng.range<51,100,100>(0x0215efac);
    const auto choice = freeTurn ? NONE : enemyChoice(s,rng);
    if (command == FLEE_ALLY) { t.player.action = command; t.playerFirst = true; }
    for (int i = 0; i < 2 && !s.finished(); ++i) {
        const bool enemy = (i == 0) != t.playerFirst;
        if (enemy ? freeTurn : command == FLEE_ALLY) continue;
        auto& event = enemy ? t.enemy : t.player;
        event.action = enemy ? choice : command;
        act(s,event,enemy,command == DEFENCE,rng);
    }
    if (!s.finished()) rng.skip(0x0215962c);
    return t;
}

BattleEmulator::CameraState BattleEmulator::initialCamera() {
    CameraPresentationActor roster[]{
        {.actor=player, .worldX=0, .worldY=12868, .worldZ=18432, .presentationFlags=2,
         .battleWorldKnown=true, .battleWorldX=0, .battleWorldY=204, .battleWorldZ=10240, .battleRadius=4096},
        {.actor=skeleton, .worldX=0, .worldY=0, .worldZ=-18432, .membershipKind=CameraMembershipKind::monster,
         .membershipKeyA=0x55, .battleMonsterId=0x55, .battleWorldKnown=true, .battleWorldX=0,
         .battleWorldY=204, .battleWorldZ=-10240, .battleRadius=6144}
    };
    if (!camera::ResetBattle(roster, 2)) throw std::runtime_error("cannot initialize camera");
    static_assert(ResolvePlayerProfile(2,1) != kInvalidMembershipProfile);
    ThreadContext().presentationMembershipProfiles[0] = ResolvePlayerProfile(2,1);
    return {camera::CaptureRuntimeState(),0};
}

void BattleEmulator::present(State& s, CameraState& c, const Turn& turn, bool trace, int choice,
                             camera::DrawPlan* plan) {
    camera::SetBranchChoice(choice < 0 ? -1 : choice / 2, (choice & 1) != 0);
    int32_t actions[2];
    uint8_t children[2]{};
    uint16_t childIds[2]{};
    BattleActorRef actors[2], targets[2];
    int count = 0;
    for (int i = 0; i < 2; ++i) {
        const bool enemy = (i == 0) != turn.playerFirst;
        auto action = (enemy ? turn.enemy : turn.player).action;
        if (action == NONE || action == FLEE_ALLY) continue;
        actions[count] = action;
        if (!enemy && turn.player.defenceRecovered) {
            children[count] = 1;
            childIds[count] = metadata::kDefenseRecoveryPresentationChildActionId;
        }
        actors[count] = enemy ? skeleton : player;
        const bool self = action == DEFENCE || action == HEAL || action == HERB;
        targets[count] = self ? actors[count] : enemy ? player : skeleton;
        ++count;
    }
    if (!count) {
        if (plan) plan->count = plan->trailing = 0;
        return;
    }
    static_assert(ResolvePlayerProfile(2,0) != kInvalidMembershipProfile);
    c.runtime.presentationMembershipProfiles[0] = s.off ? ResolvePlayerProfile(2,0) : ResolvePlayerProfile(2,1);
    camera::BindRuntimeState(&c.runtime);
    camera::Main(&s.position, actions, actors, targets, children, childIds, count, &c.flags, false, false, trace, false, plan);
    camera::UnbindRuntimeState();
    if (camera::BranchPending()) throw std::runtime_error("unresolved camera branch");
}

std::string_view BattleEmulator::name(Action action) {
    switch (action) {
        case ATTACK_ENEMY: case ATTACK_ALLY: return "こうげき";
        case HELM_SPLITTER: return "かぶと割り";
        case DEFENCE: return "ぼうぎょ";
        case FLEE_ALLY: return "にげる";
        case HEAL: return "ホイミ";
        case HERB: return "やくそう";
        case DRAGON_SLASH: return "ドラゴン斬り";
        default: return "未行動";
    }
}
