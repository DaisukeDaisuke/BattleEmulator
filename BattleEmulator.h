#pragma once
#include "camera.h"
#include <array>
#include <string_view>

class BattleEmulator {
public:
    enum Action : int {
        NONE = 0, ATTACK_ENEMY = 1, HERB = 23, ATTACK_ALLY = 25,
        HEAL = 26, DEFENCE = 27, FLEE_ALLY = 53, DRAGON_SLASH = 59,
        HELM_SPLITTER = 181, MAX_COMMON_ACTION_ID = HELM_SPLITTER
    };
    static constexpr int ACTION_BARE_HANDS = 1 << 16;
    static constexpr std::array commands{ATTACK_ALLY, DRAGON_SLASH, HEAL, HERB, DEFENCE, FLEE_ALLY};
    struct Stats { int hp, mp, attack, bareAttack, defence, agility, startingHp; };
    static constexpr Stats lv6{46,15,42,23,43,26,36}, lv7{51,17,44,25,45,29,32};
    static constexpr int minHP = 34, maxHP = 42;
    struct Event {
        Action action = NONE;
        int damage = 0; // raw roll, including healing before the HP cap
        int recovered = 0; // actual green HUD value
        bool fullHeal = false;
        // As in Reokonn, rolls reaching the HP cap are indistinguishable.
        bool matchesRecovery(int value) const { return fullHeal ? value >= recovered : value == recovered; }
        bool critical = false, evaded = false, defenceRecovered = false;
        bool operator==(const Event&) const = default;
    };
    struct Turn {
        Event player, enemy;
        bool playerFirst = false;
        bool operator==(const Turn&) const = default;
    };
    struct State {
        int position = 1; // 1-based index of next C draw
        int level = 6, hp = lv6.startingHp, mp = 15, herbs = 7;
        // All possible initial HP in [minMaxHp,maxEnemyHp] have taken the
        // same total damage. enemyHp is the upper endpoint's remaining HP.
        int minMaxHp = minHP, maxEnemyHp = maxHP, enemyHp = maxHP;
        int rage = 0, defenceDown = 0, defenceTurns = 0, observedDamage = 0;
        bool preemptive = false, off = false, leatherCap = false;
        const Stats& hero() const { return level == 6 ? lv6 : lv7; }
        int defence() const { return (hero().defence - (leatherCap ? 4 : 0)) >> defenceDown; }
        int lowHp() const { return enemyHp ? enemyHp - (maxEnemyHp - minMaxHp) : 0; }
        bool finished() const { return !hp || !enemyHp; }
        bool won() const { return !enemyHp && hp; }
        bool selectable(Action action, bool bare = false) const;
        bool operator==(const State&) const = default;
    };
    struct Setup {
#ifdef GAIKOTU_LV7
        int level = 7;
#else
        int level = 6;
#endif
        int hp = -1, mp = 15, herbs = -1, enemyHp = -1;
        bool preemptive = false, leatherCap = false;
        State state() const;
    };
    struct CameraState {
        camera::RuntimeSnapshot runtime;
        uint64_t flags = 0;
    };
    static CameraState initialCamera();
    static Turn prepare(State& state, Action command, bool trace = false, bool off = false);
    static void present(State& state, CameraState& cameraState, const Turn& turn, bool trace = false,
                        int choice = -1, camera::DrawPlan* plan = nullptr);
    static std::string_view name(Action action);
};
