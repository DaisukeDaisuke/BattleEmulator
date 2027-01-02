#include "Actions.h"
#include "lcg.h"
#include <algorithm>
#include <array>

using B = BattleEmulator;

void baramos::updateStats(Player &hero) {
    constexpr int defencePercent[] = {25, 50, 100, 150, 200};
    hero.def = hero.defaultDEF * defencePercent[hero.BuffLevel + 2] / 100;
    hero.atk = hero.defaultATK * (4 + hero.AtkBuffLevel) / 4;
}

int B::cost(int id) {
    if (requestedAttack(id, SpearATK) < 0) return -1;
    switch (id & 0xffff) {
        case ATTACK_ALLY: case DEFENCE: case DOUBLE_UP: case PSYCHE_UP_ALLY:
        case MERCURIAL_THRUST: case GOSPEL_SONG: return 0;
        case HEAL: return 2;
        case BUFF: case DEFENDING_CHAMPION: return 3;
        case MAGIC_MIRROR: case MULTITHRUST: case MIDHEAL: case INSULATE: return 4;
        case MORE_HEAL: case THUNDER_THRUST: case FUBAAHA: return 8;
        case FULLHEAL: return 24;
        default: return -1;
    }
}

bool B::legal(const Player &hero, int id) {
    const int mp = cost(id);
    if ((id & 0xffff) == GOSPEL_SONG)
        return mp >= 0 && hero.specialCharge && !hero.dirtySpecialCharge && hero.specialChargeTurn > 0;
    return mp >= 0 && hero.mp >= mp;
}

namespace {
// Monster 502 (level 1). The menu records both actions before either actor
// moves. 02160d64 decides whether the second record even exists.
constexpr std::array slots = {B::ATTACK_ENEMY, B::KABOOM, B::SCORCH,
                              B::MERA_ZOMA, B::CRITICAL_ATTACK, B::DISRUPTIVE_WAVE};
constexpr std::array limits = {68, 126, 174, 212, 239, 256};

bool singleTarget(int id) {
    return id == B::ATTACK_ENEMY || id == B::MERA_ZOMA || id == B::CRITICAL_ATTACK;
}

int choose(int *position, const Player *players, int previous) {
    const int roll = lcg::getPercent<256>(position);
    int slot = 0;
    while (roll >= limits[slot]) ++slot;
    // LegacyBossMapData::CanUseLevelUpMove: wave unlocks at Lv8.
    // The AI walks down the slots, not a reroll. Mask 0x3e permits only
    // normal attack to repeat, so slot zero is always a legal fallback.
    if (slots[slot] == B::DISRUPTIVE_WAVE) --slot;
    if (slot > 0 && slots[slot] == previous) --slot;
    const int action = slots[slot];
    if (!players[1].rage && singleTarget(action)) ++*position; // 02156874
    *position += 2; // 0216139c, 021613b0
    return action;
}

bool expire(int *position, int &remaining) {
    if (--remaining > 0) return false;
    constexpr int chance[] = {63, 75, 88, 100};
    return lcg::getPercent<100>(position) < chance[std::min(-remaining, 3)];
}

void tickEffects(int *position, Player &hero) {
    if (hero.hasMagicMirror && expire(position, hero.MagicMirrorTurn)) hero.hasMagicMirror = false;
    if (hero.AtkBuffLevel && expire(position, hero.AtkBuffTurn)) hero.AtkBuffLevel = 0;
    if (hero.BuffLevel && expire(position, hero.BuffTurns)) hero.BuffLevel = 0;
    if (hero.InsulateLevel && expire(position, hero.InsulateTurns)) hero.InsulateLevel = 0;
    baramos::updateStats(hero);
}

bool healing(int id) {
    return id == B::HEAL || id == B::MIDHEAL || id == B::MORE_HEAL ||
           id == B::FULLHEAL || id == B::GOSPEL_SONG;
}
} // namespace

BattleResult B::resolve(Player *players, int *position, int command) {
    Player &hero = players[0], &boss = players[1];
    BattleResult turn;
    const int weapon = requestedAttack(command, hero.defaultATK);
    if (weapon < 0) return turn;
    if (weapon != hero.defaultATK) {
        hero.defaultATK = weapon;
        baramos::updateStats(hero);
    }
    command &= 0xffff;
    if (hero.dirtySpecialCharge || --hero.specialChargeTurn < 0) hero.specialCharge = false;
    hero.dirtySpecialCharge = false;
    hero.defence = command == DEFENDING_CHAMPION ? 0.1 : command == DEFENCE ? 0.5 : 1.0;
    if (command == DEFENDING_CHAMPION) hero.mp -= cost(command);

    const float heroSpeed = hero.speed * lcg::floatRand051_1(position);
    const float bossSpeed = boss.speed * lcg::floatRand051_1(position);
    const bool heroFirst = command == MERCURIAL_THRUST || heroSpeed > bossSpeed;
    const bool locked = boss.rage;
    const int first = choose(position, players, 0);
    const int second = lcg::getPercent<2>(position) ? choose(position, players, first) : 0;
    const int count = second ? 3 : 2;
    const int heroIndex = heroFirst ? 0 : count - 1;
    const int firstEnemyIndex = heroFirst ? 1 : 0;

    for (int i = 0; i < count && hero.hp && boss.hp; ++i) {
        if (i == heroIndex) {
            ++*position; // 02159b10, pre-action status
            const int amount = baramos::heroAction(command, position, players);
            if (healing(command)) Player::heal(hero, amount);
            else Player::reduceHp(boss, amount);
            turn.record(command, amount);
            if (hero.hp && boss.hp) {
                ++*position; // 02159d40
                tickEffects(position, hero);
            }
        } else {
            int action = i == firstEnemyIndex ? first : second;
            if (lcg::getPercent<100>(position) == 0 && lcg::getPercent<100>(position) < 90)
                action = INACTIVE_ENEMY;
            ++*position;
            if (locked && !boss.rage && singleTarget(action)) ++*position;
            // Only regular attacks can repeat in Baramos's two action slots.
            const bool combo = i != firstEnemyIndex && action == ATTACK_ENEMY &&
                turn.actions[firstEnemyIndex] == ATTACK_ENEMY && turn.damages[firstEnemyIndex] > 0;
            const auto effect = baramos::enemyAction(action, position, players, combo);
            if (effect.reflected)
                baramos::checkHpThreshold(position, boss, boss.hp, boss.hp - effect.amount);
            Player::reduceHp(effect.reflected ? boss : hero, effect.amount);
            turn.record(action, effect.amount, effect.reflected);
            if (hero.hp && boss.hp) {
                ++*position;
                if (boss.rage && --boss.rageTurns <= 0) boss.rage = false;
            }
        }
    }
    if (hero.hp && boss.hp) ++*position; // 0215962c, end of turn
    return turn;
}

void B::finish(Player *players, int *position, uint64_t *state, const BattleResult &turn) {
    baramos::playCamera(position, turn, players, state, false);
}
