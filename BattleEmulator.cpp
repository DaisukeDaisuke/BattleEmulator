//
// Created by Owner on 2024/02/05.
//

#include <cstdint>
#include <iostream>
#include <cmath>
#include "BattleEmulator.h"
#include "lcg.h"
#include "Player.h"
#include "camera.h"
#include "debug.h"
#include "BattleResult.h"

#if defined(_MSC_VER)
#define RBE_FORCE_INLINE __forceinline
#elif defined(__GNUC__) || defined(__clang__)
#define RBE_FORCE_INLINE inline __attribute__((always_inline))
#else
#define RBE_FORCE_INLINE inline
#endif


thread_local int threadTurnProcessed = 0;
int startTurn = 0;

void BattleEmulator::resetStartTurn() {
    startTurn = 0;
}

int BattleEmulator::getStartTurn() {
    return startTurn;
}

// 照合専用。選択しただけで行動枠が来なかった場合は、今ターンの入力も未消費。
static inline bool allyInputEnded(const int32_t gene[350], int current, bool acted) noexcept {
    if (current < 0) return true;
    if (!acted) return false;
    const int next = current + 1;
    return next >= 350 || gene[next] == 0 || gene[next] == -1;
}

void BattleEmulator::ResetTurnProcessed() {
    threadTurnProcessed = 0;
}

int BattleEmulator::getTurnProcessed() {
    return threadTurnProcessed;
}

inline void BattleEmulator::processTurn() {
    // ここでturnProcessedをインクリメントする処理を追加
    threadTurnProcessed++;
}

std::string BattleEmulator::getActionName(int actionId) {
    switch (actionId) {
        case BattleEmulator::ATTACK_ENEMY:
            return "Attack";
        case BattleEmulator::MEDICINAL_HERBS:
            return "Medicinal Herbs";
        case BattleEmulator::ATTACK_ALLY:
            return "Attack";
        case BattleEmulator::HEAL:
            return "Heal";
        case BattleEmulator::DEFENCE:
            return "Defence";
        case BattleEmulator::MAGIC_MIRROR:
            return "magic mirror";
        case BattleEmulator::FLEE_ALLY:
            return "Flee";
        case BattleEmulator::RUBBLE:
            return "Rubble";
        case HOLY_WATER:
            return "Holy Water";
        default:
            return "Unknown Action";
    }
}

RBE_FORCE_INLINE BattleEmulator::StepResult BattleEmulator::Step(int *position, int counterJ, const int32_t Gene[350],
                                                                  Player *players, BattleResult* result,
                                                                  const int damages[350], int mode,
                                                                  StepContext *context) {
    const bool recordResult = mode == -1;
    const bool validateDamage = mode != -1 && mode != -2;
    uint64_t &nowState = context->nowState;
    int &genePosition = context->genePosition;
    int &exCounter = context->exCounter;
    StepSummary *summary = context->summary;
    if (summary != nullptr) {
        summary->enemyAction = 0;
        summary->allyAction = 0;
        summary->allyDamage = 0;
    }

    ++threadTurnProcessed;
    if (genePosition != -1) {
        genePosition = counterJ - 1;
    }
    players[0].atk = BARUBOROSU_EQUIPPED_ATK;
    if (genePosition != -1) {
        const int32_t gene = Gene[genePosition];
        if (gene != 0 && gene != -1 && (gene & ACTION_BARE_HANDS) != 0) {
            players[0].atk = BARUBOROSU_BARE_HANDS_ATK;
        }
    }
#ifdef DEBUG2
    DEBUG_COUT2((*position));
    //THIS DEBUG CODE!
    if ((*position) == 239) { //THIS DEBUG CODE!
        std::cout << "!!" << std::endl;
    }
#endif
    int ehp = players[1].hp;
    int ahp = players[0].hp;

    int32_t turnActions[3] = {0, 0, 0};
    int turnActionPosition = 0;
    float speed0 = players[0].speed * lcg::floatRand051_1(position);
    float speed1 = players[1].speed * lcg::floatRand051_1(position);

    // 素早さを比較
    const bool player0_has_initiative = speed0 > speed1;

    int c = ProcessEnemyRandomAction2b(position);
    int32_t action = -1;

    (*position) += 3;
    if (c == ATTACK_ENEMY) {
        (*position)++;
    }

    if (genePosition != -1) {
        const int32_t gene = Gene[genePosition];
        if (gene == 0 || gene == -1) {
            genePosition = -1;
            //throw std::invalid_argument("GenePosition is invalid");
        } else {
            action = gene & ACTION_ID_MASK;
        }
    }
    if (action == -1) {
        action = ATTACK_ALLY;
    }
    const bool isDefending = action == DEFENCE;
    // ソートされた結果を出力
    for (int t = 0; t < 2; ++t) {
        if (players[1].hp == 0) {
            break;
        }
        if (players[0].hp == 0) {
            break;
        }

        int basedamage = 0;
        if ((t == 0 && !player0_has_initiative) || (t == 1 && player0_has_initiative)) {
            //--------start_FUN_02158dfc-------
            (*position)++;//0x021588ec
            (*position)++;//0x02159b10
            //--------end_FUN_02158dfc-------
            turnActions[turnActionPosition++] = c;
            basedamage = callAttackFun(c, position, players, 1, 0, &nowState, isDefending);
            if (summary != nullptr) {
                summary->enemyAction = c;
            }

            if (recordResult) {
                BattleResult::add(result, c, basedamage, true, counterJ - 1,
                                  player0_has_initiative, ehp,
                                  ahp, players[0].mp);
            } else if (validateDamage) {
                if (
                    c == ATTACK_ENEMY ||
                    c == RUBBLE
                ) {
                    if (damages[exCounter] == -1) {
                        startTurn = counterJ - 1;
                        return {true, true};
                    }
                    if (context->enemyActions && *context->enemyActions != -1) {
                        if (*context->enemyActions != c) return {true, false};
                        ++context->enemyActions;
                    }
                    if (damages[exCounter] != basedamage ||
                        (context->damageSources && context->damageSources[exCounter] != 'E' &&
                         static_cast<unsigned char>(context->damageSources[exCounter]) != c)) {
                        return {true, false};
                    }
                    ++exCounter;
                }
            }
            if (c == BattleEmulator::MEDITATION) {
                Player::heal(players[1], basedamage);
            } else {
                Player::reduceHp(players[0], basedamage);
            }
            //--------start_FUN_021594bc-------
            if (players[0].hp != 0 && players[1].hp != 0) {
                (*position) += 1;
            } else {
                break;
            }
            //--------end_FUN_021594bc-------
        } else {
            if (action != FLEE_ALLY) {
                //--------start_FUN_02158dfc-------
                (*position) += 1;
                //--------end_FUN_02158dfc-------
                turnActions[turnActionPosition++] = action;
                basedamage = callAttackFun(action, position, players, 0, 1, &nowState, isDefending);
                if (summary != nullptr) {
                    summary->allyAction = action;
                    summary->allyDamage = basedamage;
                }
                if (recordResult) {
                    BattleResult::add(result, action, basedamage, false, counterJ - 1,
                                      player0_has_initiative, ehp, ahp,players[0].mp);
                }
                if (action == HEAL || action == MEDICINAL_HERBS) {
                    Player::heal(players[0], basedamage);
                } else {
                    Player::reduceHp(players[1], basedamage);

                    if (validateDamage) {
                        if (players[1].hp == 0 && !allyInputEnded(Gene, genePosition, true)) return {true, false};
                        if (action == ATTACK_ALLY || action == HOLY_WATER) {
                            if (damages[exCounter] == -1) {
                                startTurn = counterJ - 1;
                                return {true, true};
                            }
                            if (damages[exCounter] != basedamage ||
                                (context->damageSources && context->damageSources[exCounter] != 'A' &&
                                 static_cast<unsigned char>(context->damageSources[exCounter]) != action)) {
                                return {true, false};
                            }
                            ++exCounter;
                        }
                    }
                }
                //--------start_FUN_021594bc-------
                if (players[0].hp != 0 && players[1].hp != 0) {
                    (*position) += 1;
                    //TODO: 順序調べる
                }
                //--------end_FUN_021594bc-------
            } else {
                if (summary != nullptr) {
                    summary->allyAction = action;
                    summary->allyDamage = basedamage;
                }
                if (recordResult) {
                    BattleResult::add(result, action, basedamage, false, counterJ - 1,
                                      player0_has_initiative, ehp, ahp,players[0].mp);
                }
            }
        }

    }
    if (players[0].hp != 0 && players[1].hp != 0) {
        (*position) += 1;
    }
    camera::Main(position, turnActions, &nowState, player0_has_initiative);

    if (players[0].hp == 0 || players[1].hp == 0) {
        if (validateDamage && damages[exCounter] == -1 &&
            allyInputEnded(Gene, genePosition, players[0].hp != 0 || player0_has_initiative) &&
            (!context->enemyActions || *context->enemyActions == -1)) {
            startTurn = counterJ - 1;
            return {true, true};
        }
        return {true, false};
    }

    //Player::heal(players[0], 25);
    return {false, false};
}

BattleEmulator::StepResult BattleEmulator::StepAction(int *position, int counterJ, int32_t action, Player *players,
                                                       BattleResult* result, const int damages[350], int mode,
                                                       StepContext *context) {
    static thread_local int32_t singleActionGene[350] = {};
    if (counterJ <= 0 || counterJ > 350) {
        return {true, false};
    }

    singleActionGene[counterJ - 1] = action;
    return Step(position, counterJ, singleActionGene, players, result, damages, mode, context);
}

bool BattleEmulator::Main(int *position, int RunCount, const int32_t Gene[350], Player *players,
                          BattleResult* result,
                           uint64_t seed, const int eActions[350], const int damages[350], int mode,
                           uint64_t *NowState, const char damageSources[350]) {
    (void) seed;
    StepContext context;
    context.nowState = *NowState;
    context.enemyActions = eActions;
    context.damageSources = damageSources;
    const auto storeNowState = [&](int turn) {
        *NowState = (context.nowState & ~0xFFFFF000ULL) | (static_cast<uint64_t>(turn) << 12ULL);
    };

    auto startPos = static_cast<int>((context.nowState >> 12) & 0xfffff);
    if (startPos != 0) {
        startPos++;
        RunCount += startPos;
    } else {
        startPos = 1;
        RunCount++;
    }
    const bool matching = mode != -1 && mode != -2;
    if (matching) observedTurn = 0;
    for (int counterJ = startPos; counterJ < RunCount; ++counterJ) {
        if (matching && damages[context.exCounter] != -1) observedTurn = counterJ;
        const StepResult step = Step(position, counterJ, Gene, players, result, damages, mode, &context);
        if (step.finished) {
            storeNowState(counterJ);
            return step.value;
        }
    }
    if (mode != -1 && mode != -2) {
        startTurn = RunCount - 2;
        storeNowState(RunCount - 1);
        return damages[context.exCounter] == -1;
    } else {
        storeNowState(RunCount - 1);
        return false;
    }
}

int BattleEmulator::callAttackFun(int32_t Id, int *position, Player *players, int attacker, int defender,
                                  uint64_t *NowState, bool isDefending) {
    const int preDefenderHp = players[defender].hp;
    int baseDamage = 0;
    switch (Id & 0xffff) {
        case BattleEmulator::MEDICINAL_HERBS:
            (*position) += 2;
            (*position)++; // 関係ない
            (*position)++; // 会心判定
            (*position)++; // 回避
            baseDamage = FUN_021e8458_typeC<35, 35, 5>(position);
            (*position)++; // 不明
            break;
        case BattleEmulator::DEFENCE:
            (*position) += 2;
            (*position)++; //関係ない
            (*position)++; //会心
            (*position)++; //回避
            // 防御でも内部ダメージが0なら再抽選する。HPには反映しない。
            baseDamage = FUN_0207564c(position, players[attacker].atk, players[attacker].def);
            if (baseDamage == 0) {
                baseDamage = lcg::getPercent<2>(position); // 0x021e81a0
            }
            if (baseDamage != 0) {
                (*position)++; // 0x021e54fc
            }
            baseDamage = 0;
            break;

        case HOLY_WATER:
            {
                (*position) += 2;
                (*position)++; //関係ない
                (*position)++; //会心
                (*position)++;//盾
                (*position)++; //回避
                baseDamage = FUN_021e8458_typeC<14, 14, 2>(position);
                ProcessRage(position, baseDamage, players, preDefenderHp);
                (*position)++;//0x021e54fc
            }
            break;
        case BattleEmulator::ATTACK_ENEMY:
            {
                bool kaihi = false;
                (*position) += 2;
                (*position)++; // アクロバットスターとか

                (*position)++; //会心
                if (lcg::getPercent<100>(position) < 2) {
                    kaihi = true;
                }else {
                    (*position)++;//盾
                }
                (*position)++; //回避

                baseDamage = FUN_0207564c(position, players[attacker].atk, players[defender].def);

                if (kaihi) {
                    baseDamage = 0;
                } else {
                    if (isDefending) {
                        baseDamage >>= 1;
                    }

                    if (baseDamage != 0) {
                        (*position)++; //目を覚ました
                        (*position)++; //不明
                    }
                }

                break;
            }
        case BattleEmulator::HEAL:
            {
                double tmp = 0;
                bool kaisinn = false;
                players[attacker].mp -= 2;
                (*position) += 2;
                (*position)++; //関係ない
                if (lcg::getPercent<10000>(position) < 100) {
                    kaisinn = true;
                }
                (*position)++; //回避
                baseDamage = FUN_021e8458_typeD<5>(position, 35);
                if (kaisinn) {
                    tmp = baseDamage * lcg::floatRand<15, 20, 10>(position); //TODO
                } else {
                    tmp = baseDamage;
                }
                baseDamage = static_cast<int>(floor(tmp));
                (*position)++; //不明
                (*position)++; //関係ない
                (*position)++; //関係ない
                if (kaisinn) {
                    (*position)++; //会心時特殊処理　0x021e54fc
                    (*position)++; //会心時特殊処理　0x021eb8c8
                }
                break;
            }
        case BattleEmulator::ATTACK_ALLY:
            {
                bool kaisinn = false;
                (*position) += 2;
                (*position)++;
                //会心
                if (lcg::getPercent<10000>(position) < 200) {
                    kaisinn = true;
                }

                (*position)++; //みかわし(相手)
                (*position)++; //盾ガード(幼女は盾を持っていないので0%)
                (*position)++; //回避

                baseDamage = FUN_0207564c(position, players[attacker].atk, players[defender].def);
                if (kaisinn) {
                    //0x020759ec
                    double tmp =  players[attacker].atk * lcg::floatRand<95, 105, 100>(position);
                    baseDamage = static_cast<int>((tmp));//切り捨て
                }

                // 会心反映後も0なら0/1を再抽選し、0のままなら被ダメージ処理を行わない。
                if (baseDamage == 0) {
                    baseDamage = lcg::getPercent<2>(position); // 0x021e81a0
                    if (baseDamage == 0) break;
                }
                ProcessRage(position, baseDamage, players, preDefenderHp);
                (*position)++; // 0x02158ac4
                (*position)++; // 0x021e54fc
                if (kaisinn) {
                    (*position)++; //会心時特殊処理　0x021e54fc
                    (*position)++; //会心時特殊処理　0x021eb8c8
                }
                break;
            }
        case RUBBLE:
            {
                bool kaihi = false;
                (*position) += 2;
                (*position)++;//会心
                (*position)++;//?
                if (lcg::getPercent<100>(position) < 2) {
                    kaihi = true;
                }else{
                    (*position)++;//盾
                }
                (*position)++;//回避
                baseDamage = FUN_021e8458_typeD<1>(position, 6);

                if (kaihi) {
                    //(*position)++;//0x021ed7a8
                    baseDamage = 0;
                } else {
                    (*position)++;//目を覚ました
                    (*position)++;//不明
                }
                if (isDefending) {
                    baseDamage >>= 1;
                }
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

void BattleEmulator::ProcessRage(int *position, int baseDamage, const Player *players, int preEnemyHp) {
    const int maxHp = players[1].maxHp;
    const int afterHp = preEnemyHp - baseDamage;
    if (static_cast<int64_t>(afterHp) * 2 < maxHp) {
        if (static_cast<int64_t>(preEnemyHp) * 2 >= maxHp) {
            (*position)++;
            (*position)++;
        } else {
            if (static_cast<int64_t>(afterHp) * 4 < maxHp) {
                if (static_cast<int64_t>(preEnemyHp) * 4 >= maxHp) {
                    (*position)++;
                    (*position)++;
                }
            }
        }
    }
}

#include <array>
#include <cstddef>

constexpr std::size_t TABLE_MAX = 256;
template<std::size_t N>
constexpr std::array<int, TABLE_MAX>
makeProbabilityTable(const std::array<int, N>& ratios,
                     const std::array<int, N>& ids)
{
    std::array<int, TABLE_MAX> table{};

    std::size_t index = 0;

    for (std::size_t i = 0; i < N; ++i)
    {
        for (int j = 0; j < ratios[i]; ++j)
        {
            table[index++] = ids[i];  // ← ここが重要
        }
    }

    return table;
}

template<std::size_t N>
constexpr int sum(const std::array<int, N>& arr)
{
    int s = 0;
    for (int v : arr) s += v;
    return s;
}

constexpr std::array<int, 6> ratios = {
    0x2b,
    0x2a,
    0x2b,
    0x2b,
    0x2a,
    0x2b  // 239 + 17 = 256
};

constexpr std::array<int, 6> ids = {
    BattleEmulator::ATTACK_ENEMY,
    BattleEmulator::RUBBLE,
    BattleEmulator::ATTACK_ENEMY,
    BattleEmulator::RUBBLE,
    BattleEmulator::ATTACK_ENEMY,
    BattleEmulator::ATTACK_ENEMY
};

static_assert(sum(ratios) == TABLE_MAX, "Ratio sum must be 256");

constexpr auto actionTable = makeProbabilityTable(ratios, ids);


int BattleEmulator::ProcessEnemyRandomAction2b(int *position) {
    //0x0208aca8
    int rnd = lcg::getPercent<256>(position);
    return actionTable[rnd];
}
