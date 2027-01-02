#include "Actions.h"
#include "lcg.h"
#include <bit>
#include <cassert>

namespace baramos {
namespace {
using B = BattleEmulator;

// Menu equipment: 6% shield + skills 0x22 and 0x24; no evasion bonus.
constexpr int block = 6 + 2 + 2;
constexpr int evasion = 2;
constexpr float fire = 0.53f;       // 020f5382, attribute 1
constexpr float explosion = 0.50f;  // 020f5385, attribute 4

void charge(int *position, Player &hero, int damage) {
    if (hero.specialCharge || hero.hp <= damage) return;
    // 021ed7a8 also runs on misses. Each full tenth of max HP doubles
    // the chance from 1% at one tenth, capped at 90%.
    const unsigned roll = lcg::getPercent<100>(position);
    const int tenths = 1 + std::bit_width(roll);
    if (roll < 90 && damage * 10 >= int(hero.maxHp) * tenths) {
        hero.specialCharge = true;
        hero.specialChargeTurn = 8;
    }
}

Effect hit(int *position, Player &hero, float damage, bool physical = false) {
    damage *= float(hero.defence);
    if (hero.TensionLevel == 4) damage *= 0.5f;
    const int amount = int(damage);
    if (amount) *position += physical ? 2 : 1; // 02158ac4 (physical), 021e54fc
    charge(position, hero, amount);
    return {amount, false};
}

template<int Spread>
int rollDamage(int *position, int base) {
    return int(base + lcg::floatRand<-Spread, Spread>(position));
}

Effect spell(int *position, Player &hero, bool kafrizz) {
    if (hero.hasMagicMirror) {
        const bool critical = lcg::getPercent<10000>(position) < 100;
        if (kafrizz) ++*position; // Baramos has 0% block; Kaboom bypasses shields.
        ++*position; // 02157f58
        // Reflection uses the hero's spell base. Baramos takes 100% of both.
        float damage = kafrizz ? rollDamage<12>(position, 190) : rollDamage<10>(position, 140);
        if (critical) damage *= lcg::floatRand<15, 20, 10>(position);
        ++*position; // 021e54fc
        return {int(damage), true};
    }
    const bool blocked = kafrizz && lcg::getPercent<100>(position) < block;
    ++*position; // 02157f58
    const float damage = kafrizz ? rollDamage<12>(position, 116) * fire
                                 : rollDamage<10>(position, 105) * explosion;
    return hit(position, hero, blocked ? 0.0f : damage);
}
} // namespace

Effect enemyAction(int id, int *position, Player *players, bool combo) {
    Player &hero = players[0];
    const Player &boss = players[1];
    *position += 2; // 0216139c, 021613b0
    // Target and critical rolls. The forced critical (0xf4) skips 02158584.
    *position += id == B::CRITICAL_ATTACK ? 1 : 2;
    switch (id) {
        case B::ATTACK_ENEMY:
        case B::CRITICAL_ATTACK: {
            const bool avoided = lcg::getPercent<100>(position) < evasion ||
                                 lcg::getPercent<100>(position) < block;
            ++*position; // 02157f58
            // ATK 400 vs DEF <= 596 always takes the two-draw path, even
            // when the result is discarded for a miss or a forced critical.
            const auto rolls = lcg::attackRolls(position);
            const int damage = id == B::CRITICAL_ATTACK
                ? int(boss.defaultATK * lcg::floatRand<85, 95, 100>(position))
                : random_scale::attackDamage(2 * boss.atk - hero.def, rolls.spreadUnit, rolls.attack);
            return hit(position, hero, avoided ? 0.0f : damage * (combo ? 1.2f : 1.0f), true);
        }
        case B::MERA_ZOMA:
        case B::KABOOM:
            return spell(position, hero, id == B::MERA_ZOMA);
        case B::SCORCH: {
            const bool dodged = lcg::getPercent<100>(position) < evasion;
            ++*position; // 02157f58
            const float damage = rollDamage<10>(position, 150) * fire * (1.0f - hero.InsulateLevel * 0.25f);
            return hit(position, hero, dodged ? 0.0f : damage);
        }
        case B::DISRUPTIVE_WAVE:
            *position += 4; // 02157f58, preliminary physical roll (two draws), 021e54fc
            hero.hasMagicMirror = false;
            hero.MagicMirrorTurn = -1;
            hero.AtkBuffLevel = hero.BuffLevel = hero.InsulateLevel = hero.TensionLevel = 0;
            hero.AtkBuffTurn = hero.BuffTurns = hero.InsulateTurns = -1;
            updateStats(hero);
            charge(position, hero, 0);
            return {};
        case B::INACTIVE_ENEMY:
            *position += 4; // same preliminary roll against self; no hero charge
            return {};
        default:
            assert(false && "Unknown Baramos action");
            return {};
    }
}
} // namespace baramos
