//
// Created by Owner on 2024/02/05.
//

#ifndef NEWDIRECTORY_BATTLEEMULATOR_H
#define NEWDIRECTORY_BATTLEEMULATOR_H


#include <cstdint>
#include <array>
#include <optional>
#include "Player.h"
#include "BattleResult.h"
#include "camera.h"

class BattleEmulator {
public:
    static constexpr int TYPE_2A = 0;
    static constexpr int TYPE_2B = 1;
    static constexpr int TYPE_2C = 2;
    static constexpr int TYPE_2E = 3;
    static constexpr int TYPE_2D = 4;


    //0は配列の初期であり、永久欠番とする

    //2A
    static constexpr int ATTACK_ENEMY = 1;
    static constexpr int ULTRA_HIGH_SPEED_COMBO = 2;
    static constexpr int SWITCH_2B = 3;
    static constexpr int SWITCH_2C = 4;
    static constexpr int LIGHTNING_STORM = 5;
    static constexpr int CRITICAL_ATTACK = 6;

    //2C
    static constexpr int SKY_ATTACK = 8;
    static constexpr int MERA_ZOMA = 9; //kafrizzらしい
    static constexpr int FREEZING_BLIZZARD = 10; //ここえるふぶき
    static constexpr int SWITCH_2A = 11;
    static constexpr int LULLAB_EYE = 12; //あやしいひとみ
    static constexpr int SWITCH_2E = 13;


    //2B
    static constexpr int LAUGH = 15;
    static constexpr int DISRUPTIVE_WAVE = 16; //凍てつく波動
    static constexpr int BURNING_BREATH = 17; //やけつくいき
    static constexpr int DARK_BREATH = 18; //黒い霧
    static constexpr int SWITCH_2D = 19;

    static constexpr int INACTIVE_ENEMY = 21;
    static constexpr int INACTIVE_ALLY = 22;
    static constexpr int MEDICINAL_HERBS = 23;
    static constexpr int PARALYSIS = 24;
    static constexpr int ATTACK_ALLY = 25;
    static constexpr int HEAL = 26;
    static constexpr int DEFENCE = 27;
    static constexpr int CURE_PARALYSIS = 28;


    static constexpr int BUFF = 30;
    static constexpr int MAGIC_MIRROR = 31;
    static constexpr int MORE_HEAL = 32; //ベホイム
    static constexpr int DOUBLE_UP = 33; //すてみ
    static constexpr int MULTITHRUST = 34; //さみだれ
    static constexpr int SLEEPING = 35;
    static constexpr int MIDHEAL = 36; //ベホイミ
    static constexpr int FULLHEAL = 37; //ベホマ
    static constexpr int DEFENDING_CHAMPION = 38; //大防御

    //2D
    static constexpr int PSYCHE_UP = 39; //ためる(敵)

    static constexpr int CURE_SLEEPING = 40; //表示用

    //2E
    static constexpr int MEDITATION = 41; //瞑想
    static constexpr int MAGIC_BURST = 42; //マダンテ
    static constexpr int RESTORE_MP = 43; //いのり
    static constexpr int MERCURIAL_THRUST = 44; //しっぷう突き
    static constexpr int THUNDER_THRUST = 45; //一閃突き
    static constexpr int TURN_SKIPPED = 46; //スキップしたとき


    static constexpr int SAGE_ELIXIR = 47; //賢者の聖水
    static constexpr int ELFIN_ELIXIR = 48; //エルフののみぐすり
    static constexpr int MAGIC_WATER = 49; //まほうのせいすい
    static constexpr int SPECIAL_MEDICINE = 50; //特やくそう
    static constexpr int DEAD1 = 51; //ゴスペルソング
    static constexpr int GOSPEL_SONG = 52; //ゴスペルソング

    static constexpr int FLEE_ALLY = 53; //逃げる
    static constexpr int MIRACLE_SLASH = 54; //ミラクルソード
    static constexpr int SPECIAL_ANTIDOTE = 55; //特毒消し草
    static constexpr int ACROBATIC_STAR = 56; //アクロバットスター
    static constexpr int CRACKLE = 57; //ヒャダルコ
    static constexpr int WOOSH_ALLY = 58; //バギ
    static constexpr int DRAGON_SLASH = 59; //ドラゴン切り
    static constexpr int ITEM_USE = 60; //ドラゴン切り
    static constexpr int CRACK_ALLY = 61;
    static constexpr int PSYCHE_UP_ALLY = 62;
    static constexpr int INSULATE = 63;//バーハ


	static const int FLAME_SLASH = 64; //火炎斬り
	static const int KACRACKLE_SLASH = 65;// マヒャド斬り
	static const int HATCHET_MAN = 66;// 魔人切り
	static const int UPWARD_SLICE = 67;// 切り上げ
	static const int MULTISLASH = 68;// さみだれ斬り
	static constexpr int BEAST_THRUST = 69; // けものづき / DQ9 0x0046
	static constexpr int VITAL_POINT_THRUST = 70; // きゅうしょづき / DQ9 0x0047
	static constexpr int ZAKI = 71; // ザキ / DQ9 0x0018
	static constexpr int ZARAKI = 72; // ザラキ / DQ9 0x0019

	static constexpr int ATTACK_ENEMY_A3 = 160;
	static constexpr int KASWOOSH = 161;
	static constexpr int LIGHTNING = 162;
	static constexpr int SCEPTER_BALL = 170;
	static constexpr int THIN_AIR = 171;
	static constexpr int ATTACK_ENEMY_A6 = 172;
	static constexpr int KABUFF = 173;//スクルト

	static constexpr int WHIPPING_BOY = 180;//かばう
	static constexpr int HELM_SPLITTER = 181;//かぶとわり
	static constexpr int DOUBLE_EDGED_SLASH = 182;//もろば斬り
	static constexpr int GERUNIKKU_MERAMI = 183;
	static constexpr int GERUNIKKU_BAGIMA = 184;
	static constexpr int EERIE_LIGHT = 185;
	static constexpr int GERUNIKKU_MEDAPANI = 186;
	static constexpr int GERUNIKKU_BAGIMA_STRONG = 187;
	// FUN_02160dfc confusion actions. Keep DQ9 internal IDs out of the hot loop.
	static constexpr int CONFUSION_PARTY_ATTACK = 188;   // DQ9 0x00DB
	static constexpr int CONFUSION_CANT_DECIDE = 189;    // DQ9 0x00DD
	static constexpr int CONFUSION_TO_PARALYSIS = 190;   // DQ9 0x0393
	static constexpr int CONFUSION_FAILED_ATTACK = 191;  // DQ9 0x00DE
	static constexpr int CONFUSION_FAILED_FLEE = 192;    // DQ9 0x0396
	static constexpr int CURE_CONFUSION = 193;           // DQ9 0x03AA
	static constexpr int GERUNIKKU_MAGIC_MIRROR = 194;  // マホカンタ / DQ9 0x0037
	static constexpr int MAX_COMMON_ACTION_ID = GERUNIKKU_MAGIC_MIRROR;

    struct SearchCommand {
        int action = -1;
        int target = -1;
        bool bareHands = false;
    };

    // Shared BattleEmulator ecosystem/common action IDs are currently below 200.
    // Reserve 13 bits so IDs up to 8191 remain representable while leaving the
    // upper bits available for compact per-command metadata.
    static constexpr int HERO_ACTION_MASK = 0x1FFF;
    static constexpr int HERO_TARGET_SHIFT = 13;
    static constexpr int HERO_TARGET_MASK = 0x3;
    static constexpr int HERO_BARE_HANDS_BIT = 1 << 15;
    // Gene bits 16..19: physical camera row + 1 (0 = no hypothesis).
    // Bit 20: that participant's param5 candidate. Low command bits stay intact.
    static constexpr int HERO_CAMERA_ACTOR_SHIFT = 16;
    static constexpr int HERO_CAMERA_ACTOR_MASK = 0xF;
    static constexpr int HERO_CAMERA_PARAM5_BIT = 1 << 20;
    static constexpr int HERO_CAMERA_BITS = (HERO_CAMERA_ACTOR_MASK << HERO_CAMERA_ACTOR_SHIFT) | HERO_CAMERA_PARAM5_BIT;

    [[nodiscard]] static constexpr int PackHeroAction(const int action, const int target = -1,
                                                      const bool bareHands = false) noexcept {
        if (action < 0) return -1;
        const int encodedTarget = target >= 1 && target <= 3 ? target : 0;
        return (action & HERO_ACTION_MASK) | (encodedTarget << HERO_TARGET_SHIFT)
            | (bareHands ? HERO_BARE_HANDS_BIT : 0) | (action & HERO_CAMERA_BITS);
    }

    [[nodiscard]] static constexpr int HeroActionId(const int packed) noexcept {
        return packed < 0 ? packed : (packed & HERO_ACTION_MASK);
    }

    [[nodiscard]] static constexpr int HeroTargetId(const int packed) noexcept {
        if (packed < 0) return -1;
        const int target = (packed >> HERO_TARGET_SHIFT) & HERO_TARGET_MASK;
        return target == 0 ? -1 : target;
    }

    [[nodiscard]] static constexpr bool HeroBareHands(const int packed) noexcept {
        return packed >= 0 && (packed & HERO_BARE_HANDS_BIT) != 0;
    }

    [[nodiscard]] static constexpr int HeroCameraActor(const int packed) noexcept {
        return packed < 0 ? -1 : ((packed >> HERO_CAMERA_ACTOR_SHIFT) & HERO_CAMERA_ACTOR_MASK) - 1;
    }
    [[nodiscard]] static constexpr bool HeroCameraParam5(const int packed) noexcept {
        return packed >= 0 && (packed & HERO_CAMERA_PARAM5_BIT) != 0;
    }
    [[nodiscard]] static constexpr int WithCameraChoice(const int packed, const int actor, const bool param5) noexcept {
        return (packed & ~HERO_CAMERA_BITS) | ((actor + 1) << HERO_CAMERA_ACTOR_SHIFT)
            | (param5 ? HERO_CAMERA_PARAM5_BIT : 0);
    }

    struct SearchState {
        Player players[4]{};
        int position = 1;
        uint64_t nowState = 0;
        camera::RuntimeSnapshot cameraRuntime{};
    };

    struct ObservationCursor {
        int actionIndex = 0;
        int damageIndex = 0;
        bool matched = false;
        int observedTurn = 0;
    };

    // Single-turn continuation at the existing Main -> camera::Main boundary.
    // Evaluate the battle prefix once; replay only the camera suffix per branch.
    struct CameraContinuation {
        static constexpr std::size_t actionCapacity = 8;
        std::array<int32_t, actionCapacity> actions{};
        std::array<dq9::freecam::fast::BattleActorRef, actionCapacity> actors{}, targets{};
        std::array<std::uint8_t, actionCapacity> childCounts{};
        std::array<std::uint16_t, actionCapacity> lastChildActionIds{};
        int actionCount = 0;
        // Battle records visible before this camera, including terminal turns.
        struct Event { int action; int damage; bool enemy; };
        std::array<Event, actionCapacity> events{};
        int records = 0;
        int equipmentChanges = 0;
        bool ready = false;
        bool initiative = false;
        bool skyAttack = false;
    };

    static bool PrepareSearchTurn(const SearchState& source, SearchCommand command,
                                  SearchState* beforeCamera, CameraContinuation* continuation);
    static bool CompleteSearchCamera(SearchState* state, const CameraContinuation& continuation,
                                     int packedCommand, bool traceBoundaries = false);

    static bool InitializeSearchState(SearchState* state, const Player initialPlayers[4],
                                      int initialPosition = 1);
    [[nodiscard]] static bool IsHeroCommandSelectable(const SearchState& state,
                                                      SearchCommand command) noexcept;
    static bool StepSearchStateInPlace(SearchState* state, SearchCommand command,
                                       BattleResult* result = nullptr, bool traceBoundaries = false);
    static bool StepSearchState(const SearchState& source, SearchCommand command,
                                SearchState* destination,
                                BattleResult* result = nullptr, bool traceBoundaries = false);

    static bool
    Main(int *position, int RunCount, const int32_t Gene[350], Player (&players)[4],
         BattleResult* result, uint64_t seed, const int eActions[350], const int damages[350], int mode,
         uint64_t *NowState, int heroTargetOverride = -1, bool traceBoundaries = false,
          int heroActionOverride = -1, bool initializeCameraBattle = true,
          ObservationCursor* observationCursor = nullptr,
          CameraContinuation* continuation = nullptr);

    static std::string getActionName(int actionId);

    static int roundCustom(double value);

	static void ResetTurnProcessed();

	static int getTurnProcessed();

	static void processTurn();

	static void resetStartTurn();
	static int getStartTurn();


private:
	static void ProcessHealRage(const Player (&players)[4], int* position, bool kaisinn);
    static int ProcessMagicBurst(int *position);

    static void ProcessRage(int *position, int baseDamage, Player players[4], int defender);

    static void RecalculateBuff(Player players[4], int actor);

    static int CalculateMoreHealBase(const Player players[4], int actor);

    static int CalculateMidHealBase(const Player players[4], int actor);

    static int FUN_0208aecc(int *position, uint64_t *NowState);

    static void resetCombo(uint64_t *NowState);

    static double processCombo(int32_t Id, double damage, uint64_t *NowState);

    static int FUN_0207564c(int *position, int atk, int def);

    template<int Min, int Max, int Base>
    static int FUN_021e8458_typeC(int *position);

    template<int Difference>
    static int FUN_021e8458_typeD(int *position, float base);

    static int callAttackFun(int32_t Id, int *position, Player (&players)[4], int attacker, int defender,
                             uint64_t *NowState, bool targetWasGuardRedirect = false);

    static double FUN_021dbc04(int baseHp, double maxHp);

    static int ProcessEnemyRandomAction2A(int *position);


    static void process7A8(int *position, int baseDamage, Player players[4], int defender);
};


#endif //NEWDIRECTORY_BATTLEEMULATOR_H
