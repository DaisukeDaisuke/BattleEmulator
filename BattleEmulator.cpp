#include "BattleEmulator.h"
#include "lcg.h"
#include <algorithm>
#include <iostream>
#include <stdexcept>

namespace {
using BE = BattleEmulator;
using namespace dq9::freecam::fast;
constexpr BattleActorRef player{BattleActorSide::ally, 0}, slime{BattleActorSide::enemy, 0};

// Ctable_jp.lua counts the outermost random call, not NextRandom's internal LR.
struct Draws {
    int& pos;
    bool trace;
    void log(uint32_t lr) const {
        if (trace) std::cout << "TRACE rng lr=0x" << std::hex << lr << std::dec
                             << " consume=" << pos << '\n';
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
    void rage() const { skip(0x021eb8c8); skip(0x021eb8f0); }
};

BE::Action enemyChoice(Draws rng) {
    // Actor+148 -> +18: [225,225,1,1,1,9]. 020e8dc6: [43,42,43,43,42,43].
    const int slot = rng.roll<256>(0x0208aca8);
    if (slot >= 85) rng.skip(0x02156874);
    rng.targeting();
    rng.skip(0x02160d64);
    return slot < 85 ? BE::FLEE_ENEMY : slot < 213 ? BE::ATTACK_ENEMY : BE::MERA;
}

void charge(BE::State& s, Draws rng, bool incoming, int damage = 0) {
    if (s.charge || s.finished()) return;
    // 021ebb10: only Mera can reach 10% of 75 HP. Outgoing threshold is 1.
    int rate = incoming ? (damage >= 8 ? 1 : 0) : 1;
    if (rng.roll<100>(incoming ? 0x021ed7a8 : 0x021edaf4) < rate) s.charge = 8;
}

void enemyAction(BE::State& s, BE::Event& event, bool defending, Draws rng) {
    if (event.action == BE::FLEE_ENEMY) {
        // A self-target damage calculation is made even for a successful escape.
        if (rng.roll<2>(0x021e81a0)) rng.skip(0x021e54fc);
        s.escaped = true;
        s.enemyHp = 0; // Removed from the roster, not a victory.
        return;
    }
    int damage = 0;
    if (event.action == BE::MERA) {
        const float base = 9.f + rng.range<-2,2>(0x021e88d8);
        damage = static_cast<int>(base * (defending ? 0.5f : 1.f));
    } else if (!event.evaded && !event.guarded) {
        // 2*35 <= 83: CalculatePhysicalDamage consumes nothing. The zero-damage
        // rescue roll remains 0/1 even when the player selected defence.
        damage = rng.roll<2>(0x021e81a0);
    }
    if (!event.guarded && damage > 0) {
        if (event.action == BE::ATTACK_ENEMY) rng.skip(0x02158ac4);
        rng.skip(0x021e54fc);
        event.damage = damage;
        s.hp = std::max(0, s.hp - damage);
    }
    charge(s, rng, true, event.damage);
}

int herbIndex(BE::Action a) {
    return a == BE::HERB ? 0 : a == BE::STRONG_HERB ? 1 : a == BE::SPECIAL_HERB ? 2 : -1;
}
bool herb(BE::Action a) { return herbIndex(a) >= 0; }
bool spellAttack(BE::Action a) { return a == BE::HYADO || a == BE::BAGI; }
int mpCost(BE::Action a) { return a == BE::HEAL ? 2 : spellAttack(a) ? 3 : 0; }

void playerAction(BE::State& s, BE::Event& event, Draws rng) {
    s.mp -= mpCost(event.action);
    if (event.action == BE::HEAL || herb(event.action)) {
        float amount;
        if (event.action == BE::HEAL) {
            amount = 35.f + rng.range<-5,5>(0x021e8668);
            if (event.critical) amount *= rng.range<15,20,10>(0x02075a10);
        } else {
            const int item = herbIndex(event.action);
            --s.herbs[item];
            rng.skip(0x021e87c8); // equal endpoints still advance C
            if (item == 0) amount = 35.f + rng.range<-5,5>(0x021e8808);
            else if (item == 1) amount = 50.f + rng.range<-10,10>(0x021e8808);
            else amount = 105.f + rng.range<-15,15>(0x021e8808);
        }
        event.damage = int(amount); // displayed recovery before max-HP clipping
        s.hp = std::min(BE::hero.hp, s.hp + event.damage);
        rng.skip(0x021e54fc);
        charge(s, rng, true);
        if (event.action == BE::HEAL) rng.rage();
        if (event.critical) rng.rage();
    } else if (spellAttack(event.action)) {
        // Metal immunity: there is no base damage roll, even on a spell crit.
        if (event.critical) rng.rage();
    } else if (event.action == BE::DEFENCE) {
        // Self-target only. Bare 37 vs 83 takes the zero-base rescue
        // branch, unlike 74 vs 83. Neither actually changes the player's HP.
        if (s.off) {
            if (rng.roll<2>(0x021e81a0)) rng.skip(0x021e54fc);
        } else {
            rng.skip(0x02075724); rng.skip(0x02075738);
            rng.skip(0x021e54fc);
        }
        charge(s, rng, true);
    } else {
        int damage = 0;
        if (event.critical && event.action == BE::ATTACK_ALLY) {
            damage = int((s.off ? BE::bareAttack : BE::hero.attack) * rng.range<95,105,100>(0x020759ec));
        } else {
            // Both sword skills share the critical/evade/zero-base path. The
            // metal bonus at 021e81f4 overwrites, rather than adds to, 81a0.
            if (event.critical) rng.skip(0x02075a10);
            if (!event.evaded && !(event.critical && event.action == BE::METAL_SLASH))
                damage = rng.roll<2>(0x021e81a0);
            if (event.action == BE::METAL_SLASH)
                damage = event.critical ? 1 : 1 + rng.roll<2>(0x021e81f4);
        }
        if (!event.evaded && damage > 0) {
            event.damage = damage;
            const int before = s.enemyHp;
            s.enemyHp = std::max(0, before - damage);
            if (s.enemyHp && before * 2 >= s.maxEnemyHp && s.enemyHp * 2 < s.maxEnemyHp)
                rng.rage();
            rng.skip(0x02158ac4); rng.skip(0x021e54fc);
        }
        if (event.critical && s.enemyHp) rng.rage();
    }
    charge(s, rng, false);
}

void act(BE::State& s, BE::Event& event, bool enemy, bool defending, Draws rng) {
    if (enemy && rng.roll<100>(0x021588ec) == 0 && rng.roll<100>(0x02158964) < 90)
        event.action = BE::CHARMED;
    rng.skip(0x02159b10);
    rng.targeting();
    const auto a = event.action;
    if (a != BE::BAGI) rng.skip(0x021ec6f8);
    const int critRate = enemy || defending || herb(a) ? 0 : a == BE::ATTACK_ALLY ? 200 : 100;
    event.critical = rng.roll<10000>(0x02158584) < critRate;
    if (a == BE::BAGI) rng.skip(0x021ec6f8);
    if (a != BE::CHARMED) {
        const bool physical = a == BE::ATTACK_ENEMY || a == BE::ATTACK_ALLY ||
                              a == BE::METAL_SLASH || a == BE::DRAGON_SLASH;
        if (physical)
            event.evaded = rng.roll<100>(0x021587b0) < (enemy ? BE::hero.evade : BE::metal.evade);
        if (!event.evaded && (physical || a == BE::MERA || a == BE::HYADO)) {
            // Shield chance 0.5 compared with a whole-number roll in [0,99].
            event.guarded = rng.roll<100>(0x021586fc) == 0 && enemy;
        }
        if (!spellAttack(a)) rng.skip(0x02157f58);
        if (enemy) enemyAction(s, event, defending, rng);
        else playerAction(s, event, rng);
    }
    if (!s.finished()) rng.skip(0x02159d40);
}
}

bool BattleEmulator::State::selectable(Action action, bool bare) const {
    if (bare && (action == DRAGON_SLASH || action == METAL_SLASH)) return false;
    return !finished() && std::find(commands.begin(), commands.end(), action) != commands.end()
        && mp >= mpCost(action) && (!herb(action) || herbs[herbIndex(action)] > 0);
}

BattleEmulator::Turn BattleEmulator::prepare(State& s, Action command, bool trace, bool off) {
    if (s.finished() || s.position < 1 || s.position > 6800)
        throw std::invalid_argument("battle finished or C-table exhausted");
    if (!s.selectable(command, off)) throw std::invalid_argument("command unavailable");
    s.off = off;
    Draws rng{s.position, trace};
    Turn t;
    // Same convention as slime_new_arugo: only the failed-escape continuation.
    // Both speed draws remain. The hero has no actor draws or presentation.
    if (command == FLEE_ALLY) t.player.action = FLEE_ALLY;
    const float heroSpeed = hero.agility * rng.range<51,100,100>(0x0215efac);
    const float enemySpeed = metal.agility * rng.range<51,100,100>(0x0215efac);
    t.playerFirst = command == FLEE_ALLY || heroSpeed >= enemySpeed;
    const auto choice = enemyChoice(rng);
    for (int i = 0; i < 2 && !s.finished(); ++i) {
        const bool enemy = (i == 0) != t.playerFirst;
        if (!enemy && command == FLEE_ALLY) continue;
        auto& event = enemy ? t.enemy : t.player;
        event.action = enemy ? choice : command;
        act(s, event, enemy, command == DEFENCE, rng);
    }
    if (!s.finished()) rng.skip(0x0215962c);
    if (s.charge) --s.charge;
    return t;
}

BattleEmulator::CameraState BattleEmulator::initialCamera() {
    CameraPresentationActor roster[]{
        {.actor=player, .worldX=0, .worldY=12868, .worldZ=18432, .presentationFlags=2,
         .battleWorldKnown=true, .battleWorldX=0, .battleWorldY=204, .battleWorldZ=10240, .battleRadius=4096},
        {.actor=slime, .worldX=0, .worldY=0, .worldZ=-18432, .membershipKind=CameraMembershipKind::monster,
         .membershipKeyA=3, .battleMonsterId=3, .battleWorldKnown=true, .battleWorldX=0,
         .battleWorldY=204, .battleWorldZ=-10240, .battleRadius=3276}
    };
    if (!camera::ResetBattle(roster, 2)) throw std::runtime_error("cannot initialize camera");
    // Body and weapon model codes from actor+144 -> +194 / +294, word 4.
    constexpr auto profile = ResolvePlayerProfile(2, 1);
    static_assert(profile != kInvalidMembershipProfile);
    ThreadContext().presentationMembershipProfiles[0] = profile;
    return {camera::CaptureRuntimeState(), 0};
}

void BattleEmulator::present(State& s, CameraState& c, const Turn& turn, bool trace, int choice) {
    camera::SetBranchChoice(choice < 0 ? -1 : choice / 2, (choice & 1) != 0);
    int32_t actions[2];
    BattleActorRef actors[2], targets[2];
    int count = 0;
    for (int i = 0; i < 2; ++i) {
        const bool enemy = (i == 0) != turn.playerFirst;
        auto action = (enemy ? turn.enemy : turn.player).action;
        if (action == NONE || action == FLEE_ALLY) continue;
        actions[count] = action;
        actors[count] = enemy ? slime : player;
        const bool self = action == DEFENCE || action == FLEE_ENEMY || action == CHARMED ||
                          action == HEAL || herb(action);
        targets[count] = self ? actors[count] : enemy ? player : slime;
        ++count;
    }
    static_assert(ResolvePlayerProfile(2,0) != kInvalidMembershipProfile);
    c.runtime.presentationMembershipProfiles[0] = s.off ? ResolvePlayerProfile(2,0) : ResolvePlayerProfile(2,1);
    camera::BindRuntimeState(&c.runtime);
    camera::Main(&s.position, actions, actors, targets, nullptr, nullptr, count, &c.flags, false, false, trace);
    camera::UnbindRuntimeState();
    if (camera::BranchPending()) throw std::runtime_error("unresolved camera branch");
}

std::string_view BattleEmulator::name(Action action) {
    switch (action) {
        case ATTACK_ENEMY: case ATTACK_ALLY: return "こうげき";
        case MERA: return "メラ";
        case DEFENCE: return "ぼうぎょ";
        case FLEE_ALLY: return "にげる";
        case HEAL: return "ホイミ";
        case HYADO: return "ヒャド";
        case BAGI: return "バギ";
        case HERB: return "やくそう";
        case STRONG_HERB: return "上やくそう";
        case SPECIAL_HERB: return "特やくそう";
        case DRAGON_SLASH: return "ドラゴン斬り";
        case METAL_SLASH: return "メタル斬り";
        case FLEE_ENEMY: return "逃走";
        case CHARMED: return "みとれ";
        default: return "未行動";
    }
}
