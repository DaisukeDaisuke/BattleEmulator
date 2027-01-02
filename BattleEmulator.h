#pragma once
#include <cstdint>
#include "Player.h"
#include "BattleResult.h"

class BattleEmulator {
public:
    // Frontend IDs, not the action indices in the ROM.
    enum Action : int {
        ATTACK_ENEMY = 1, CRITICAL_ATTACK = 6, MERA_ZOMA = 9,
        DISRUPTIVE_WAVE = 16, INACTIVE_ENEMY = 21, KABOOM = 72, SCORCH = 73,
        ATTACK_ALLY = 25, HEAL = 26, DEFENCE = 27, BUFF = 30,
        MAGIC_MIRROR = 31, MORE_HEAL = 32, DOUBLE_UP = 33, MULTITHRUST = 34,
        MIDHEAL = 36, FULLHEAL = 37, DEFENDING_CHAMPION = 38,
        MERCURIAL_THRUST = 44, THUNDER_THRUST = 45, GOSPEL_SONG = 52,
        PSYCHE_UP_ALLY = 62, INSULATE = 63, FUBAAHA = 71,
        MAX_COMMON_ACTION_ID = SCORCH
    };
    // Same packed menu commands as nusisama2_v2. Unflagged spear skills
    // request the spear; all other unflagged commands keep the current weapon.
    static constexpr int ACTION_BARE_HANDS = 1 << 16;
    static constexpr int ACTION_SPEAR = 1 << 17;
    static constexpr int ACTION_GANANN = 1 << 18;
    static constexpr int ACTION_UMINARI = 1 << 19;
    static constexpr int ACTION_WEAPON_MASK = ACTION_BARE_HANDS | ACTION_SPEAR | ACTION_GANANN | ACTION_UMINARI;
    static constexpr int BareATK = 181, UminariATK = 206, SpearATK = 326, GanannATK = 251;
    static constexpr int requestedAttack(int command, int current) {
        const int id = command & 0xffff;
        const bool spear = id == MULTITHRUST || id == MERCURIAL_THRUST || id == THUNDER_THRUST;
        const int gear = command & ~0xffff;
        if (spear && gear && gear != ACTION_SPEAR) return -1;
        switch (gear) {
            case 0: return spear ? SpearATK : current;
            case ACTION_BARE_HANDS: return BareATK;
            case ACTION_SPEAR: return SpearATK;
            case ACTION_GANANN: return GanannATK;
            case ACTION_UMINARI: return UminariATK;
            default: return -1;
        }
    }
    static constexpr int MaxTurns = 60;
    static constexpr bool enemy(int id) { return id <= INACTIVE_ENEMY || id >= KABOOM; }
    static constexpr bool damaging(int id) {
        id &= 0xffff;
        return enemy(id) ? id != DISRUPTIVE_WAVE && id != INACTIVE_ENEMY
                         : id == ATTACK_ALLY || id == MULTITHRUST ||
                           id == MERCURIAL_THRUST || id == THUNDER_THRUST;
    }
    static int cost(int id);
    static bool legal(const Player &hero, int id);
    // The scan can reject a turn before simulating its camera. Only advance
    // the renderer when another turn or a diagnostic needs the next RNG index.
    static BattleResult resolve(Player *players, int *position, int command);
    static void finish(Player *players, int *position, uint64_t *state, const BattleResult &turn);
};
