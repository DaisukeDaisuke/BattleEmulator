#include "Actions.h"
#include "lcg.h"
#include <algorithm>
#include <cassert>
#include <utility>

namespace baramos {
namespace {
using B = BattleEmulator;

// Comparing the top word to a precomputed boundary preserves the game's
// float rounding without scaling every hit to a 10000-way roll.
constexpr uint32_t onePercent = random_scale::threshold(1, 100);

void rollCharge(int *position, Player &hero) {
    if (!hero.specialCharge && uint32_t(lcg::getTop32(position)) < onePercent) {
        hero.specialCharge = true;
        hero.specialChargeTurn = 8; // Lv 51
    }
}

float tension(int amount, int level) {
    constexpr float factors[] = {1.0f, 1.5f, 2.5f, 4.0f, 6.0f};
    return amount * factors[level] + 6 * level;
}

int boosted(int *position, int amount, int level, bool critical, int normalAttack = 0) {
    const float value = tension(amount, level);
    if (!critical) return int(value);
    const float criticalValue = normalAttack
        ? normalAttack * lcg::floatRand<95, 105, 100>(position)
        : amount * lcg::floatRand<15, 20, 10>(position);
    return int(std::max(value * 1.2f, criticalValue));
}

// Weapon-dependent paths of the physical roll (0207564c).
int physicalRoll(int *position, int attack, int defence) {
    const int base = 2 * attack - defence;
    if (base <= 0) return 0;
    if (base <= attack / 4) return int(lcg::floatRand(position, 0.0f, attack / 16.0f));
    const auto rolls = lcg::attackRolls(position);
    return random_scale::attackDamage(float(base), rolls.spreadUnit, rolls.attack);
}

void drainMp(int *position, Player &hero, Player &boss, int damage) {
    if (hero.mp == hero.maxMp || (hero.defaultATK != B::UminariATK && hero.defaultATK != B::GanannATK)) return;
    const float rate = hero.defaultATK == B::UminariATK ? 5.0f : 7.5f;
    const int roll = lcg::getPercent<2>(position);
    const float amount = lcg::floatRand(position, 0.0f, damage * (rate / 100.0f));
    const int drained = int(std::min({float(boss.mp), rate, 1.0f + roll + amount}));
    boss.mp -= drained;
    hero.mp = std::min(hero.maxMp, hero.mp + drained);
}

int spearAttack(int id, int *position, Player &hero, Player &boss) {
    const bool multi = id == B::MULTITHRUST;
    const int hits = multi ? 3 + lcg::getPercent<2>(position) : 1;
    *position += multi ? 1 + hits : 2; // action record, then random targets
    const auto attackCrit = hero.defaultATK == B::SpearATK ? random_scale::threshold(500, 10000)
                                                         : random_scale::threshold(200, 10000);
    constexpr auto thrustCrit = random_scale::threshold(250, 10000);
    constexpr auto threeHitCrit = random_scale::threshold(250 / 3, 10000);
    constexpr auto fourHitCrit = random_scale::threshold(250 / 4, 10000);
    const auto critThreshold = multi ? (hits == 4 ? fourHitCrit : threeHitCrit)
                                     : (id == B::ATTACK_ALLY ? attackCrit : thrustCrit);
    const int level = std::exchange(hero.TensionLevel, 0);
    int total = 0;
    bool anyCritical = false;
    for (int i = 0; i < hits; ++i) {
        bool critical;
        int damage;
        if (id == B::THUNDER_THRUST) {
            *position += 7; // five hit checks and two discarded physical rolls
            critical = lcg::getPercent<2>(position) == 0;
            if (!critical) break;
            const int base = int(B::SpearATK * lcg::floatRand<95, 105, 100>(position));
            damage = std::min(1999, int(tension(base, level)));
        } else {
            ++*position; // 021ec6f8
            critical = uint32_t(lcg::getTop32(position)) < critThreshold;
            *position += 3; // evade, shield and 02157f58 (no evasion for Baramos)
            int base = physicalRoll(position, hero.atk, boss.def);
            if (multi) base /= 2;
            if (id == B::MERCURIAL_THRUST) base = base * 3 / 4;
            damage = boosted(position, base, level, critical, id == B::ATTACK_ALLY ? hero.defaultATK : 0);
        }
        anyCritical |= critical;
        const int before = boss.hp - total;
        total += damage;
        const int after = boss.hp - total;
        checkHpThreshold(position, boss, before, after);
        if (damage && id == B::ATTACK_ALLY) drainMp(position, hero, boss, damage);
        if (damage) *position += 2; // wake-up check, 021e54fc
        if (after <= 0) return total;
    }
    if (anyCritical) rageRolls(position, boss);
    rollCharge(position, hero);
    return total;
}

int healSpell(int id, int *position, Player &hero, const Player &boss) {
    *position += 3; // action record and 021ec6f8
    const bool critical = uint32_t(lcg::getTop32(position)) < random_scale::threshold(100, 10000);
    ++*position; // 02157f58
    // 020f5354: magical mending 238. Spell records 02305e6c..02305e83;
    // truncate the interpolated base before adding the random spread.
    constexpr int mending = 238;
    constexpr int heal = 35 + (mending - 50) * (160 - 35) / (999 - 50);
    constexpr int mid = 85 + (mending - 100) * (300 - 85) / (999 - 100);
    constexpr int more = 185 + (mending - 200) * (600 - 185) / (999 - 200);
    int base;
    if (id == B::HEAL) base = int(heal + lcg::floatRand<-5, 5>(position));
    else if (id == B::MIDHEAL) base = int(mid + lcg::floatRand<-10, 10>(position));
    else base = int(more + lcg::floatRand<-20, 20>(position));
    const int amount = boosted(position, base, std::exchange(hero.TensionLevel, 0), critical);
    ++*position; // 021e54fc
    if (!hero.specialCharge) ++*position; // target charge check
    rageRolls(position, boss);
    if (critical) rageRolls(position, boss);
    rollCharge(position, hero);
    return amount;
}

// Self-target actions still calculate physical damage. Only at +2 defence
// can the spear's discarded roll use the low-damage path (020756e4).
void selfRolls(int id, int *position, const Player &hero) {
    *position += 5; // action record, 021ec6f8, critical, 02157f58
    const int attack = id == B::GOSPEL_SONG ? hero.atk : hero.defaultATK;
    bool nonzero = true;
    if (2 * attack - hero.def <= attack / 4) {
        nonzero = physicalRoll(position, attack, hero.def) != 0 || lcg::getPercent<2>(position) != 0;
    } else {
        *position += 2;
    }
    if (id == B::DOUBLE_UP) ++*position; // 021e3e7c
    if (nonzero && id != B::PSYCHE_UP_ALLY) ++*position; // 021e54fc
}
} // namespace

int heroAction(int id, int *position, Player *players) {
    Player &hero = players[0];
    Player &boss = players[1];
    if (id != B::DEFENDING_CHAMPION) hero.mp -= B::cost(id);
    if (B::damaging(id)) return spearAttack(id, position, hero, boss);
    if (id == B::HEAL || id == B::MIDHEAL || id == B::MORE_HEAL)
        return healSpell(id, position, hero, boss);

    selfRolls(id, position, hero);
    int amount = 0;
    switch (id) {
        case B::DEFENCE:
        case B::DEFENDING_CHAMPION:
            break; // already applied by the turn driver
        case B::BUFF:
            if (hero.BuffLevel < 2) {
                ++hero.BuffLevel;
                hero.BuffTurns = 7;
                updateStats(hero);
            }
            break;
        case B::DOUBLE_UP:
            if (hero.AtkBuffLevel < 2) {
                hero.AtkBuffLevel = std::min(2, hero.AtkBuffLevel + 2);
                hero.AtkBuffTurn = 6;
            }
            if (hero.BuffLevel > -2) {
                --hero.BuffLevel;
                hero.BuffTurns = 7;
            }
            updateStats(hero);
            break;
        case B::MAGIC_MIRROR:
            hero.hasMagicMirror = true;
            hero.MagicMirrorTurn = 6;
            break;
        case B::INSULATE:
        case B::FUBAAHA:
            if (hero.InsulateLevel < 2) {
                ++hero.InsulateLevel;
                hero.InsulateTurns = 6;
            }
            break;
        case B::PSYCHE_UP_ALLY:
            if (hero.TensionLevel < 3 || (hero.TensionLevel == 3 && lcg::getPercent<2>(position) == 0))
                ++hero.TensionLevel;
            break;
        case B::GOSPEL_SONG:
            hero.specialCharge = false;
            if (hero.BuffLevel < 0) {
                hero.BuffLevel = 0;
                hero.BuffTurns = -1;
                updateStats(hero);
            }
            return std::max(75, int(hero.maxHp * 0.4 + 0.5));
        case B::FULLHEAL:
            amount = 999;
            break;
        default:
            assert(false && "Unknown hero action");
            return 0;
    }
    if (!hero.specialCharge) ++*position; // 021ed7a8
    if (id == B::FULLHEAL) rageRolls(position, boss);
    rollCharge(position, hero);
    return amount;
}
} // namespace baramos
