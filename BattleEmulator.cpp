//
// Created by Owner on 2024/02/05.
//

#include <cstdint>
#include <vector>
#include <iostream>
#include <cmath>
#include "BattleEmulator.h"
#include "DamageSources.h"

#include <array>

#include "lcg.h"
#include "Player.h"
#include "camera.h"
#include "debug.h"
#include "BattleResult.h"
#include "Equipment.h"
#include "InputBuilder.h"

static constexpr int CalculateHealBase(int healPower) {
    return 35 + static_cast<int>(std::max(0, healPower - 50) * 0.1317);
}


thread_local int preHP[3] = {0, 0, 0};

/**
 * @brief 状態データから現在のコンボ情報をリセットします。
 *
 * この関数は64ビット整数で管理されている現在の状態データ (NowState) に対して、
 * コンボに関連するビット領域 (bit 40-52) をクリアします。
 *
 * @param NowState 現在の状態を保持する64ビット整数へのポインタ。
 */
void inline BattleEmulator::resetCombo(uint64_t* NowState){
    (*NowState) &= ~(0xFFF00000000);
}

#if defined(BattleEmulatorLV19)
constexpr int kaisinnP = 500;
constexpr int baseHP = 103;
#elif defined(BattleEmulatorLV13)
constexpr int kaisinnP = 200;
constexpr int baseHP = 79;
#elif defined(erusionn_lv21)
constexpr int kaisinnP = 500;
constexpr int baseHP = 135;
constexpr double ShieldGuardP = 4.5;
constexpr double mitoreP = 0.1110;
constexpr int Ally_Level = 22;
#endif
constexpr double Enemy_level = 35.0;
constexpr int DragonSlashKaisinnP = kaisinnP / 2;
constexpr int WooshSlashKaisinnP = 100;
constexpr int multithrust3KaisinnP = DragonSlashKaisinnP / 3;
constexpr int multithrust4KaisinnP = DragonSlashKaisinnP / 4;

constexpr int determineTurn(const int level){
    return (level >= 10 && level <= 24)
               ? 6
               : (level >= 25 && level <= 49)
               ? 7
               : (level >= 50 && level <= 74)
               ? 8
               : (level >= 75 && level <= 99)
               ? 9
               : 0;
}

constexpr int SpecialChargeTurns = determineTurn(Ally_Level);


/**
 * @brief 味方のhpを基に、hpテーブルをコンパイル時に生成します。
 *
 * この関数は、基準値 (baseHP) を使用して縮小された割合に基づき整数値のテーブルを計算し、
 * それを配列として返します。
 *
 * @return 生成された9要素の整数配列。
 */
constexpr std::array<int, 9> makeProportionTable3(){
    std::array<int, 9> table{};
    // iを9から1までループし、対応する値を生成する
    for(int i = 9; i >= 1; --i){
        double multiplier = static_cast<double>(i) / 10.0;
        // base * multiplier の結果は正の数なので、static_cast<int>でfloor相当の効果が得られる
        int value = static_cast<int>(baseHP * multiplier);
        table[9 - i] = value + 1;
    }
    return table;
}

/**
 * @brief コンパイル時に生成されたHPの割合テーブル。
 *
 * 基準値 (baseHP) を使用して、割合に基づく9要素の整数値を含む配列。
 * この配列は makeProportionTable3 関数によって計算され、戦闘計算ロジックに利用されます。
 */
constexpr auto proportionTable3 = makeProportionTable3();

/**
 * @brief コンボ攻撃の処理を行い、ダメージ値を計算します。
 *
 * この関数は、現在の攻撃が直前の攻撃と連続しているかを判定し、コンボカウントに応じて
 * ダメージを増幅します。同時に内部状態を更新します。
 *
 * @param Id 攻撃を識別するための整数ID。
 * @param damage 基本となるダメージ値。
 * @param NowState 現在の状態を示す64ビット符号なし整数ポインタ。
 *
 * @return コンボの結果として増幅されたダメージ値。
 */
double BattleEmulator::processCombo(int32_t Id, double damage, uint64_t* NowState, bool update){
    // 上位32〜39ビット：前回の攻撃ID（0xffマスク）
    // 上位40〜43ビット：コンボカウンター（0xfマスク）
    auto previousAttack = ((*NowState) >> 32) & 0xff;
    auto comboCounter = ((*NowState) >> 40) & 0xf;

    if(previousAttack != 0 && previousAttack == Id){
        // 同一攻撃の場合
        if(update){
            ++comboCounter;
        }
        // updateがfalseの場合は、実際のカウンターに変動させず、現在の値に対して1回分追加した扱いにする
        const auto effectiveCombo = update
                                        ? static_cast<int>(comboCounter)
                                        : static_cast<int>(comboCounter) + 1;
        if(effectiveCombo == 2){
            damage *= 1.2;
        }
        else if(effectiveCombo == 3){
            damage *= 1.5;
        }
        else if(effectiveCombo >= 4){
            damage *= 2.0;
        }
    }
    else if(update){
        // 異なる攻撃の場合、updateがtrueなら新しい攻撃情報として設定
        previousAttack = Id;
        comboCounter = 1;
    }

    resetCombo(NowState);
    (*NowState) |= (previousAttack << 32);
    (*NowState) |= (comboCounter << 40);
    return damage;
}

/**
 * @brief 指定されたアクションIDに対応するアクション名を取得します。
 *
 * この関数は、渡されたアクションIDに基づいて適切なアクション名を文字列として返します。
 * 対応するIDが存在しない場合は、"Unknown Action" が返されます。
 *
 * @param actionId アクションを識別するID。
 * @return アクションIDに対応するアクション名の文字列。
 */
const char* BattleEmulator::getActionName(int actionId){
    switch(actionId){
        case BattleEmulator::BUFF:
            return "Buff";
        case BattleEmulator::ATTACK_ENEMY:
            return "Attack";
        case BattleEmulator::MEDICINAL_HERBS:
            return "Medicinal Herbs";
        case BattleEmulator::PARALYSIS:
            return "Paralysis";
        case BattleEmulator::CURE_PARALYSIS:
            return "Cure Paralysis";
        case BattleEmulator::ULTRA_HIGH_SPEED_COMBO:
            return "High-Speed Combo";
        case BattleEmulator::SKY_ATTACK:
            return "Sky Attack";
        case BattleEmulator::CRITICAL_ATTACK:
            return "Critical Attack";
        case BattleEmulator::LAUGH:
            return "Laugh";
        case BattleEmulator::DISRUPTIVE_WAVE:
            return "Disruptive Wave";
        case BattleEmulator::BURNING_BREATH:
            return "Burning Breath";
        case BattleEmulator::DARK_BREATH:
            return "Dark Breath";
        case BattleEmulator::MORE_HEAL:
            return "More Heal(hoimu)";
        case BattleEmulator::MIDHEAL:
            return "Mid Heal(behoimi)";
        case BattleEmulator::FREEZING_BLIZZARD:
            return "freezing blizzard";
        case BattleEmulator::MERA_ZOMA:
            return "Mera Zoma";
        case BattleEmulator::DOUBLE_UP:
            return "!Double up";
        case BattleEmulator::MULTITHRUST:
            return "Multithrust";

        case BattleEmulator::ATTACK_ALLY:
            return "Attack";
        case BattleEmulator::HEAL:
            return "Heal";
        case BattleEmulator::DEFENCE:
            return "Defence";

        case BattleEmulator::MAGIC_MIRROR:
            return "magic mirror";

        case BattleEmulator::LIGHTNING_STORM:
            return "Lightning Storm";
        case BattleEmulator::LULLAB_EYE:
            return "Lullab Eye";
        case BattleEmulator::SLEEPING:
            return "Sleeping";
        case BattleEmulator::CURE_SLEEPING:
            return "Cure Sleeping";

        case BattleEmulator::FULLHEAL:
            return "Full heal(behoma)";
        case BattleEmulator::DEFENDING_CHAMPION:
            return "Defense Champion"; //defending champion
        case BattleEmulator::PSYCHE_UP:
        case PSYCHE_UP_ALLY:
            return "Psyche up";
        case BattleEmulator::MEDITATION:
            return "Meditation";
        case BattleEmulator::MAGIC_BURST:
            return "magic Burst";
        case BattleEmulator::RESTORE_MP:
            return "Restore MP";
        case BattleEmulator::MERCURIAL_THRUST:
            return "Mercurial Thrust";
        case BattleEmulator::TURN_SKIPPED:
            return "**Turn Skipped**";

        case BattleEmulator::SAGE_ELIXIR:
            return "Sage Elixir";
        case BattleEmulator::ELFIN_ELIXIR:
            return "Elfin Elixir";
        case BattleEmulator::MAGIC_WATER:
            return "Magic Water";
        case BattleEmulator::GOSPEL_SONG:
            return "gospel song";
        case BattleEmulator::FLEE_ALLY:
            return "Flee";
        case BattleEmulator::POISON_ATTACK:
            return "Poison Attack";
        case BattleEmulator::KASAP:
            return "Kasap(rukanann)";
        case BattleEmulator::SPECIAL_MEDICINE:
            return "Special Medicine";
        case BattleEmulator::MIRACLE_SLASH:
            return "Miracle Slash";
        case BattleEmulator::SWEET_BREATH:
            return "Sweet Breath";
        case BattleEmulator::DECELERATLE:
            return "Deceleratle(bomi)";
        case BattleEmulator::SPECIAL_ANTIDOTE:
            return "!Special Antidote";
        case BattleEmulator::ACROBATIC_STAR:
            return "Acrobatic Star";
        case BattleEmulator::CRACKLE:
        case CRACKLE_ENEMY:
            return "Crackle";
        case WOOSH_ALLY:
            return "Woosh";
        case DRAGON_SLASH:
            return "Dragon Slash";
        case ITEM_USE:
            return "Item Use";
        case CRACK_ALLY:
            return "Crack";
        case DOUBLE_TROUBLE:
            return "Double Trouble";
        case ZAMMLE:
            return "Zammlle";
        case INACTIVE_ENEMY:
            return "Inactive";
        case BOOM:
            return "Boom";
        case WHIRLWIND:
            return "Whirlwind";
        case DAZZLE:
            return "Dazzle";
        case MAGIC_BARRIER:
            return "Magic Barrier";
        case INACTIVE_ALLY:
            return "Inactive";
        default:
            return "Unknown Action";
    }
}


thread_local int threadTurnProcessed = 0;
thread_local int startTurn = 0;

void BattleEmulator::resetStartTurn(){
    startTurn = 0;
}

int BattleEmulator::getStartTurn(){
    return startTurn;
}

// 照合専用。選択しただけで行動枠が来なかった場合は、今ターンの入力も未消費。
static inline bool allyInputEnded(const int32_t gene[350], int current, bool acted) noexcept {
    if (current < 0) return true;
    if (!acted) return false;
    const int next = current + 1;
    return next >= 350 || gene[next] == 0 || gene[next] == -1;
}

void BattleEmulator::ResetTurnProcessed(){
    threadTurnProcessed = 0;
}

int BattleEmulator::getTurnProcessed(){
    return threadTurnProcessed;
}

inline void BattleEmulator::processTurn(){
    // ここでturnProcessedをインクリメントする処理を追加
    threadTurnProcessed++;
}


//#endif

constexpr int AttackTable2B[6] = {
    BattleEmulator::CRACKLE_ENEMY, BattleEmulator::PSYCHE_UP,
    BattleEmulator::DOUBLE_TROUBLE, BattleEmulator::PSYCHE_UP,
    BattleEmulator::ATTACK_ENEMY, BattleEmulator::SWITCH_2A,
};
/**
 * @brief バトルシミュレーションのメイン処理。
 *
 * この関数は、プレイヤーと敵の各ターン（forループ1回）ごとに行動を計算し、
 * バトル状態およびダメージ結果を更新します。
 *
 * 各パラメーターの詳細は以下の通りです:
 *
 * @param position
 *   lcg.cppで定義している線形合同法(LCG)の乱数生成に使用する現在の乱数の位置を表すポインタです。
 *   バトルエミュレーション側では直接インクリメントする場合もありますが、各種乱数取得関数に渡すと
 *   自動的にlcg.cpp内でインクリメントされ、乱数生成と連動した値が提供されます。
 *
 * @param RunCount
 *   この関数内のforループの回数として扱われ、1ターンはループ1回分のシミュレーションに相当します。
 *
 * @param Gene
 *   各ターンで味方が実行すべき行動を示す固定長の遺伝子テーブルです。
 *   配列のインデックスはターン数-1に対応しており、固定長(350要素)としてペクターを使わない理由は高速化のためです。
 *
 * @param players
 *   戦闘のhpなどのステータスを保持するプレイヤー（および敵）の配列です。
 *   配列の先頭要素(index=0)は味方、index=1は敵を表し、各ターンで行動・HP更新等が行われます。
 *   これは参照渡しであるため、関数実行後に更新されます。
 *
 * @param result
 *   バトル結果の蓄積先として使用するstd::optional型の参照です。
 *   modeが -1 の場合にBattleResultへ結果を蓄積しますが、空のoptionalを渡すとセグメンテーション違反が発生するため注意が必要です。
 *   また、resultは生成コストがそれなりにかかるため、使用しないシナリオではなるべく避けるよう推奨します。
 *
 * @param seed
 *   ゲームバトルの初期乱数シードで、主にデバッグ時にデバッカーから参照するために使用されています。
 *
 * @param eActions
 *   敵の行動パターンを示す配列ですが、ブランチによっては使用される可能性もあるため、名残的に定義されています。
 *
 * @param damages
 *   mainでchar*[]から適切にパースされ、内部でint[]に変換された中間表現のダメージ配列です。
 *   この配列の各要素により、各ターンの必須の行動が指定されます。
 *   modeが0以上の場合、要求された中間表現と一致しなかった場合には即座にシミュレーションを終了します。
 *
 * @param mode
 *   シミュレーション実行モードを指定する整数値です。詳細は以下の通りです:
 *   - mode >= 0 : 総当たりシミュレーションモード（damagesが使用される）。
 *   - mode == -1: バトル結果がBattleResultに蓄積される記録モード。
 *   - mode == -2: 結果は記録せず、最速実行のみのモード。
 *
 * @param NowState
 *   内部シミュレーション状態をビット単位で管理する64ビット整数へのポインタです。
 *   この状態は内部でのみ管理され、外部から変更されることは想定していません。
 *   各ビットの用途は以下の通りです:
 *      - 0～3   : Current Rotation Table (4bit)
 *      - 4～7   : Rotation Internal State (4bit)
 *      - 8～11  : Free Camera State (4bit)
 *      - 12～31 : Turn Count Processed (20bit)
 *      - 32～39 : Combo Previous Attack Id (2byte)
 *      - 40～47 : Combo Counter (1byte)
 *   合計で6バイト分の情報を管理しています。main.cpp内の説明とも合わせてご参照ください。
 *
 * @return
 *   modeが0以上の場合、実行中の（damagesに沿った）シミュレーションが要求に一致している場合はtrue、
 *   それ以外の場合はfalseを返します。（modeが -1 または -2の場合、常にfalse）
 */
bool BattleEmulator::Main(int* position, int RunCount, const int32_t Gene[350], Player* players,
                          BattleResult* result,
                          uint64_t seed, const int eActions[350], const int damages[350], int mode,
                          uint64_t* NowState){
    resetCombo(NowState);
    bool player0_has_initiative = false;
    int genePosition = 0;
    int exCounter = 0;
    uint64_t tmpState = 0ull;
    int defenseFlag = false;

    auto startPos = static_cast<int>(((*NowState) >> 12) & 0xfffff);
    if(startPos != 0){
        startPos++;
        RunCount += startPos;
    }
    else{
        startPos = 1;
        RunCount++;
    }


    for(int counterJ = startPos; counterJ < RunCount; ++counterJ){
        processTurn();
        if(genePosition != -1){
            genePosition = counterJ - 1;
        }
        const bool stunCarriedIntoTurn = players[0].isStunned;
        bool equipmentChangedThisTurn = false;
        bool bareHandsThisTurn = players[0].defaultATK == SILYARUMANA_BARE_HANDS_ATK;
        if(genePosition != -1 && Gene[genePosition] != 0 && Gene[genePosition] != -1){
            const bool requestedBareHands = (Gene[genePosition] & ACTION_BARE_HANDS) != 0;
            const int requestedDefaultATK =
                requestedBareHands ? SILYARUMANA_BARE_HANDS_ATK : SILYARUMANA_EQUIPPED_ATK;
            if(!players[0].paralysis && !players[0].sleeping && !stunCarriedIntoTurn &&
               players[0].defaultATK != requestedDefaultATK){
                players[0].defaultATK = requestedDefaultATK;
                RecalculateBuff(players);
                equipmentChangedThisTurn = true;
                bareHandsThisTurn = requestedBareHands;
            }
        }
        //現在ターンを保存
        (*NowState) &= ~0xFFFFF000;
        (*NowState) |= (static_cast<uint64_t>(counterJ) << 12);

        if(players[0].dirtySpecialCharge){
            players[0].specialCharge = false;
            players[0].dirtySpecialCharge = false;
        }
        players[0].specialChargeTurn--;
        if(players[0].specialChargeTurn == -1){
            players[0].specialCharge = false;
        }

        resetCombo(NowState);

        tmpState = (*NowState);

#ifdef DEBUG2
        std::cout << "c: " << counterJ << ", " << (*position) << std::endl;
        if((*position) == 331){
            std::cout << "!!" << std::endl;
        }
#endif
        int ehp = players[1].hp;
        int ahp = players[0].hp;
        int amp = players[0].mp;

        players[0].defence = 1.0;

        int32_t actions[3] = {0, 0, 0};
        int actionsPosition = 0;
        float speed0 = players[0].speed * lcg::floatRand051_1(position);
        float speed1 = players[1].speed * lcg::floatRand051_1(position);

        // 素早さを比較
        if(speed0 > speed1){
            player0_has_initiative = true;
        }
        else{
            player0_has_initiative = false;
        }

        auto counter = 0;
        int enemyAction[2] = {0, 0};
        int preAction = 0;
        while(counter != 2){
            uint8_t state = (*NowState) & 0xf;
            enemyAction[counter] = ProcessEnemyRandomAction44(position);

            if(enemyAction[counter] == MAGIC_BARRIER && players[1].BarrierLevel >= 2){
                enemyAction[counter] = ATTACK_ENEMY;
            }
            if(enemyAction[counter] == DAZZLE && players[0].DazzleLevel >= 1){
                enemyAction[counter] = WHIRLWIND;
            }

            if(preAction != 0 && counter == 1 && enemyAction[0] == enemyAction[1]){
                if(enemyAction[1] == MAGIC_BARRIER){
                    enemyAction[1] = ATTACK_ENEMY;
                }
                else if(enemyAction[1] == BOOM){
                    enemyAction[1] = ATTACK_ENEMY;
                }
                else if(enemyAction[1] == WHIRLWIND){
                    enemyAction[1] = BOOM;
                }
                else if(enemyAction[1] == DAZZLE){
                    enemyAction[1] = WHIRLWIND;
                }
            }

            if(enemyAction[counter] == ATTACK_ENEMY){
                if (!players[1].rage) {
                    (*position)++; //0x02156874
                }
                (*position) += 2; //0x0216139c && 0x021613b0
            }
            if(enemyAction[counter] == BOOM || enemyAction[counter] == WHIRLWIND){
                (*position) += 2; //0x0216139c && 0x021613b0
            }
            if(enemyAction[counter] == ZAMMLE){
                if (!players[1].rage) {
                    (*position)++; //0x02156874
                }
            }
            if(counter == 0){
                (*position)++; //0x02160d64
            }
            preAction = enemyAction[counter];
            counter++;
        }

        int32_t actionTable = -1;

        if(genePosition != -1 && (Gene[genePosition] == 0 || Gene[genePosition] == -1)){
            genePosition = -1;
            //throw std::invalid_argument("GenePosition is invalid");
        }
        if(genePosition != -1 && Gene[genePosition] != 0 && Gene[genePosition] != -1){
            actionTable = Gene[genePosition] & ACTION_ID_MASK;
            // FLEE cannot be selected when rest is carried over into this turn.
            // Do not let its pre-action skip bypass the normal recovery path.
            if(actionTable == FLEE_ALLY &&
               (stunCarriedIntoTurn || players[0].sleeping || players[0].paralysis)){
                actionTable = ATTACK_ALLY;
            }
            if(actionTable == TURN_SKIPPED || actionTable == SLEEPING || actionTable == CURE_SLEEPING || actionTable ==
                CURE_PARALYSIS || actionTable == PARALYSIS){
                actionTable = ATTACK_ALLY;
            }
        }
        else{
            actionTable = ATTACK_ALLY;
        }


        if(actionTable == DEFENCE){
            players[0].defence = 0.5;
            defenseFlag = true;
        }
        else{
            defenseFlag = false;
        }

        if(!players[0].paralysis && actionTable == BattleEmulator::MERCURIAL_THRUST){
            player0_has_initiative = true;
        }

        // ソートされた結果を出力
        // 両者の処理を終えた場合（ターン末の毒など）は t == 2。
        int t;
        for(t = 0; t < 2; ++t){
            if(!Player::isPlayerAlive(players[1])){
                break;
            }
            if(!Player::isPlayerAlive(players[0])){
                break;
            }

            int basedamage = 0;
            if((t == 0 && !player0_has_initiative) || (t == 1 && player0_has_initiative)){
                for(int c : enemyAction){
                    //--------start_FUN_02158dfc-------
                    if(lcg::getPercent<100>(position) < mitoreP){
                        //0x021588ec
                        //次の乱数が90%以上(一致含む)なら見惚れないらしい。
                        int mitore = lcg::getPercent<100>(position); //0x02158964
                        if(mitore < 90){
                            c = INACTIVE_ENEMY;
                        }
                    }
                    (*position)++; //0x02159b10
                    //--------end_FUN_02158dfc-------
                    basedamage = callAttackFun(c, position, players, 1, 0, NowState);
                    actions[actionsPosition++] = c;

                    if(players[0].sleeping){
                        actionTable = SLEEPING;
                        players[0].defence = 1.0;
                    }

                    if(mode == -1){
                        auto def1 = -1;
                        if(players[0].BuffTurns > 0){
                            def1 = players[0].BuffTurns;
                        }
                        else if(players[0].BuffLevel != 0){
                            def1 = 0;
                        }

                        auto poi = -1;
                        if(players[0].PoisonTurn > 0){
                            poi = players[0].PoisonTurn;
                        }
                        else if(players[0].PoisonEnable == true){
                            poi = 0;
                        }

                        auto agl = -1;
                        if(players[0].speedTurn > 0){
                            agl = players[0].speedTurn;
                        }
                        else if(players[0].speedLevel != 0){
                            agl = 0;
                        }
                        else{
                            agl = -1;
                        }

                        BattleResult::add(result, c, basedamage, true,
                                          def1, poi, agl, counterJ - 1,
                                          player0_has_initiative, ehp,
                                          ahp, tmpState, players[0].specialChargeTurn, amp, defenseFlag);
                    }
                    else if(mode != -1 && mode != -2){
                        if(
                            c == ATTACK_ENEMY ||
                            c == MAGIC_BARRIER ||
                            c == WHIRLWIND ||
                            c == DAZZLE ||
                            c == BOOM
                        ){
                            if(damages[exCounter] == -1){
                                startTurn = counterJ;
                                return true;
                            }

                            if (c == WHIRLWIND) {
                                if (damages[exCounter] == InputBuilder::TYPE_WHIRLWIND) {
                                    exCounter++;
                                }
                                if (damages[exCounter] == InputBuilder::TYPE_INACTIVE) {
                                    if (players[0].isStunned){
                                        exCounter++;
                                    } else {
                                        return false;
                                    }
                                }
                            }else if(damages[exCounter] == InputBuilder::TYPE_MAGIC_BARRIER){
                                if(c != MAGIC_BARRIER){
                                    return false;
                                }
                                exCounter++;
                            }else if(damages[exCounter] == InputBuilder::TYPE_DAZZLE){
                                if(c != DAZZLE){
                                    return false;
                                }
                                exCounter++;
                            } else if(damages[exCounter] == InputBuilder::TYPE_BOOM){
                                if(c != BOOM){
                                    return false;
                                }
                                exCounter++;
                                if(!damage_source::matches(damages[exCounter++], basedamage, c, true)){
                                    return false;
                                }
                            }
                            else if(!damage_source::matches(damages[exCounter++], basedamage, c, true)){
                                return false;
                            }
                            if(damages[exCounter] == -1){
                                startTurn = counterJ;
                                // 照合済みの最後の一撃も、早期 return 前に HP に反映する。
                                Player::reduceHp(players[0], basedamage);
                                return Player::isPlayerAlive(players[0]) || allyInputEnded(Gene, genePosition, t == 1);
                            }
                        }
                    }

                    Player::reduceHp(players[0], basedamage);

                    //--------start_FUN_021594bc-------

                    if(Player::isPlayerAlive(players[0]) && Player::isPlayerAlive(players[1])){
                        (*position) += 1; //0x02159d40
                    }
                    else{
                        break;
                    }

                    if (players[1].rage) {
                        players[1].rageTurns--;
                        if (players[1].rageTurns <= 0) {
                            players[1].rage = false;
                        }
                    }

                    players[1].BarrierTurns--;
                    if(players[1].BarrierLevel != 0 && players[1].BarrierTurns <= 0){
                        //0x0215abdc ATK
                        const int probability[4] = {37, 62, 87, 100};
                        auto probability1 = probability[std::abs(players[1].BarrierTurns)];
                        auto probability2 = lcg::getPercent<100>(position);
                        if(probability1 >= (probability2 + (probability1 == 75 ? 1 : 0))){
                            players[1].BarrierLevel = 0;
                        }
                    }

                    //--------end_FUN_021594bc-------
                }
            }
            else{
                int32_t action = actionTable & ACTION_ID_MASK;
                auto skipTurn = false;
                if(action == SLEEPING && !player0_has_initiative && !players[0].sleeping){
                    skipTurn = true;
                }
                if(action == BattleEmulator::FLEE_ALLY){
                    skipTurn = true;
                }
                if(!skipTurn){
                    //--------start_FUN_02158dfc-------
                    if(!players[0].paralysis && !players[0].sleeping){
                        (*position) += 1;
                    }
                    else if(players[0].sleeping){
                        action = SLEEPING;
                        players[0].defence = 1.0;

                        players[0].sleepingTurn--;
                        if(players[0].sleepingTurn <= 0){
                            const int sleepTable[4] = {37, 62, 87, 100};
                            auto probability1 = sleepTable[std::abs(players[0].sleepingTurn)];
                            auto probability2 = lcg::getPercent<100>(position);
                            if(probability1 >= probability2){
                                players[0].sleeping = false;
                                players[0].sleepingTurn = 0;
                                action = CURE_SLEEPING;
                            }
                        }
                        else{
                            (*position)++;
                        }
                    }

                    if(players[0].isStunned){
                        players[0].isStunned = false;
                        players[0].defence = 1.0;
                        action = INACTIVE_ALLY;
                    }


                    //--------end_FUN_02158dfc-------
                    basedamage = callAttackFun(action, position, players, 0, 1, NowState);
                    actions[actionsPosition++] = action;

                    if(mode == -1){
                        auto def1 = -1;
                        if(players[0].BuffTurns > 0){
                            def1 = players[0].BuffTurns;
                        }
                        else if(players[0].BuffLevel != 0){
                            def1 = 0;
                        }

                        auto poi = -1;
                        if(players[0].PoisonTurn > 0){
                            poi = players[0].PoisonTurn;
                        }
                        else if(players[0].PoisonEnable == true){
                            poi = 0;
                        }

                        auto agl = -1;
                        if(players[0].speedTurn > 0){
                            agl = players[0].speedTurn;
                        }
                        else if(players[0].speedLevel != 0){
                            agl = 0;
                        }
                        else{
                            agl = -1;
                        }

                        int resultAction = action;
                        if(equipmentChangedThisTurn){
                            resultAction |= ACTION_EQUIPMENT_CHANGED;
                            if(bareHandsThisTurn){
                                resultAction |= ACTION_BARE_HANDS;
                            }
                        }
                        BattleResult::add(result, resultAction, basedamage, false,
                                          def1, poi, agl, counterJ - 1,
                                          player0_has_initiative, ehp, ahp,
                                          tmpState, players[0].specialChargeTurn, amp, defenseFlag);
                    }
                    if(action == HEAL || action == MORE_HEAL || action == MIDHEAL ||
                        action == FULLHEAL || action == SPECIAL_MEDICINE || action == GOSPEL_SONG || action ==
                        SPECIAL_ANTIDOTE){
                        if(action == SPECIAL_MEDICINE || action == SPECIAL_ANTIDOTE){
                            if(mode != -1 && mode != -2){
                                if(damages[exCounter] != InputBuilder::TYPE_PRE_SPECIAL_MEDICINE){
                                    return false;
                                }
                                exCounter++;

                                int currentDamage = damages[exCounter++];
                                if(currentDamage != InputBuilder::TYPE_SPECIAL_MEDICINE &&
                                    currentDamage != basedamage &&
                                    currentDamage != (players[0].maxHp - players[0].hp)){
                                    return false;
                                }
                                if(damages[exCounter] == -1){
                                    startTurn = counterJ;
                                    return true;
                                }
                            }
                        }
                        Player::heal(players[0], basedamage);
                    }
                    else{
                        Player::reduceHp(players[1], basedamage);

                        if(mode != -1 && mode != -2){
                            if (!Player::isPlayerAlive(players[1]) && !allyInputEnded(Gene, genePosition, true)) return false;
                            if(damages[exCounter] == InputBuilder::TYPE_PSYCHE_UP_ALLY){
                                if(action != PSYCHE_UP_ALLY){
                                    return false;
                                }
                                exCounter++;
                                if(damages[exCounter] == -1){
                                    startTurn = counterJ;
                                    return true;
                                }
                            }
                            else if(damages[exCounter] == InputBuilder::TYPE_BUFF_ALLY){
                                if(action != BUFF){
                                    return false;
                                }
                                exCounter++;
                                if(damages[exCounter] == -1){
                                    startTurn = counterJ;
                                    return true;
                                }
                            }
                            else if(action == ATTACK_ALLY || action == MIRACLE_SLASH || action == MULTITHRUST){
                                if(damages[exCounter] == -1){
                                    startTurn = counterJ;
                                    return true;
                                }
                                //int need = ;
                                if(damages[exCounter++] != -6) return false;
                                if(!damage_source::matches(damages[exCounter++], basedamage, action, false)){
                                    return false;
                                }
                                if(damages[exCounter] == -1){
                                    startTurn = counterJ;
                                    return true;
                                }
                            }
                        }
                    }
                    //--------start_FUN_021594bc-------
                    if(Player::isPlayerAlive(players[0]) && Player::isPlayerAlive(players[1])){
                        (*position) += 1;
                        //TODO: 順序調べる


                        players[0].DazzleTurns--;
                        if(players[0].DazzleLevel != 0 && players[0].DazzleTurns <= 0){
                            //0x02159f20 Dazzle
                            const int probability[4] = {37, 63, 87, 100}; //100以外全部.5
                            auto probability1 = probability[std::abs(players[0].DazzleTurns)];
                            auto probability2 = lcg::getPercent<100>(position);
                            if(probability1 >= (probability2)){
                                players[0].DazzleLevel = 0;
                            }
                        }

                        players[0].AtkBuffTurn--;
                        if(players[0].AtkBuffLevel != 0 && players[0].AtkBuffTurn <= 0){
                            //0x0215a804 ATK
                            const int probability[4] = {62, 75, 87, 100};
                            auto probability1 = probability[std::abs(players[0].AtkBuffTurn)];
                            auto probability2 = lcg::getPercent<100>(position);
                            if(probability1 >= (probability2 + (probability1 == 75 ? 1 : 0))){
                                players[0].AtkBuffLevel = 0;
                                RecalculateBuff(players);
                            }
                        }
                        players[0].BuffTurns--;
                        if(players[0].BuffLevel != 0 && players[0].BuffTurns <= 0){
                            //0x0215a8a8 DEF
                            const int probability[4] = {62, 75, 87, 100};
                            auto probability1 = probability[std::abs(players[0].BuffTurns)];
                            auto probability2 = lcg::getPercent<100>(position);
                            if(probability1 >= (probability2 + (probability1 == 75 ? 1 : 0))){
                                players[0].BuffLevel = 0;
                                RecalculateBuff(players);
                            }
                        }
                    }
                }
                else{
                    if(mode == -1){
                        auto def1 = -1;
                        if(players[0].BuffTurns > 0){
                            def1 = players[0].BuffTurns;
                        }
                        else if(players[0].BuffLevel != 0){
                            def1 = 0;
                        }

                        auto poi = -1;
                        if(players[0].PoisonTurn > 0){
                            poi = players[0].PoisonTurn;
                        }
                        else if(players[0].PoisonEnable == true){
                            poi = 0;
                        }

                        auto agl = -1;
                        if(players[0].speedTurn > 0){
                            agl = players[0].speedTurn;
                        }
                        else if(players[0].speedLevel != 0){
                            agl = 0;
                        }
                        else{
                            agl = -1;
                        }

                        int resultAction = action;
                        if(equipmentChangedThisTurn){
                            resultAction |= ACTION_EQUIPMENT_CHANGED;
                            if(bareHandsThisTurn){
                                resultAction |= ACTION_BARE_HANDS;
                            }
                        }
                        BattleResult::add(result, resultAction, 0, false,
                                          def1, poi, agl, counterJ - 1,
                                          player0_has_initiative, ehp, ahp,
                                          tmpState, players[0].specialChargeTurn, amp, defenseFlag);
                    }
                }
            }
            //--------end_FUN_021594bc-------
        }

        // 0x0215bd64 毒のダメージ処理
        if(players[0].PoisonTurn != -1){
            players[0].PoisonTurn++;
        }
        if(players[0].PoisonEnable == true){
            Player::reduceHp(players[0], players[0].maxHp >> 4); // 16分の1
        }

        if(Player::isPlayerAlive(players[0]) && Player::isPlayerAlive(players[1])){
            (*position) += 1;
        }
        camera::Main(position, actions, NowState);

#ifdef DEBUG2
        //DEBUG_COUT2((*position));
        if((*position) == 395){
            //std::cout << "!!" << std::endl;
        }
#endif

        if (!Player::isPlayerAlive(players[0]) || !Player::isPlayerAlive(players[1])) {
            if (mode == -1 || mode == -2 || damages[exCounter] != -1) return false;
            if (!allyInputEnded(Gene, genePosition, t == 2 || player0_has_initiative)) return false;
            startTurn = counterJ;
            return true;
        }
    }
    if(mode != -1 && mode != -2){
        return damages[exCounter] == -1;
    }
    else{
        return false;
    }
}

double BattleEmulator::FUN_021dbc04(int baseHp, int maxHp){
    auto hp = static_cast<double>(baseHp);
    if(hp == 0){
        return 0;
    }
    return hp / static_cast<double>(maxHp);
}

//コンパイラが毎回コピーするコードを生成するからグローバルスコープに追い出しとく
constexpr int proportionTable2[9] = {90, 90, 64, 32, 16, 8, 4, 2, 1}; //最後の項目を調べるのは手動　P:\lua\isilyudaru\hissatuteki.lua
// double proportionTable1[9] = {0.9, 0.8, 0.7, 0.6, 0.5, 0.4, 3.0, 0.2, 0.1};// 21/70が2.99999...になるから最初から20/70より大きい2.89にしちゃう
constexpr double Enemy_TensionTable[4] = {1.3, 2.0, 3.0, 4.5};
constexpr double Ally_TensionTable[4] = {1.5, 2.5, 4.0, 6.0};

constexpr int TensionLevel = 1 + static_cast<int>(Enemy_level / 10.0);
constexpr int Ally_TensionLevel = 1 + static_cast<int>(Ally_Level / 10.0);
/*
<?php
$base = 103;
$results = [];

for ($i = 9; $i >= 1; $i--) {
    $multiplier = $i / 10;
    $result = floor($base * $multiplier) + 1;
    $results[] = $result;
}

echo implode(", ", $results);
?>
*/


/**
 * @brief 各種バトルアクションを実行する関数。
 *
 * この関数は、指定された特技や行動 (Id) に基づいて、バトル中の攻撃や回復などの
 * 各種アクションを実行します。アクションの結果に応じてプレイヤーのステータス、
 * 立ち位置、特殊効果などが変更されます。
 *
 * @param Id 行動の種類を示す32ビット整数。各ケースに対応した特定のアクションを示します。
 * @param position 現在のlcgの位置を保持するポジションへのポインタ。
 * @param players プレイヤーデータを保持するPlayer構造体の配列。
 * @param attacker 攻撃者のインデックス (0または1)。
 * @param defender 防御者のインデックス (0または1)。
 * @param NowState 現在のバトル状態を保持する64ビット整数へのポインタ。
 * @return 実行した行動による最終的なダメージ総量を返します。
 */
int BattleEmulator::callAttackFun(int32_t Id, int* position, Player* players, int attacker, int defender,
                                  uint64_t* NowState){
    for(int j = 0; j < 2; ++j){
        preHP[j] = players[j].hp;
    }
    int baseDamage = 0;
    double tmp = 0;
    double tmp1 = 0;
    bool kaisinn = false;
    bool hasKaisinn = false;
    bool kaihi = false;
    bool tate = false;
    int OffensivePower = players[attacker].defaultATK;
    int percent_tmp;
    auto totalDamage = 0;
    auto attackCount = 0;
    bool defenseFlag = false; //防御した場合0x021e81a0のほうが優先度高いらしい。なんで
    switch(Id & 0xffff){
        case MAGIC_BARRIER: {
            (*position) += 2;
            (*position)++; //会心　0x02158584
            (*position)++; //0x021ec6f8
            (*position)++; //回避 0x02157f58
            FUN_0207564c(position, players[attacker].atk, players[attacker].def);
            (*position)++; //特技固有の処理？ 0x021e54fc
            players[attacker].BarrierTurns = 6;
            players[attacker].BarrierLevel++;
            break;
        }
        case DAZZLE: {
            (*position) += 2;
            (*position)++; //会心 0x02158584
            (*position)++; //関係ない 0x021ec6f8
            if(lcg::getPercent<100>(position) < 62){
                //0x02157f58 回避
                baseDamage = FUN_0207564c(position, players[attacker].atk, players[defender].def);
                if(baseDamage == 0){
                    baseDamage = lcg::getPercent<2>(position); // 0x021e81a0
                }

                if(baseDamage != 0){
                    //TODO 0ダメージのときの消費を調べる
                    (*position)++; //0x021e54fc
                }
                players[defender].DazzleTurns = 5;
                players[0].DazzleLevel++;
            }
            process7A8(position, 0, players, defender);
            baseDamage = 0;
            break;
        }
        case BattleEmulator::INACTIVE_ENEMY:
        case BattleEmulator::INACTIVE_ALLY:
            (*position) += 2;
            (*position)++; //関係ない
            (*position)++; //会心
            (*position)++; //回避
            baseDamage = FUN_0207564c(position, players[attacker].defaultATK, players[attacker].def);
            if(baseDamage == 0){
                baseDamage = lcg::getPercent<2>(position); //0x021e81a0
            }
            if(baseDamage != 0){
                (*position)++; //不明 0x021e54fc
            }
            players[attacker].TensionLevel = 0;
            baseDamage = 0;
            break;
        case MIDHEAL:{
            auto nomp = false;
            if(players[attacker].mp <= 0){
                nomp = true;
            }
            players[attacker].mp -= 4;
            (*position) += 2;
            (*position)++; //0x021ec6f8 不明
            if (lcg::getPercent<10000>(position) < 100) {
                kaisinn = true;
            }
            (*position)++; //回避

            baseDamage = FUN_021e8458_typeD<10>(position, CalculateMidHealBase(players));
            if (kaisinn) {
                tmp1 = baseDamage * lcg::floatRand<15, 20, 10>(position); //TODO
            } else {
                tmp1 = baseDamage;
            }


            if (players[attacker].TensionLevel != 0) {
                //TODO ダメージが正しいか調べる 特殊県産式の引数も調べる https://dragonquest9.com/?%E3%83%80%E3%83%A1%E3%83%BC%E3%82%B8%E3%81%AB%E3%81%A4%E3%81%84%E3%81%A6#tension
                tmp = baseDamage * Ally_TensionTable[players[attacker].TensionLevel - 1];
                tmp += (players[attacker].TensionLevel * Ally_TensionLevel);
                players[attacker].TensionLevel = 0;
            } else {
                tmp = baseDamage;
            }

            if (kaisinn) {
                if (tmp * 1.2000 <= tmp1) {
                    tmp = tmp1;
                } else {
                    tmp *= 1.2000;
                }
            }

            baseDamage = static_cast<int>(floor(tmp));

            (*position)++; //不明
            if (!players[attacker].specialCharge) {
                (*position)++; //関係ない
            }
            //0x021eb8c8, randIntRange: 0x021eb8f0 怒り狂っている場合←の消費が発生しない。
            if (!players[1].rage) {
                (*position)++;
            }
            (*position)++; //?
            if(kaisinn){
                if(!players[1].rage){
                    auto p = lcg::getPercent<100>(position);
                    auto turns2 = lcg::intRangeRand(position, 3, 4);
                    if (p < 75) {
                        players[attacker].rage = true;
                        players[attacker].rageTurns = turns2;
                    }
                    // (*position)++; //会心時特殊処理　0x021e54fc
                    // (*position)++; //会心時特殊処理　0x021eb8c8
                }
                else{
                    (*position)++; //会心時特殊処理　既に怒り狂ってる場合は1消費になる
                }
            }
            if (!players[0].paralysis) {
                if (!players[attacker].specialCharge && lcg::getPercent<100>(position) < 1) {
                    players[attacker].specialCharge = true;
                    players[attacker].specialChargeTurn = SpecialChargeTurns;
                }
            }
            resetCombo(NowState);
            if(nomp){
                baseDamage = 0;
            }
            break;
        }
        case MULTITHRUST: {
            auto nomp = false;
            if(players[attacker].mp <= 0){
                nomp = true;
            }
            players[attacker].mp -= 4;
            attackCount = lcg::intRangeRand(position, 3, 4);
            (*position)++;
            (*position) += attackCount;
            hasKaisinn = false;
            for(int i = 0; i < attackCount; ++i){
                bool dazzle = false;
                kaihi = false;
                kaisinn = false;
                (*position)++; //0x021ec6f8 不明
                if(attackCount == 4){
                    if(lcg::getPercent<10000>(position) < multithrust4KaisinnP){
                        kaisinn = true;
                        hasKaisinn = true;
                    }
                }
                else{
                    if(lcg::getPercent<10000>(position) < multithrust3KaisinnP){
                        kaisinn = true;
                        hasKaisinn = true;
                    }
                }
                // if(lcg::getPercent(position, 100) < 0){
                //     kaihi = true;
                // }
                // else{
                //     (*position)++; //盾ガード 0x021586fc 0%
                // }
                (*position)++; //みかわし 0x021587b0 0%
                (*position)++; //盾ガード 0x021586fc 0%
                (*position)++; //ニセ回避 0x02157f58 100%
                if(players[attacker].DazzleLevel != 0){
                    if(lcg::getPercent(position, 8) < 5){
                        dazzle = true;
                    }
                }
                if(!dazzle){
                    baseDamage = FUN_0207564c(position, players[attacker].atk, players[defender].def);

                    tmp = floor(baseDamage * 0.5);

                    if(kaisinn == true){
                        tmp1 = tmp * lcg::floatRand<15, 20, 10>(position);
                    }

                    if(players[attacker].TensionLevel != 0){
                        //TODO ダメージが正しいか調べる 特殊県産式の引数も調べる https://dragonquest9.com/?%E3%83%80%E3%83%A1%E3%83%BC%E3%82%B8%E3%81%AB%E3%81%A4%E3%81%84%E3%81%A6#tension
                        tmp *= Ally_TensionTable[players[attacker].TensionLevel - 1];
                        tmp += (players[attacker].TensionLevel * Ally_TensionLevel);
                    }

                    if(kaisinn){
                        if(tmp * 1.2000 <= tmp1){
                            tmp = tmp1;
                        }
                        else{
                            tmp *= 1.2000;
                        }
                    }
                    baseDamage = static_cast<int>((tmp));
                }


                if(players[defender].TensionLevel == 4){
                    tmp = baseDamage * 0.5;
                    baseDamage = static_cast<int>((tmp));
                }

                if(!kaihi && !dazzle){
                    ProcessRage(position, baseDamage, players);
                    (*position)++; //目を覚ました
                    (*position)++; //不明 0x021e54fc
                }
                else{
                    baseDamage = 0;
                }

                preHP[1] = std::max(0, preHP[1] - baseDamage);
                totalDamage += baseDamage;
                if(preHP[1] <= 0){
                    return totalDamage;
                }
            }
            if(hasKaisinn){
                auto p = lcg::getPercent<100>(position);
                auto turns2 = lcg::intRangeRand(position, 3, 4);
                if (p < 75) {
                    players[attacker].rage = true;
                    players[attacker].rageTurns = turns2;
                }
            }
            if(preHP[1] > 0){
                if(!players[attacker].specialCharge && lcg::getPercent<100>(position) < 1){
                    players[attacker].specialCharge = true;
                    players[attacker].specialChargeTurn = SpecialChargeTurns;
                }
            }
            //0x021ec6f8が多分の残りの攻撃回数だけ発生する

            if(players[attacker].TensionLevel != 0){
                players[attacker].TensionLevel = 0;
            }
            if(nomp){
                return 0;
            }

            resetCombo(NowState);
            return totalDamage;
        }
        case PSYCHE_UP_ALLY:
            (*position) += 2;
            (*position)++; // 0x021ec6f8
            (*position)++; // 0x02158584 会心
            (*position)++; // 0x02157f58 偽回避
            baseDamage = FUN_0207564c(position, players[attacker].defaultATK, players[attacker].def);
            if(baseDamage == 0){
                (*position)++; //1a8
            }
            if(players[attacker].TensionLevel < 3 || (players[attacker].TensionLevel == 3 && lcg::getPercent(
                    position, 2) ==
                0)){
                //0x02087fb4 テンション
                players[attacker].TensionLevel++;
            }
            if(!players[0].specialCharge && !players[0].sleeping && !players[0].paralysis && !players[0].isStunned){
                (*position)++; //0x021ed7a8 必殺チャージ(敵) 0%
                if(lcg::getPercent<100>(position) < 1){
                    //0x021edaf4
                    players[attacker].specialCharge = true;
                    players[attacker].specialChargeTurn = SpecialChargeTurns;
                }
            }
            baseDamage = 0;
            resetCombo(NowState);
            break;
        case ZAMMLE:
            (*position) += 2;
            (*position)++; // 0x021ec6f8
            (*position)++; // 会心
            (*position)++; // 回避
            baseDamage = FUN_021e8458_typeD<15>(position, 40.0);

            //テンションのほうが先
            if(players[attacker].TensionLevel != 0){
                //TODO ダメージが正しいか調べる 特殊県産式の引数も調べる https://dragonquest9.com/?%E3%83%80%E3%83%A1%E3%83%BC%E3%82%B8%E3%81%AB%E3%81%A4%E3%81%84%E3%81%A6#tension
                tmp = baseDamage * Enemy_TensionTable[players[attacker].TensionLevel - 1];
                tmp += (players[attacker].TensionLevel * TensionLevel);
                players[attacker].TensionLevel = 0;
            }
            else{
                tmp = static_cast<double>(baseDamage);
            }

            tmp = Equipments::applyDamageReduction(tmp, Attribute::Darkness);

            if(!players[0].paralysis && !players[0].sleeping && !players[0].isStunned){
                tmp *= players[defender].defence;
            }

            if(players[defender].TensionLevel == 4){
                tmp *= 0.5;
            }

            baseDamage = static_cast<int>((tmp));

            (*position)++; // 0x021e54fc
            process7A8(position, baseDamage, players, defender);
            break;
        case BattleEmulator::DOUBLE_TROUBLE:
            (*position) += 2;
            for(int i = 0; i < 2; ++i){
                if(preHP[defender] > totalDamage){
                    //hp0時特殊消費
                    defenseFlag = false;
                    kaihi = false;
                    tate = false;
                    (*position)++; // アクロバットスターとか

                    (*position)++; //会心
                    if(!players[0].paralysis && !players[0].sleeping && !players[0].isStunned){
                        if(lcg::getPercent<100>(position) < 2){
                            // = 10%
                            kaihi = true;
                        }
                        if(!kaihi && lcg::getPercent<100>(position) < ShieldGuardP){
                            //TODO 盾の条件調べる 盾ガード
                            tate = true;
                        }
                    }
                    (*position)++; //回避

                    baseDamage = FUN_0207564c(position, players[attacker].atk, players[defender].def);

                    if(kaihi || tate){
                        if(!players[0].paralysis && !players[0].sleeping && !players[0].specialCharge && !players[0].isStunned){
                            (*position)++; //0x021ed7a8
                        }
                        baseDamage = 0;
                    }
                    else{
                        tmp = floor(baseDamage * 0.75);

                        if(baseDamage != 0){
                            tmp = processCombo(Id & 0xffff, tmp, NowState, i == 1);
                            tmp = floor(tmp);
                        }

                        if(players[attacker].TensionLevel != 0){
                            //TODO ダメージが正しいか調べる 特殊県産式の引数も調べる https://dragonquest9.com/?%E3%83%80%E3%83%A1%E3%83%BC%E3%82%B8%E3%81%AB%E3%81%A4%E3%81%84%E3%81%A6#tension
                            tmp *= Enemy_TensionTable[players[attacker].TensionLevel - 1];
                            tmp += (players[attacker].TensionLevel * TensionLevel);
                        }

                        baseDamage = static_cast<int>((tmp));
                        if(baseDamage == 0){
                            //&& players[0].defence != 0.1
                            baseDamage = lcg::getPercent<2>(position); //TODO: 0x021e81a0
                            if(baseDamage == 1){
                                defenseFlag = true;
                            }
                        }
                        tmp = static_cast<double>(baseDamage);
                        if(!defenseFlag && !players[0].paralysis && !players[0].sleeping && !players[0].isStunned){
                            tmp = tmp * players[defender].defence;
                        }
                        baseDamage = static_cast<int>((tmp));

                        if(players[defender].TensionLevel == 4){
                            tmp = baseDamage * 0.5;
                            baseDamage = static_cast<int>((tmp));
                        }

                        if(baseDamage != 0){
                            (*position)++; //目を覚ました
                            (*position)++; //不明
                        }


                        if(baseDamage != 0 && players[0].sleeping){
                            players[0].sleeping = false;
                            players[0].sleepingTurn = -1;
                        }

                        //hp0時特殊消費
                        if(preHP[defender] > (totalDamage + baseDamage)){
                            process7A8(position, baseDamage, players, defender);
                        }
                    }
                }
                else{
                    //hp0時特殊消費
                    baseDamage = 0;
                    (*position)++; //0x021ec6f8
                }
                totalDamage += baseDamage;
            }

            if(players[attacker].TensionLevel != 0){
                players[attacker].TensionLevel = 0;
            }
            return totalDamage;
        case PSYCHE_UP:
            (*position) += 2;
            (*position)++; //不明
            (*position)++; //会心
            (*position)++; //ニセ回避 0x02157f58
            FUN_0207564c(position, players[attacker].defaultATK, players[attacker].def);
            if(players[attacker].TensionLevel < 3 || (players[attacker].TensionLevel == 3 && lcg::getPercent<2>(position) == 0)){
                //0x02087fb4 テンション
                players[attacker].TensionLevel++;
            }
            baseDamage = 0;
            resetCombo(NowState);
            break;
        case BattleEmulator::BUFF:{
            auto nomp = false;
            if(players[attacker].mp <= 0){
                nomp = true;
            }
            players[attacker].mp -= 3;
            (*position) += 2;
            (*position)++; // 関係ない
            (*position)++; // 会心判定
            (*position)++; // 回避

            baseDamage = FUN_0207564c(position, players[attacker].defaultATK, players[attacker].def);
            if(baseDamage == 0){
                baseDamage = lcg::getPercent<2>(position); //0x021e81a0
            }
            if(baseDamage != 0){
                (*position)++; //不明 0x021e54fc
            }

            if(!players[0].specialCharge && !players[0].sleeping && !players[0].paralysis && !players[0].isStunned){
                (*position)++; //0x021ed7a8 必殺チャージ(敵) 0%
                if(lcg::getPercent<100>(position) < 1){
                    //0x021edaf4
                    players[attacker].specialCharge = true;
                    players[attacker].specialChargeTurn = SpecialChargeTurns;
                }
            }

            if(players[0].BuffLevel != 2 && !nomp){
                players[0].BuffLevel++;
                players[0].BuffTurns = 7;
                RecalculateBuff(players);
            }

            baseDamage = 0;
            resetCombo(NowState);
            break;
        }
        case BattleEmulator::DOUBLE_UP:
            (*position) += 2;
            (*position)++; //関係ない
            (*position)++; //会心
            (*position)++; //回避
            baseDamage = FUN_0207564c(position, players[attacker].defaultATK, players[attacker].def);
            if(baseDamage == 0){
                baseDamage = lcg::getPercent<2>(position); //0x021e81a0
            }
            (*position)++; //かぶとわりの判定　0x021e3e7c
            if(baseDamage != 0){
                (*position)++; //不明 0x021e54fc
            }
            if(!players[attacker].specialCharge){
                (*position)++; //必殺(敵)　0x021ed7a8
                if(!players[0].paralysis){
                    if(lcg::getPercent<100>(position) < 1){
                        players[attacker].specialCharge = true;
                        players[attacker].specialChargeTurn = SpecialChargeTurns;
                    }
                }
            }

            if(players[0].AtkBuffLevel != 2){
                players[0].AtkBuffLevel += 2;
                players[0].AtkBuffLevel = std::min(players[0].AtkBuffLevel, 2);
                players[0].AtkBuffTurn = 6;
            }

            if(players[0].BuffLevel != -2){
                players[0].BuffLevel--;
                players[0].BuffTurns = 7;
            }

            RecalculateBuff(players);
            resetCombo(NowState);
            baseDamage = 0;
            break;
        case BOOM:
            (*position) += 2;
            (*position)++; //会心
            (*position)++; //関係ない 0x021ec6f8
            (*position)++; //偽回避 0x02157f58
            baseDamage = FUN_021e8458_typeD<8>(position, 43);

            tmp = Equipments::applyDamageReduction(baseDamage, Attribute::ThunderExplosion);
            (*position)++; //武器固有の処理 0x021e54fc
            if(players[defender].TensionLevel == 4){
                tmp *= 0.5;
            }

            baseDamage = static_cast<int>((tmp));
            process7A8(position, baseDamage, players, defender);
            resetCombo(NowState);
            break;
        case CRACKLE_ENEMY:
            (*position) += 2;
            (*position)++; //会心
            (*position)++; //関係ない 0x021ec6f8
            if(!players[0].paralysis && !players[0].sleeping && !players[0].isStunned){
                //TODO
                if(lcg::getPercent<100>(position) < ShieldGuardP){
                    //盾ガード 0x021586fc
                    tate = true;
                }
            }
            (*position)++; //偽回避 0x02157f58
            baseDamage = FUN_021e8458_typeD<8>(position, 33);

            //テンションのほうが先
            if(players[attacker].TensionLevel != 0){
                //TODO ダメージが正しいか調べる 特殊県産式の引数も調べる https://dragonquest9.com/?%E3%83%80%E3%83%A1%E3%83%BC%E3%82%B8%E3%81%AB%E3%81%A4%E3%81%84%E3%81%A6#tension
                tmp = baseDamage * Enemy_TensionTable[players[attacker].TensionLevel - 1];
                tmp += (players[attacker].TensionLevel * TensionLevel);
                players[attacker].TensionLevel = 0;
            }
            else{
                tmp = static_cast<double>(baseDamage);
            }

            tmp = Equipments::applyDamageReduction(tmp, Attribute::Ice);
            if(!tate){
                (*position)++; //武器固有の処理 0x021e54fc
            }
            else{
                tmp = 0.0;
            }

            if(!players[0].paralysis && !players[0].sleeping && !players[0].isStunned){
                tmp *= players[defender].defence;
            }
            if(players[defender].TensionLevel == 4){
                tmp *= 0.5;
            }

            baseDamage = static_cast<int>((tmp));

            process7A8(position, baseDamage, players, defender);
            resetCombo(NowState);
            break;
        case SPECIAL_MEDICINE:
        case SPECIAL_ANTIDOTE:
            (*position) += 2;
            (*position)++; //0x021ec6f8 不明
            (*position)++; //0x02158584 会心
            (*position)++; //0x02157f58 ニセ回避
            baseDamage = FUN_021e8458_typeC<105, 105, 15>(position);
            (*position)++; //0x021e54fc
            if(!players[0].specialCharge){
                (*position)++; //0x021ed7a8
                if(lcg::getPercent<100>(position) < 1){
                    //0x021edaf4
                    players[attacker].specialCharge = true;
                    players[attacker].specialChargeTurn = SpecialChargeTurns;
                }
            }
            if((Id & 0xffff) == SPECIAL_ANTIDOTE){
                players[attacker].PoisonEnable = false;
                players[attacker].PoisonTurn = -1;
                players[attacker].SpecialAntidoteCount--;
            }
            else{
                players[attacker].SpecialMedicineCount--;
            }
            resetCombo(NowState);
            break;
        case MAGIC_WATER:
            players[attacker].MagicWaterCount--;
            (*position) += 2;
            (*position)++; //0x021ec6f8 不明
            (*position)++; //0x02158584 会心
            (*position)++; //0x02157f58 ニセ回避
            baseDamage = FUN_021e8458_typeC<33, 33, 3>(position);
            (*position)++; //不明 0x021e54fc
            if(!players[attacker].specialCharge){
                (*position)++; //0x021ed7a8
                if(lcg::getPercent<100>(position) < 1){
                    //0x021edaf4
                    players[attacker].specialCharge = true;
                    players[attacker].specialChargeTurn = SpecialChargeTurns;
                }
            }
            players[attacker].mp += baseDamage;
            players[attacker].mp = std::min(players[attacker].mp, players[attacker].maxMp);
            baseDamage = 0;
            resetCombo(NowState);
            break;
        case BattleEmulator::DEFENCE:
            (*position) += 2;
            (*position)++; //関係ない
            (*position)++; //会心
            (*position)++; //回避
            baseDamage = FUN_0207564c(position, players[attacker].defaultATK, players[attacker].def);
            if(baseDamage == 0){
                baseDamage = lcg::getPercent<2>(position); //0x021e81a0
            }
            if(baseDamage != 0){
                (*position)++; //不明 0x021e54fc
            }
            if(!players[attacker].specialCharge && !players[attacker].sleeping && !players[attacker].paralysis){
                (*position)++; //必殺チャージ(敵) 0x021ed7a8
                if(lcg::getPercent<100>(position) < 1){
                    //0x021edaf4
                    players[attacker].specialCharge = true;
                    players[attacker].specialChargeTurn = SpecialChargeTurns;
                }
            }
            baseDamage = 0;
            resetCombo(NowState);
            break;
        case WHIRLWIND:
            (*position) += 2;
            (*position)++; //会心
            (*position)++; //不明
            if(lcg::getPercent<100>(position) < 38){
                if(players[defender].TensionLevel != 4){
                    players[defender].isStunned = true;
                    players[defender].TensionLevel = 0;
                }
                baseDamage = FUN_0207564c(position, players[attacker].atk, players[defender].def);
                if(baseDamage == 0){
                    baseDamage = lcg::getPercent<2>(position); //1a8
                }
                if(baseDamage != 0){
                    (*position)++; //0x021e54fc
                }
            }
            baseDamage = 0;
            process7A8(position, 0, players, defender);
            break;
        case BattleEmulator::ATTACK_ENEMY:
        case BattleEmulator::SKY_ATTACK:
        case BattleEmulator::POISON_ATTACK: {
            (*position) += 2;

            (*position)++;
            (*position)++; //会心
            if(!players[0].paralysis && !players[0].sleeping && !players[0].isStunned){
                if(!players[defender].acrobaticStar && lcg::getPercent<100>(position) < 2){
                    kaihi = true;
                }
                if(!kaihi && lcg::getPercent<100>(position) < ShieldGuardP){
                    tate = true;
                }
            }
            (*position)++; //回避

            baseDamage = FUN_0207564c(position, players[attacker].atk, players[defender].def);
            if(tate || kaihi){
                baseDamage = 0;
            }
            else{
                tmp = static_cast<double>(baseDamage);
                if((Id & 0xffff) == BattleEmulator::SKY_ATTACK){
                    tmp = floor(tmp * 1.5);
                }

                //テンションがある場合、この時点でオフセットが計算されて、最低4ダメージが保証されて下の0x021e81a0でダメージがある判定になる。
                //1*(1+(30/10))で4ダメージが保証されるけど、事前に計算して定数にしとく。
                if(players[attacker].TensionLevel != 0){
                    //TODO ダメージが正しいか調べる 特殊県産式の引数も調べる https://dragonquest9.com/?%E3%83%80%E3%83%A1%E3%83%BC%E3%82%B8%E3%81%AB%E3%81%A4%E3%81%84%E3%81%A6#tension
                    tmp *= Enemy_TensionTable[players[attacker].TensionLevel - 1];
                    tmp += (players[attacker].TensionLevel * 4); //4 = 1*(1+(30/10))
                }


                baseDamage = static_cast<int>((tmp));


                //防御が適応される時期を調べる
                if(baseDamage == 0){
                    // && players[0].defence != 0.1
                    baseDamage = lcg::getPercent<2>(position); //TODO: 0x021e81a0
                    if(baseDamage == 1){
                        defenseFlag = true;
                    }
                }

                if(baseDamage != 0){
                    tmp = static_cast<double>(baseDamage);
                    tmp = processCombo(Id & 0xffff, tmp, NowState, true);
                    baseDamage = static_cast<int>((tmp));
                }

                if(!defenseFlag && !players[0].paralysis && !players[0].sleeping && !players[0].isStunned){
                    tmp = baseDamage * players[defender].defence;
                    baseDamage = static_cast<int>((tmp));
                }

                if(players[defender].TensionLevel == 4){
                    tmp = baseDamage * 0.5;
                    baseDamage = static_cast<int>((tmp));
                }

                if(baseDamage != 0){
                    int damage = static_cast<int>(
                        lcg::getPercent<2>(position) + 1.0 + baseDamage * 0.1
                    );

                    players[defender].mp = std::max(0, players[defender].mp - damage);
                    (*position)++; //不明
                }

                if(baseDamage != 0 && players[0].sleeping){
                    players[0].sleeping = false;
                    players[0].sleepingTurn = -1;
                }
            }
            if(players[attacker].TensionLevel != 0){
                players[attacker].TensionLevel = 0;
            }
            if(baseDamage != 0){
                (*position)++; //0x021e54fc おそらくシャルマナ限定
            }
            process7A8(position, baseDamage, players, defender);
            break;
        }
        case BattleEmulator::HEAL:{
            auto nomp = false;
            if(players[attacker].mp <= 0){
                nomp = true;
            }
            players[attacker].mp -= 2;
            (*position) += 2;
            (*position)++; //関係ない
            if (lcg::getPercent<10000>(position) < 100) {
                kaisinn = true;
            }
            (*position)++; //回避
            baseDamage = FUN_021e8458_typeD<5>(position, CalculateHealBase(players[attacker].HealPower));
            if (kaisinn) {
                tmp1 = baseDamage * lcg::floatRand<15, 20, 10>(position); //TODO
            } else {
                tmp1 = baseDamage;
            }

            if (players[attacker].TensionLevel != 0) {
                //TODO ダメージが正しいか調べる 特殊県産式の引数も調べる https://dragonquest9.com/?%E3%83%80%E3%83%A1%E3%83%BC%E3%82%B8%E3%81%AB%E3%81%A4%E3%81%84%E3%81%A6#tension
                tmp = baseDamage * Ally_TensionTable[players[attacker].TensionLevel - 1];
                tmp += (players[attacker].TensionLevel * Ally_TensionLevel);
                players[attacker].TensionLevel = 0;
            } else {
                tmp = baseDamage;
            }

            if (kaisinn) {
                if (tmp * 1.2000 <= tmp1) {
                    tmp = tmp1;
                } else {
                    tmp *= 1.2000;
                }
            }
            baseDamage = static_cast<int>(floor(tmp));
            (*position)++; //不明
            if (!players[attacker].specialCharge) {
                (*position)++; //関係ない
            }
            //0x021eb8c8, randIntRange: 0x021eb8f0 怒り狂っている場合←の消費が発生しない。
            if (!players[1].rage) {
                (*position)++;
            }
            (*position)++; //?
            if(kaisinn){
                if(!players[1].rage){
                    auto p = lcg::getPercent<100>(position);
                    auto turns2 = lcg::intRangeRand(position, 3, 4);
                    if (p < 75) {
                        players[attacker].rage = true;
                        players[attacker].rageTurns = turns2;
                    }
                    // (*position)++; //会心時特殊処理　0x021e54fc
                    // (*position)++; //会心時特殊処理　0x021eb8c8
                }
                else{
                    (*position)++; //会心時特殊処理　既に怒り狂ってる場合は1消費になる
                }
            }
            if (!players[0].paralysis && !players[0].sleeping) {
                if (!players[attacker].specialCharge && lcg::getPercent<100>(position) < 1) {
                    players[attacker].specialCharge = true;
                    players[attacker].specialChargeTurn = SpecialChargeTurns;
                }
            }
            resetCombo(NowState);
            if(nomp){
                return 0;
            }
            break;
        }
        case GOSPEL_SONG:
            (*position) += 2;
            (*position)++; //0x02158584 会心
            (*position)++; //0x021ec6f8 不明
            (*position)++; //0x02157f58 ニセ回避
            baseDamage = FUN_0207564c(position, players[attacker].atk, players[attacker].def);
            if(baseDamage == 0){
                baseDamage = lcg::getPercent<2>(position); //0x021e81a0
            }
            if(baseDamage != 0){
                (*position)++; //不明 0x021e54fc
            }
            baseDamage = std::max(static_cast<int>(std::round(players[attacker].maxHp * 0.4)), 75);//(*code 24) 021e1cc4
            resetCombo(NowState);
            players[0].specialCharge = false;
            players[0].DazzleLevel = 0;
            players[0].DazzleTurns = -1;
            if(players[0].BuffLevel < 0){
                players[0].BuffLevel = 0;
                players[0].BuffTurns = -1;
                RecalculateBuff(players);
            }
            break;
        case BattleEmulator::ATTACK_ALLY:
        case BattleEmulator::MERCURIAL_THRUST:
        case BattleEmulator::MIRACLE_SLASH:
        case DRAGON_SLASH:
        case ITEM_USE: {
            bool dazzle = false;
            (*position) += 2;
            (*position)++;
            //会心
            percent_tmp = lcg::getPercent<10000>(position);
            if(
                ((Id & 0xffff) == BattleEmulator::ATTACK_ALLY && percent_tmp < kaisinnP) ||
                ((Id & 0xffff) == BattleEmulator::DRAGON_SLASH && percent_tmp < DragonSlashKaisinnP) ||
                ((Id & 0xffff) == BattleEmulator::MERCURIAL_THRUST && percent_tmp < DragonSlashKaisinnP)
            ){
                kaisinn = true;
            }

            //みかわし(相手)
            if((Id & 0xffff) != ITEM_USE && !players[0].paralysis){
                if(lcg::getPercent<100>(position) < 2){
                    kaihi = true;
                }
                if(!kaihi){
                    (*position)++; //盾ガード(幼女は盾を持っていないので0%)
                }
            }
            (*position)++; //回避


            if(players[attacker].DazzleLevel != 0){
                if(lcg::getPercent(position, 8) < 5){
                    dazzle = true;
                }
            }
            if(!dazzle){
                baseDamage = FUN_0207564c(position, players[attacker].atk, players[defender].def);
            }
            if((Id & 0xffff) == ITEM_USE){
                baseDamage = 0;
            }

            if((Id & 0xffff) == BattleEmulator::MERCURIAL_THRUST){
                tmp = floor(baseDamage * 0.75);
            }
            else{
                tmp = static_cast<double>(baseDamage);
            }

            if(kaisinn){
                //0x020759ec
                if((Id & 0xffff) == BattleEmulator::MERCURIAL_THRUST || (Id & 0xffff) == BattleEmulator::MIRACLE_SLASH
                    || (
                        Id & 0xffff) == DRAGON_SLASH){
                    tmp1 *= lcg::floatRand<15, 20, 10>(position);
                }
                else{
                    tmp1 = OffensivePower * lcg::floatRand<95, 105, 100>(position);
                }
            }

            //ミラクルのやつ
            if((Id % 0xffff) == BattleEmulator::MIRACLE_SLASH){
                players[attacker].mp -= 4;
                tmp *= 1.25;
            }

            if(players[attacker].TensionLevel != 0){
                //TODO ダメージが正しいか調べる 特殊県産式の引数も調べる https://dragonquest9.com/?%E3%83%80%E3%83%A1%E3%83%BC%E3%82%B8%E3%81%AB%E3%81%A4%E3%81%84%E3%81%A6#tension
                tmp *= Ally_TensionTable[players[attacker].TensionLevel - 1];
                tmp += (players[attacker].TensionLevel * Ally_TensionLevel);
                players[attacker].TensionLevel = 0;
            }

            if(kaisinn){
                if(tmp * 1.2000 <= tmp1){
                    tmp = tmp1;
                }
                else{
                    tmp *= 1.2000;
                }
            }

            baseDamage = static_cast<int>((tmp));

            if(players[defender].TensionLevel == 4){
                tmp = baseDamage * 0.5;
                baseDamage = static_cast<int>((tmp));
            }

            if(!kaihi && !dazzle){
                ProcessRage(position, baseDamage, players);
                (*position)++; //目を覚ました
                (*position)++; //不明
            }
            else{
                baseDamage = 0;
            }
            if(kaisinn){
                if(!players[1].rage){
                    auto p = lcg::getPercent<100>(position);
                    auto turns2 = lcg::intRangeRand(position, 3, 4);
                    if (p < 75) {
                        players[attacker].rage = true;
                        players[attacker].rageTurns = turns2;
                    }
                    // (*position)++; //会心時特殊処理　0x021e54fc
                    // (*position)++; //会心時特殊処理　0x021eb8c8
                }
                else{
                    (*position)++; //会心時特殊処理　既に怒り狂ってる場合は1消費になる
                }
            }
            if(players[defender].hp - baseDamage >= 0){
                if(!players[attacker].specialCharge && lcg::getPercent<100>(position) < 1){
                    players[attacker].specialCharge = true;
                    players[attacker].specialChargeTurn = SpecialChargeTurns;
                }
            }
            //ミラクルのやつ
            if((Id % 0xffff) == BattleEmulator::MIRACLE_SLASH && baseDamage != 0){
                tmp = static_cast<double>(baseDamage);
                tmp *= 0.25;
                Player::heal(players[attacker], static_cast<int>((tmp)));
            }
            resetCombo(NowState);
            break;
        }
        default:
            std::cout << "error!!!!! " << (Id & 0xffff) << std::endl;
    }
    return baseDamage;
}

template<int Min, int Max, int Base>
int BattleEmulator::FUN_021e8458_typeC(int *position) {
    const float value = lcg::floatRand<Min, Max>(position); // consumes even for Min == Max
    const float spread = lcg::floatRand<-Base, Base>(position); // lr: 0x02075724
    return static_cast<int>(value + spread);
}

template<int Difference>
int BattleEmulator::FUN_021e8458_typeD(int *position, float base) {
    const float spread = lcg::floatRand<-Difference, Difference>(position); // lr: 0x021e8668
    return static_cast<int>(base + spread);
}

// The game consumes 0, 1 or 2 draws. Compare base/4 <= atk/16 in integers.
int BattleEmulator::FUN_0207564c(int *position, int atk, int def) {
    const int base = 2 * atk - def;
    if (base <= 0) [[unlikely]] return 0;
    if (base <= (atk >> 2)) [[unlikely]] {
        return static_cast<int>(lcg::floatRand(position, 0.0f, atk * 0.0625f)); // lr: 0x020756e4
    }

    const auto rolls = lcg::attackRolls(position); // lr: 0x02075724, then 0x02075738
    return random_scale::attackDamage(static_cast<float>(base), rolls.spreadUnit, rolls.attack);
}

void BattleEmulator::process7A8(int* position, int baseDamage, Player players[2], int defender){
    if(players[defender].paralysis || players[defender].sleeping || players[defender].specialCharge || players[defender].isStunned
        || players[defender].hp <= baseDamage){
        return;
    }
    if(baseDamage == 0){
        (*position)++;
        return;
    }
    auto percent_tmp = lcg::getPercent<100>(position);
    double tmp = baseDamage;

    auto baseDamage_tmp = static_cast<int>((tmp));
    for(int i = 0; i < 9; ++i){
        if(baseDamage_tmp >= proportionTable3[i]){
            if(percent_tmp < proportionTable2[i]){
                players[defender].specialCharge = true;
                players[defender].specialChargeTurn = SpecialChargeTurns;
            }
            break;
        }
    }
}

int BattleEmulator::ProcessEnemyRandomAction2A(int* position){
    //0x0208aca8
    const int patternTable[6] = {43, 42, 43, 43, 42, 43};
    //125
    //43+42+43+43
    int rand = lcg::getPercent<256>(position) + 1;

    //std::cout << "actions rand: " << rand << std::endl;

    for(int i = 0; i < 6; ++i){
        if(rand <= patternTable[i]){
            return i;
        }
        rand = rand - patternTable[i];
    }
    return 5;
}


#include <array>
#include <cstddef>

constexpr std::size_t TABLE_MAX = 256;

template <std::size_t N>
constexpr std::array<int, TABLE_MAX>
makeProbabilityTable(const std::array<int, N>& ratios,
                     const std::array<int, N>& ids){
    std::array<int, TABLE_MAX> table{};

    std::size_t index = 0;

    for(std::size_t i = 0; i < N; ++i){
        for(int j = 0; j < ratios[i]; ++j){
            table[index++] = ids[i]; // ← ここが重要
        }
    }

    return table;
}


template <std::size_t N>
constexpr int sum(const std::array<int, N>& arr){
    int s = 0;
    for(int v : arr) s += v;
    return s;
}

constexpr std::array<int, 6> ratios = {
    68,
    58,
    48,
    38,
    27,
    17 // 239 + 17 = 256
};

constexpr std::array<int, 6> ids = {
    BattleEmulator::ATTACK_ENEMY,
    BattleEmulator::MAGIC_BARRIER,
    BattleEmulator::ATTACK_ENEMY,
    BattleEmulator::BOOM,
    BattleEmulator::WHIRLWIND,
    BattleEmulator::DAZZLE
};

static_assert(sum(ratios) == TABLE_MAX, "Ratio sum must be 256");

constexpr auto actionTable = makeProbabilityTable(ratios, ids);


int BattleEmulator::ProcessEnemyRandomAction44(int* position){
    //0x0208aca8
    int rnd = lcg::getPercent<256>(position);
    return actionTable[rnd];
}


int BattleEmulator::CalculateMoreHealBase(Player* players){
    //ベホイミ
    double tmp1 = (players[0].HealPower - 200) * 0.5194;
    auto tmp2 = static_cast<int>((tmp1));
    return 185 + tmp2;
}

int BattleEmulator::CalculateMidHealBase(Player* players){
    //ｂ
    double tmp1 = (players[0].HealPower - 100) * 0.2392;
    auto tmp2 = static_cast<int>((tmp1));
    return 85 + tmp2;
}

void BattleEmulator::RecalculateBuff(Player* players){
    // 定数の倍率を格納した配列
    const double ATKMultipliers[] = {0.5, 0.75, 1.0, 1.25, 1.5};
    const double DEFMultipliers[] = {0.25, 0.5, 1.0, 1.5, 2.0};

    // BuffLevel に +2 して配列インデックスに変換
    int index = players[0].BuffLevel + 2;

    // インデックスが範囲外でないかチェック（-2 <= BuffLevel <= 2 の範囲であることを確認）
    if(index >= 0 && index < 5){
        players[0].def = static_cast<int>((players[0].defaultDEF * DEFMultipliers[index]));
    }

    int index1 = players[0].AtkBuffLevel + 2;
    if(index >= 0 && index < 5){
        players[0].atk = static_cast<int>((players[0].defaultATK * ATKMultipliers[index1]));
    }
}

void BattleEmulator::ProcessRage(int* position, int baseDamage, Player* players){
    //多分ジャダーマだけ
    // if (kaisinn) {
    //     return;
    // }
    auto percent1 = FUN_021dbc04(preHP[1] - baseDamage, players[1].maxHp);
    if(percent1 < 0.5){
        double percent = FUN_021dbc04(preHP[1], players[1].maxHp);
        if(percent >= 0.5){
            if(!players[1].rage){
                (*position)++;
                (*position)++;
            }
            else{
                (*position)++;
            }
        }
        else{
            if(percent1 < 0.25){
                if(percent >= 0.25){
                    if(!players[1].rage){
                        (*position)++;
                        (*position)++;
                    }
                    else{
                        (*position)++;
                    }
                }
            }
        }
    }
}

int BattleEmulator::ProcessMagicBurst(int* position){
    auto rand1 = lcg::floatRand<9, 10, 10>(position);
    auto rand2 = lcg::floatRand<9, 11, 10>(position);
    auto damage = 30 * 6 * rand1;
    auto guaranteed = 160 * rand2;
    if(damage > guaranteed){
        return static_cast<int>((damage));
    }
    else{
        return static_cast<int>((guaranteed));
    }
}

int BattleEmulator::FUN_0208aecc(int* position, uint64_t* NowState){
    uint64_t previousState = ((*NowState) >> 4) & 0xf;
    if(previousState == 3){
        previousState = 0;
    }
    uint64_t r0_var2 = lcg::getSeed(position);
    uint64_t r3_var3 = previousState;
    uint64_t r2_var5 = r0_var2 & 0x1;
    uint64_t r0_var6 = r3_var3 << 0x1 & 0xFFFFFFFF;
    uint64_t r1_var7 = r0_var6 & 0xff;
    uint64_t r0_var8 = r3_var3 + 0x1;
    uint64_t r3_var9 = r1_var7 + r2_var5;
    previousState = static_cast<int>(r0_var8);
    uint64_t r3_var12 = r3_var9 & 0xff;
    (*NowState) &= ~0xf0;
    (*NowState) |= (previousState << 4);
    return static_cast<int>(r3_var12);
}
