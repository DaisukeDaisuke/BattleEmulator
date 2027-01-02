#pragma once
#include "camera.h"
#include <array>
#include <cstdint>

class BattleEmulator {
public:
    // Common IDs shared with Frontend. The camera library also has bindings
    // for other encounters: those IDs are not selectable in this battle.
    enum Action : int {
        NONE=0, ATTACK_ENEMY=1, SKY_ATTACK=8, MERA_ZOMA=9, INACTIVE_ENEMY=21,
        MEDICINAL_HERBS=23, PARALYSIS=24, ATTACK_ALLY=25, HEAL=26, DEFENCE=27,
        CURE_PARALYSIS=28, BUFF=30, MAGIC_MIRROR=31, MORE_HEAL=32, DOUBLE_UP=33,
        MULTITHRUST=34, SLEEPING=35, MIDHEAL=36, FULLHEAL=37, DEFENDING_CHAMPION=38,
        CURE_SLEEPING=40, MERCURIAL_THRUST=44, THUNDER_THRUST=45, MAGIC_WATER=49,
        SPECIAL_MEDICINE=50, GOSPEL_SONG=52, FLEE_ALLY=53, MIRACLE_SLASH=54,
        DRAGON_SLASH=59, PSYCHE_UP_ALLY=62, INSULATE=63, BEAST_THRUST=69,
        VITAL_POINT_THRUST=70, ZAKI=71, ZARAKI=72, KABUFF=173, WHIPPING_BOY=180,
        HELM_SPLITTER=181, DOUBLE_EDGED_SLASH=182, GERUNIKKU_MERAMI=183,
        GERUNIKKU_BAGIMA=184, EERIE_LIGHT=185, GERUNIKKU_MEDAPANI=186,
        GERUNIKKU_BAGIMA_STRONG=187, CONFUSION_PARTY_ATTACK=188, CONFUSION_CANT_DECIDE=189,
        CONFUSION_TO_PARALYSIS=190, CONFUSION_FAILED_ATTACK=191, CONFUSION_FAILED_FLEE=192,
        CURE_CONFUSION=193, GERUNIKKU_MAGIC_MIRROR=194, FLEE_ENEMY=195, LARIHOMA=196,
        CALL_HELP=197, BLADE_BLUNTER=198, CURESLIME_HEAL=199, CONFUSION_FAILED_CALL=200,
        IO=201, MAX_COMMON_ACTION_ID=IO
    };
    static constexpr int bareMask=65536;
    struct Stats {
        int hp, mp, attack, defense, speed, recovery;
    };
    static Stats stats(int level);
    struct State {
        int position=1; // next C draw (one-based)
        int level=25, hp=147, mp=91, enemyHp=7, maxEnemyHp=7, enemyMp=255;
        int charge=0, scala=0, scalaTurns=0;
        bool preemptive=false, escaped=false, bare=false;
        bool finished() const {return !hp || !enemyHp || escaped;}
        bool selectable(int packed) const;
    };
    struct Event {
        int action=0, damage=0, recovered=0;
        bool critical=false, missed=false, instantDeath=false;
    };
    struct Turn {
        Event player, enemy;
        bool playerFirst=false, scalaEnded=false;
    };
    struct CameraState {
        camera::RuntimeSnapshot runtime;
        uint64_t flags=0;
    };
    static Turn prepare(State& s,int packed,bool trace=false);
    static CameraState initialCamera();
    static bool present(State& s,CameraState& view,const Turn& turn,int choice=-1,bool trace=false);
};
