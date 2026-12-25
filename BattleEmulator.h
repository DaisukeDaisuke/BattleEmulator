#pragma once

#include "camera.h"
#include <array>
#include <cstdint>
#include <string_view>

class BattleEmulator {
public:
    enum Action : int {
        NONE = 0, ATTACK_ENEMY = 1, CHARMED = 21, HERB = 23, ATTACK_ALLY = 25,
        HEAL = 26, DEFENCE = 27, SPECIAL_HERB = 50, FLEE_ALLY = 53,
        BAGI = 58, DRAGON_SLASH = 59, HYADO = 61, FLEE_ENEMY = 195,
        METAL_SLASH = 196, MERA = 197, STRONG_HERB = 198,
        MAX_COMMON_ACTION_ID = STRONG_HERB
    };
    static constexpr std::array commands{METAL_SLASH, ATTACK_ALLY, DRAGON_SLASH, DEFENCE,
        HEAL, HYADO, BAGI, FLEE_ALLY, HERB, STRONG_HERB, SPECIAL_HERB};
    struct Stats {
        int hp, mp, attack, defence, agility, evade;
    };
    static constexpr Stats hero{75,26,74,83,47,2};
    static constexpr int bareAttack = 37;
    static constexpr int ACTION_BARE_HANDS = 1 << 16; // Burudoga frontend packing
    static constexpr Stats metal{3,255,35,256,89,8};
    struct Event {
        Action action = NONE;
        int damage = 0;
        bool critical = false, evaded = false, guarded = false;
        bool operator==(const Event&) const = default;
    };
    struct Turn {
        Event player, enemy;
        bool playerFirst = false;
        bool operator==(const Turn&) const = default;
    };
    struct State {
        int position = 1; // 1-based index of the next C-table draw
        int hp = hero.hp, enemyHp = metal.hp, maxEnemyHp = metal.hp;
        int charge = 0, mp = hero.mp, observedDamage = 0;
        std::array<int,3> herbs{2,1,3};
        bool escaped = false, off = false;
        bool finished() const { return hp == 0 || enemyHp == 0; }
        bool won() const { return enemyHp == 0 && !escaped; }
        bool selectable(Action action, bool bare = false) const;
        bool operator==(const State&) const = default;
    };
    struct CameraState {
        camera::RuntimeSnapshot runtime;
        uint64_t flags = 0;
    };
    static CameraState initialCamera();
    // Formation/animation draws are deferred until the observed turn matches.
    static Turn prepare(State& state, Action command, bool trace = false, bool off = false);
    static void present(State& state, CameraState& cameraState, const Turn& turn, bool trace = false,
                        int choice = -1);
    static std::string_view name(Action action);
};
