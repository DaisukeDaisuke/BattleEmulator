#include <iostream>
#include <cstring>
#include <charconv>
#include <cmath>
#include <vector>
#include <iomanip>
#include <sstream>
#include <fstream>

#include "lcg.h"
#include "BattleEmulator.h"
#include "LegacyDamageInput.h"
#include "debug.h"
#include "Genome.h"
#include "setting.h"
#include "Yo2Search.h"

#ifdef DEBUG

#include <chrono>

#endif

#if defined(OPTIMIZE_MODE)

#include "SimpleParameterOptimizer.h"

#endif


namespace {
    // MinGW/GCC用のnoinline属性
#ifndef NOINLINE
#ifdef _MSC_VER
#define NOINLINE __declspec(noinline)
#else
#define NOINLINE
#endif
#endif

    int toint(char *string);

    //void processResult(const Player *copiedPlayers, const uint64_t seed, std::string input);

    std::string ltrim(const std::string &s);

    std::string rtrim(const std::string &s);

    std::string trim(const char *s);

    std::string trim(const std::string &s);

    bool isMatchStrWithTrim(const char *s1, const char *s2);

    void help(const char *program_name);

    void SearchRequest(Player copiedPlayers[2], uint64_t seed, const int aActions[350], int turns, int numThreads, std::stringstream &ss);

    uint64_t BruteForceRequest(Player copiedPlayers[2], int hours, int minutes, int seconds, int turns,
                               int damages[350], int aActions[350]);

    void dumpTableMain(BattleResult &result1, Genome &genome, uint64_t seed, int turns, std::stringstream &ss);

    void printHeader(std::stringstream &ss);

    std::pair<char, int> toABCint(const char *str);

    int foundSeeds = 0;

    uint64_t FoundSeed = 0;

    int foundTurn = 0;
    int foundTurnOffset = 0;

    struct SeedMatch {
        uint64_t seed = 0;
        int foundTurn = 0;
    };
    std::vector<SeedMatch> seedMatches;

    const char *version = "v4.0.4_vE_v6";

    std::stringstream performanceLogger = std::stringstream();

    constexpr int THREAD_COUNT = 1;
    // `InputBuilder` インスタンス作成

    // ヘッダーを出力する関数
    void printHeader(std::stringstream &ss) {
        ss << std::left << std::setw(6) << "turn"
                << std::setw(18) << "sp"
                << std::setw(18) << "aAct"
                << std::setw(18) << "eAct1"
                << std::setw(6) << "aD"
                << std::setw(6) << "eD1"
                << std::setw(6) << "ahp"
                << std::setw(6) << "ehp"
                << std::setw(6) << "amp"

                << std::setw(6) << "ini"
                << std::setw(6) << "Para"
                << std::setw(6) << "Sct" << "\n";
        ss << std::string(99, '-') << "\n"; // 区切り線を出力
    }

    std::string dumpTable(BattleResult &result, const int32_t gene[350], int PastTurns);

    std::string dumpTable(BattleResult &result, const int32_t gene[350], int PastTurns) {
        std::stringstream header;
        printHeader(header);
        auto labels = header.str();
        labels.insert(labels.find("aAct"), "equip   ");
        labels.insert(labels.find('\n') + 1, 8, '-');
        std::stringstream ss6;
        ss6 << labels;
        int currentTurn = -1;
        int eDamage[2] = {-1, -1}, aDamage = -1;
        bool initiative_tmp = false;
        std::string eAction[2], aAction, sp, tmpState, ATKTurn1, specialChargeTurn1, amp1,
                ahp2,
                ehp2, amp2;
        auto counter = 0;
        const char *equipmentChange = "";
        bool commandLocked = false;
        // データのループ
        for (int i = 0; i < result.position; ++i) {
            auto action = result.actions[i] & 0x3ff;
            auto damage = result.damages[i];
            auto turn = result.turns[i];
            auto initiative = result.initiative[i];
            auto ehp1 = result.ehp[i];
            auto ahp1 = result.ahp[i];
            auto isEnemy = result.isEnemy[i];
            auto state = result.state[i] & 0xf;
            auto specialChargeTurn = result.scTurn[i];
            int amp = -1;
            if (i >= 1) {
                amp = result.amp[i - 1];
            }


            if (state == BattleEmulator::TYPE_2A) {
                tmpState = "A";
            } else if (state == BattleEmulator::TYPE_2B) {
                tmpState = "B";
            } else if (state == BattleEmulator::TYPE_2C) {
                tmpState = "C";
            } else if (state == BattleEmulator::TYPE_2D) {
                tmpState = "D";
            }
            if (state == BattleEmulator::TYPE_2E) {
                tmpState = "E";
            }

            auto special = gene[turn];

            std::string specialAction;
            if (special != 0 && special != -1) {
                specialAction = BattleEmulator::getActionName(special & 0x3ff);
            }

            // ターンが変わったら、前のターンのデータを出力
            if (turn != currentTurn) {
                if (currentTurn != -1) {
                    // 前のターンの出力
                    if (turn > PastTurns) {
                        ss6
                                << std::left << std::setw(6) << (currentTurn + 1)
                                << std::setw(18) << sp
                                << std::setw(8) << equipmentChange
                                << std::setw(18) << aAction
                                << std::setw(18) << eAction[0]
                                << std::setw(6) << aDamage
                                << std::setw(6) << eDamage[0]
                                << std::setw(6) << ahp2
                                << std::setw(6) << ehp2
                                << std::setw(6) << amp2
                                << std::setw(6) << (initiative_tmp ? "yes" : "")
                                << std::setw(6) << ((aAction == "Paralysis" || aAction == "Cure Paralysis")
                                                        ? "yes"
                                                        : "")
                                << std::setw(6) << ((aAction == "Sleeping" || aAction == "Cure Sleeping") ? "yes" : "")
                                << std::setw(6) << specialChargeTurn1
                                << std::setw(11) << "" << "\n";
                    }
                }
                // ターンの初期化
                currentTurn = turn;
                // 今ターンの敵先行で受けた麻痺・休みと、前ターンからの継続を区別する。
                commandLocked = i > 0 && (result.Paralysis1[i - 1] >= 0 || result.Inactive1[i - 1]);
                equipmentChange = "";
                if (result.actions[i] & BattleEmulator::ACTION_EQUIPMENT_CHANGED)
                    equipmentChange = (result.actions[i] & BattleEmulator::ACTION_BARE_HANDS) ? "sude" : "on";
                eAction[0] = "";
                eAction[1] = "";
                aAction = "";
                eDamage[0] = 0;
                eDamage[1] = 0;
                aDamage = 0;
                sp = "";
                initiative_tmp = false;
                counter = 0;
                ATKTurn1 = "";
                specialChargeTurn1 = "";
            }

            // 敵か味方の行動を適切な変数に格納
            if (isEnemy) {
                eAction[counter] = BattleEmulator::getActionName(action);
                eDamage[counter] = damage;
                counter++;
                ahp2 = std::to_string(ahp1);
            } else {
                ehp2 = std::to_string(ehp1);
                amp2 = std::to_string(amp);
                aAction = BattleEmulator::getActionName(action);
                aDamage = damage;
                if (specialChargeTurn > 0) {
                    specialChargeTurn1 = std::to_string(specialChargeTurn);
                }

                amp1 = std::to_string(amp);

                initiative_tmp = initiative;
                sp = specialAction;

                if (eAction[0] != "magic Burst" && eAction[1] != "magic Burst") {
                    if (action == BattleEmulator::INACTIVE_ALLY || action == BattleEmulator::PARALYSIS) {
                        const bool selectedDefence = !commandLocked && !initiative &&
                            (special & 0x3ff) == BattleEmulator::DEFENCE;
                        sp = selectedDefence ? "!def" : "---------------";
                    } else if (action == BattleEmulator::CURE_SLEEPING || action == BattleEmulator::CURE_PARALYSIS) {
                        sp = "---------------";
                    }
                }
            }
        }

        // 最後のターンのデータを出力
        if (currentTurn != -1) {
            ss6
                    << std::left << std::setw(6) << (currentTurn + 1)
                    << std::setw(18) << sp
                    << std::setw(8) << equipmentChange
                    << std::setw(18) << aAction
                    << std::setw(18) << eAction[0]
                    << std::setw(6) << aDamage
                    << std::setw(6) << eDamage[0]
                    << std::setw(6) << ahp2
                    << std::setw(6) << ehp2
                    << std::setw(6) << amp2
                    << std::setw(6) << (initiative_tmp ? "yes" : "")
                    << std::setw(6) << ((aAction == "Paralysis" || aAction == "Cure Paralysis") ? "yes" : "")
                    << std::setw(6) << ((aAction == "Sleeping") ? "yes" : "")
                    << std::setw(6) << specialChargeTurn1
                    << std::setw(11) << "" << "\n";
        }

        return ss6.str();
    }

    void showHeader() {
#ifdef BUILD_DATE
        const auto buildDate = BUILD_DATE;
#else
        const std::string buildDate = "Unknown";
#endif

#ifdef BUILD_TIME
        const auto buildTime = BUILD_TIME;
#else
        const std::string buildTime = "Unknown";
#endif

        auto compiler = "Unknown";
#if defined(MINGW_BUILD)
        compiler = "mingw";
#elif defined(MSVC_BUILD)
        compiler = "msBuild";
#endif

#if defined(MULTITHREADING)
        std::string multiThreading = ", multithreading is not supported, -j " + std::to_string(THREAD_COUNT);
#elif defined(NO_MULTITHREADING)
        std::string multiThreading = ", multithreading is disabled";
#endif
#if __EMSCRIPTEN__
# elif defined(OPTIMIZATION_O3_ENABLED)
        std::cout << "dq9 Morag battle emulator " << version << " (Optimized for O3), Build date: " <<
                buildDate
                << ", " <<
                buildTime << " UTC/GMT, Compiler: " << compiler << multiThreading << std::endl;
#elif defined(OPTIMIZATION_O2_ENABLED)
        std::cout << "dq9 Morag battle emulator " << version << " (Optimized for O2), Build date: " << buildDate << ", " << buildTime  << " UTC/GMT, Compiler: " << compiler << multiThreading << std::endl;
#elif defined(NO_OPTIMIZATION)
        std::cout << "dq9 Morag battle emulator " << version << " (No optimization), Build date: " <<
                buildDate << ", " << buildTime << " UTC/GMT, Compiler: " << compiler << multiThreading << std::endl;
#else
        std::cout << "dq9 Corvus battle emulator" << version << " (Unknown build configuration), Build date: " << buildDate << ", " << buildTime   << " UTC, Compiler: " << compiler << std::endl;
#endif
    }

    void help(const char *program_name) {
        std::cout << "Usage: " << program_name << " h m s [actions...]" << std::endl;
        std::cout << "h35 = Ally Heal 35; herb31 = Medicinal Herbs 31" << std::endl;
        std::cerr << "error: Not enough argc!!" << std::endl;
    }

    void pla(int &enemyConsecutive, int *aActions, int &valuesIndex, bool EnemyPresent) {
        // 連続敵行動が3件以上の場合、眠り判定を行う
        if (enemyConsecutive >= 3) {
            while (enemyConsecutive >= 1) {
                aActions[valuesIndex++] = BattleEmulator::PARALYSIS;
                enemyConsecutive -= 1;
            }
        }
        enemyConsecutive = 0;
    }

    NOINLINE bool ProcessInputBuilder(int argc, char *argv[], int *aActions, int *values, int &valuesIndex) {
        LegacyDamageInput sources;
        if (!sources.separate(argc, argv)) return false;
        // 最初の3件は時間情報のため、最低でも4件必要
        if (argc < 4) {
            return false;
        }

        int counter2 = 0;

        // 行動引数は argv[4] 以降
        int totalActions = argc - 4;
        // 1ターンあたりの上限行動数（3件）
        constexpr int actionsPerTurn = 2;

        // ターン数は、totalActions を actionsPerTurn で割った商＋余りがあれば1ターンとして計上
        int turns = totalActions / actionsPerTurn;
        int remainder = totalActions % actionsPerTurn;
        if (remainder > 0) {
            turns++;
        }

        int enemyConsecutive = 0; // 複数ターンにわたる敵連続行動数
        int tokenIndex = 4; // 最初の行動引数の位置
        int enemyActions = 0; // このターン内の敵の行動数
        int offset = 0;

        for (int turn = 0; turn < turns; turn++) {
            if (argc <= tokenIndex) {
                break;
            }
            bool allyPresent = false; // このターンに味方行動があるかのフラグ
            bool EnemyPresent = false; // このターンに味方行動があるかのフラグ
            int turnCouner = 0;


            // 現ターンの行動数（最後のターンは3未満の場合があるので調整）
            int actionsThisTurn = actionsPerTurn;
            if ((turn == turns - 1) && (remainder > 0)) {
                actionsThisTurn = remainder;
            }

            // 現ターン分のトークンを処理
            for (int j = 0; j < actionsThisTurn; j++) {
                if (argc <= tokenIndex) {
                    break;
                }
                const char *token = argv[tokenIndex++];
                const bool herb = std::strncmp(token, "herb", 4) == 0;
                const bool defend = isMatchStrWithTrim(token, "def");
                if (defend || isMatchStrWithTrim(token, "x") || isMatchStrWithTrim(token, "ac")) {
                    enemyConsecutive += enemyActions;
                    pla(enemyConsecutive, aActions, valuesIndex, EnemyPresent);
                    enemyActions = 0;
                    aActions[valuesIndex++] = defend ? BattleEmulator::DEFENCE :
                        isMatchStrWithTrim(token, "ac") ? BattleEmulator::ACROBATIC_STAR : BattleEmulator::FLEE_ALLY;
                    allyPresent = true;
                    foundTurnOffset = 0;
                } else if (isMatchStrWithTrim(token, "h") || isMatchStrWithTrim(token, "ah") || herb) {
                    int amount = -2; // 数値なしの旧入力
                    if (herb && token[4] != '\0') {
                        const char *end = token + std::strlen(token);
                        const auto [ptr, ec] = std::from_chars(token + 4, end, amount);
                        if (ec != std::errc{} || ptr != end || amount < 0) return false;
                    }
                    enemyConsecutive += enemyActions;
                    pla(enemyConsecutive, aActions, valuesIndex, EnemyPresent);
                    enemyActions = 0;
                    aActions[valuesIndex++] = herb ? BattleEmulator::MEDICINAL_HERBS : BattleEmulator::HEAL;
                    values[counter2++] = -2;
                    values[counter2++] = amount;
                    allyPresent = true;
                    foundTurnOffset = 0;
                } else if (isMatchStrWithTrim(token, "y") || isMatchStrWithTrim(token, "i")) {
                    aActions[valuesIndex++] = BattleEmulator::INACTIVE_ALLY;
                    allyPresent = true;
                    offset++;
                    if (remainder > 0) {
                        remainder--;
                    } else {
                        turns++;
                    }
                    foundTurnOffset++;
                    break;
                } else if (isMatchStrWithTrim(token, "r")) {
                    enemyConsecutive += enemyActions;
                    pla(enemyConsecutive, aActions, valuesIndex, EnemyPresent);
                    enemyActions = 0;
                } else if (isMatchStrWithTrim(token, "p")) {
                    enemyActions++;
                    foundTurnOffset++;
                } else {
                    // 上記以外は toABCint による分解処理
                    auto [prefix, tmp] = toABCint(token);

                    foundTurnOffset = 0;

                    // 通常攻撃・ヒャド・ドラゴン斬りは味方のダメージ付き行動。
                    if (prefix == 'a' || prefix == 'k' || prefix == 'g') {
                        enemyConsecutive += enemyActions;
                        pla(enemyConsecutive, aActions, valuesIndex, EnemyPresent);
                        enemyActions = 0;
                        aActions[valuesIndex++] = prefix == 'k' ? BattleEmulator::CRACK_ALLY :
                            prefix == 'g' ? BattleEmulator::DRAGON_SLASH : BattleEmulator::ATTACK_ALLY;
                        values[counter2++] = -3;
                        values[counter2++] = tmp;
                        allyPresent = true;
                    } else if (prefix == 'h') {
                        enemyConsecutive += enemyActions;
                        pla(enemyConsecutive, aActions, valuesIndex, EnemyPresent);
                        enemyActions = 0;
                        aActions[valuesIndex++] = BattleEmulator::HEAL;
                        values[counter2++] = -2;
                        values[counter2++] = tmp;
                        allyPresent = true;
                    } else {
                        values[counter2++] = tmp;
                        enemyActions++;
                        EnemyPresent = true;
                    }
                }
            } // 1ターン分の処理終了
            //0 2 21 a19 9 11 16 13 13 r
            //0 2 18 15 a16 y 14 11 9 11
            //0 2 42 a17 11 10 a18 12 10 9 13 r
            if ((enemyActions == 2 || enemyActions == 3) && ((tokenIndex - 3 - enemyActions) % 2 == offset % 2)) {
                enemyActions--;
            }
        }

        enemyConsecutive += enemyActions;
        pla(enemyConsecutive, aActions, valuesIndex, false);

        aActions[valuesIndex] = -1;
        values[counter2] = -1;
        return sources.bind(values, counter2, [](int marker) { return marker == -2; });
    }


    // 敵先行で死亡したターンは味方行動列にない。入力照合側でのみ観測末尾まで再生する。
    static bool isDefeated(const Player initial[2], uint64_t seed, const int aActions[350],
                           const int damages[350]) {
        Player players[2] = {initial[0], initial[1]};
        int position = 1;
        uint64_t nowState = 0;
        lcg::init(seed);
        const bool matched = BattleEmulator::Main(&position, 350, aActions, players, nullptr, seed,
                                                  nullptr, damages, 350, &nowState);
        return matched && !Player::isPlayerAlive(players[0]);
    }

    //入力パーサー
    NOINLINE int ProgramMain(Player players[2], int hours, int minutes, int seconds, int argc, char *argv[]) {
        const int MAX = 350;
        // values[] はダメージやホイミ/味方行動マーカー、麻痺マーカー (-10) を格納する
        int values[MAX] = {0};
        // aActions[] は味方行動（ホイミ、味方攻撃、麻痺の場合は PARALYSIS）を格納する
        int aActions[MAX] = {0};

        int valuesIndex = 0; // values[] の書き込み位置

        if (!ProcessInputBuilder(argc, argv, aActions, values, valuesIndex)) return 1;

        FoundSeed = 0;
        foundSeeds = 0;
        auto seed = BruteForceRequest(players, hours, minutes, seconds, valuesIndex, values, aActions);
        std::cout << "foundTurn: " << (foundTurn + foundTurnOffset) << ", " << valuesIndex << std::endl;
        if (foundSeeds == 1) {
            if (isDefeated(players, seed, aActions, values)) {
                std::cout << "**YOU WILL NOW LOSE!**\n";
                return 0;
            }
            std::stringstream ss;
            SearchRequest(players, seed, aActions,foundTurn + foundTurnOffset, THREAD_COUNT, ss);
            std::cout << ss.str() << std::endl;
        }
        return 0;
    }

    /**
     * 戦闘結果とゲノム情報を基に、テーブルデータを出力し、指定されたシード値と行動データをコンソールに表示します。
     * 結果には攻撃力、防御力、バージョン情報が含まれます。
     *
     * @param result1 戦闘結果オブジェクト。テーブル生成に必要なデータを提供します。
     * @param genome ゲノム情報オブジェクト。行動データを含みます。
     * @param seed テーブル生成と表示に使用されるランダムシード値。
     * @param turns テーブル表示を省略するターン数(リリースバイナリでのみ使用)
     */
    void dumpTableMain(BattleResult &result1, Genome &genome, uint64_t seed, int turns, std::stringstream &ss) {
        ss << dumpTable(result1, genome.actions, turns) << std::endl;

        ss << "ver: " << version << ", seed: ";
        ss << "0x" << std::hex << seed << std::dec << ", actions: ";

        // An implicit prefix turn can place a sentinel before the searched suffix.
        for (int i = 0; i < genome.turn; ++i) {
            ss << genome.actions[i] << ", ";
        }
        ss << std::endl;
    }

    void dumpTableMain(BattleResult &result1, const int32_t actions[], uint64_t seed, int turns, std::stringstream &ss) {
        ss << dumpTable(result1, actions, turns) << std::endl;

        ss << "ver: " << version << ", seed: ";
        ss << "0x" << std::hex << seed << std::dec << ", actions: ";

        for (auto i = 0; i < 100; ++i) {
            if (actions[i] == 0 || actions[i] == UINT32_MAX) {
                break;
            }
            ss << actions[i] << ", ";
        }
        ss << std::endl;
    }

    void PerformanceDebug(const char *name, int turnProcessed, double elapsed_time1, uint64_t seeds) {
        // 正しい計算：1秒あたりの探索回数 (万回/秒)
        double performance = (static_cast<double>(turnProcessed) * 100.0) /
                             static_cast<double>(elapsed_time1);
        performanceLogger << name << ": Turn Consumed: " << turnProcessed << " (" << (
            static_cast<double>(turnProcessed) / 10000) << " mann), ";

        if (seeds != 0) {
            performanceLogger << "Seed Processd: " << (seeds) << "  (" << (
                static_cast<double>(seeds) / 10000) << " mann), ";
        }
        performanceLogger << "elapsed time: " << double(elapsed_time1) / 1000 << " ms, " <<
                "Performance: " << std::fixed << std::setprecision(2) << performance << " mann turns/s" <<
                std::endl;
    }

    void SearchRequest(Player copiedPlayers[2], uint64_t seed, const int aActions[350], int turns, int numThreads, std::stringstream &ss) {
#ifdef DEBUG
        auto t0 = std::chrono::high_resolution_clock::now();
        BattleEmulator::ResetTurnProcessed();
#endif

        (void) numThreads;
        int32_t gene[350] = {0};
        for (int i = 0; i < 349; ++i) {
            gene[i] = aActions[i];
            if (aActions[i] == -1) {
                gene[i] = -1;
                break;
            }
        }

        if (turns < 0 || turns >= 350) {
            std::cerr << "SearchRequest failed: invalid replay turn count " << turns << std::endl;
            return;
        }

        constexpr int SEARCH_TIME_BUDGET_MS = 1500;
        BattleResult result1;
        auto searchResult = Yo2Search(copiedPlayers, seed, gene, turns, result1, SEARCH_TIME_BUDGET_MS).run();

        Genome genome{};
        for (int i = 0; i < turns; ++i) {
            genome.actions[i] = gene[i];
        }
        for (int i = 0; i < searchResult.length && turns + i < 349; ++i) {
            genome.actions[turns + i] = searchResult.actions[i];
        }
        genome.turn = turns + searchResult.length;
        genome.actions[genome.turn] = -1;

        if (genome.turn > 0) {
#if defined(ACTION_SEARCH_USE_OPTIMIZED)
            if (!searchResult.victory && searchResult.length <= 10) {
                Player Player2[2] = {copiedPlayers[0], copiedPlayers[1]};
                int position = 1;
                uint64_t nowstate = 0;
                BattleResult result;
                BattleEmulator::Main(&position, 100, gene, Player2, &result, seed,
                                 nullptr, nullptr, -1, &nowstate);
                dumpTableMain(result, gene, seed, 0, ss);
                return;
            }
#endif
            dumpTableMain(result1, genome, seed, turns, ss);
            ss << "BattleResult.position=" << result1.position
                      << ", RNG.position=" << searchResult.rngPosition << std::endl;
            if (searchResult.victory) {
                ss << "equipment changes=" << searchResult.changes << ", criticals=" << searchResult.criticals
                   << ", cursor moves=" << searchResult.moves << std::endl;
            }
        }
        ss << "Search: " << (searchResult.victory ? "victory" : "best partial")
                  << ", suffix turns=" << searchResult.length
                  << ", expanded=" << searchResult.expanded
                  << ", beam=" << searchResult.completedBeamWidth << std::endl;
#if defined(ACTION_SEARCH_USE_OPTIMIZED)
        ss << "first victory ms=" << searchResult.firstVictoryMs
                  << ", best victory ms=" << searchResult.bestVictoryMs
                  << ", search elapsed ms=" << searchResult.elapsedMs << std::endl;
#endif
#ifdef DEBUG
        auto turnProcessed = BattleEmulator::getTurnProcessed();
        auto t3 = std::chrono::high_resolution_clock::now();
        auto elapsed_time1 =
                std::chrono::duration_cast<std::chrono::microseconds>(t3 - t0).count();
        PerformanceDebug("Searcher multi", turnProcessed, static_cast<double>(elapsed_time1), 0);
#endif
    }
    void BruteForceMainLoop(const Player copiedPlayers[2], uint64_t start, uint64_t end, int turns, int gene[350],
                            int damages[350]) {
        int maxElement = 350;
        for (uint64_t seed = start; seed < end; ++seed) {
            BattleEmulator::resetStartTurn();
            lcg::init(seed);
            uint64_t nowState = 0;
            int position = 1;
            Player players[2] = {copiedPlayers[0], copiedPlayers[1]};


            bool resultBool = BattleEmulator::Main(&position, 100, gene, players,
                                                   nullptr, seed, nullptr,
                                                   damages,
                                                   maxElement,
                                                   &nowState);
            if (resultBool) {
                FoundSeed = seed;
                foundSeeds++;
                foundTurn = BattleEmulator::getStartTurn();
                seedMatches.push_back({seed, foundTurn});
            }
        }
    }

    // ブルートフォースリクエスト関数
    [[nodiscard]] uint64_t BruteForceRequest(Player copiedPlayers[2], int hours, int minutes, int seconds,
                                             int turns, int damages[350], int aActions[350]) {
#ifdef DEBUG
        auto t0 = std::chrono::high_resolution_clock::now();
#endif

        std::cout << "BruteForceRequest executed with time " << hours << ":" << minutes << ":" << seconds <<
                std::endl;
        std::cout << "\naActions: ";
        for (int i = 0; i < 350 && aActions[i] != -1; ++i) std::cout << aActions[i] << " ";
        std::cout << "\ndamages: ";
        for (int i = 0; i < 350 && damages[i] != -1; ++i) std::cout << damages[i] << " ";
        std::cout << std::endl;
        BattleEmulator::ResetTurnProcessed();

        foundSeeds = 0;
        FoundSeed = 0;
        seedMatches.clear();

        int totalSeconds = hours * 3600 + minutes * 60 + seconds;
        totalSeconds = totalSeconds - 15;
        auto time1 = static_cast<uint64_t>(floor((totalSeconds - 2) * (1 / 0.12515)));
        time1 = (time1 & 0xffff) << 16;

        auto time2 = static_cast<uint64_t>(floor((totalSeconds + 2) * (1 / 0.125155)));
        time2 = (time2 & 0xffff) << 16;

        /*
        *NowStateの各ビットの使用状況は下記の通りである。
        +-+-+-+-+-+-+-+-+- (* NowState) -+-+-+-+-+-+-+-+-+
           |            Name            |     size      |
        0  | Current Rotation Table     |     4bit      |
        4  | Rotation Internal State    |     4bit      |
        8  | Free Camera State          |     4bit      |
        12 | Turn Count Processed       |     20bit     |
        32 | Combo Previous Attack Id   |     2byte     |
        40 | Combo Counter              |     1byte     |
        +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
                                     合計 6Byte
        */
        BruteForceMainLoop(copiedPlayers, time1, time2, turns, aActions, damages);

        std::cout << std::endl << "found: " << foundSeeds << std::endl;

        if (foundSeeds == 1) {
#ifdef DEBUG
            auto turnProcessed = BattleEmulator::getTurnProcessed();
            BattleEmulator::ResetTurnProcessed();
            auto t3 = std::chrono::high_resolution_clock::now();
            auto elapsed_time1 =
                    std::chrono::duration_cast<std::chrono::microseconds>(t3 - t0).count();
            PerformanceDebug("BruteForcer", turnProcessed, static_cast<int>(elapsed_time1), time2 - time1);

#endif

            return FoundSeed;
        }
        if (foundSeeds == 0) {
            std::cout << "not found!!!" << std::endl;
            return 0;
        }
        std::cout << "multiple matching seeds will be proved independently" << std::endl;
        return 0;
    }

    int toint(char *str) {
        try {
            int number = std::stoi(str);
            return number;
        } catch (const std::invalid_argument &e) {
            std::cerr << "Invalid argument: " << e.what() << std::endl;
            return -1;
        } catch (const std::out_of_range &e) {
            std::cerr << "Out of range: " << e.what() << std::endl;
            return -1;
        }
    }

    NOINLINE std::pair<char, int> toABCint(const char *str) {
        if (str == nullptr) throw std::invalid_argument("Input is null");

        size_t len = std::strlen(str);
        if (len > 4) throw std::length_error("Input exceeds maximum allowed length (4)");

        // 先頭がアルファベットの場合
        if (len >= 2 && std::isalpha(static_cast<unsigned char>(str[0]))) {
            char prefix = static_cast<char>(std::tolower(static_cast<unsigned char>(str[0])));
            int value = 0;

            for (size_t i = 1; i < len; ++i) {
                if (!std::isdigit(static_cast<unsigned char>(str[i]))) {
                    throw std::invalid_argument("Invalid character in numeric portion");
                }
                value = value * 10 + (str[i] - '0');
            }

            return std::make_pair(prefix, value);
        }

        // 通常の整数として扱う（先頭が数字の場合）
        try {
            int number = std::stoi(str);
            return std::make_pair('\0', number);
        } catch (const std::invalid_argument &e) {
            std::cerr << "Invalid argument: " << e.what() << std::endl;
            return std::make_pair('\0', -1);
        } catch (const std::out_of_range &e) {
            std::cerr << "Out of range: " << e.what() << std::endl;
            return std::make_pair('\0', -1);
        }
    }


    // 左側の空白をトリム
    NOINLINE std::string ltrim(const std::string &s) {
        size_t start = s.find_first_not_of(" \t\n\r\f\v");
        return (start == std::string::npos) ? "" : s.substr(start);
    }

    // 右側の空白をトリム
    NOINLINE std::string rtrim(const std::string &s) {
        size_t end = s.find_last_not_of(" \t\n\r\f\v");
        return (end == std::string::npos) ? "" : s.substr(0, end + 1);
    }


    // char* を受け取るバージョン（std::stringに変換せず処理）
    NOINLINE std::string trim(const char *s) {
        if (s == nullptr) return "";
        std::string str(s);
        return trim(str);
    }

    // 両側の空白をトリム
    NOINLINE std::string trim(const std::string &s) {
        return rtrim(ltrim(s));
    }

    NOINLINE bool isMatchStrWithTrim(const char *s1, const char *s2) {
        return trim(s1) == trim(s2);
    }
}


constexpr Player BasePlayers[2] = {
    // プレイヤー1
    {
        setting::Ally_MAX_HP, setting::Ally_MAX_HP, 61, 61, 66, 66, setting::ALLY_SPEED, setting::ALLY_SPEED, 29, setting::ALLY_CURRENT_MP, // 最初のメンバー
        setting::ALLY_CURRENT_MP, false, false, 0, false, 0, -1,
        // specialCharge, dirtySpecialCharge, specialChargeTurn, inactive, paralysis, paralysisLevel, paralysisTurns
        8, 1.0, false, -1, 0, -1, // SpecialMedicineCount, defence, sleeping, sleepingTurn, BuffLevel, BuffTurns
        false, -1, 0, -1, 0, false, 1, 1, 1, -1, 0, -1, false, 2, false, -1, -1, 7, false
    }, // hasMagicMirror, MagicMirrorTurn, AtkBuffLevel, AtkBuffTurn, TensionLevel

    // プレイヤー2
    {
        setting::ENEMY_MAX_HP, setting::ENEMY_MAX_HP, 56, 56, 58, 58, setting::ENEMY_SPEED, setting::ENEMY_SPEED, 0, 255, // 最初のメンバー
        255, false, false, 0, false, 0, -1,
        // specialCharge, dirtySpecialCharge, specialChargeTurn, inactive, paralysis, paralysisLevel, paralysisTurns
        0, 1.0, false, -1, 0, -1, // SpecialMedicineCount, defence, sleeping, sleepingTurn, BuffLevel, BuffTurns
        false, -1, 0, -1, 0, false, 0, 0, 0, -1, 0, -1, false, 2, false, -1, -1, 7, false
    } // hasMagicMirror, MagicMirrorTurn, AtkBuffLevel, AtkBuffTurn, TensionLevel
};


#if defined(MINGW_BUILD)
#define __EMSCRIPTEN__
#define EMSCRIPTEN_KEEPALIVE
#endif

#ifdef __EMSCRIPTEN__
#if !defined(MINGW_BUILD) && !defined(MSVC_BUILD)
#include <emscripten/emscripten.h>
#endif
namespace {
    int valuesIndex = 0; // values[] の書き込み位置
    const int MAX = 350;
    int values1[MAX] = {0};
    // aActions[] は味方行動（ホイミ、味方攻撃、麻痺の場合は PARALYSIS）を格納する
    int aActions1[MAX] = {0};

    std::string wasmLastDump;
    std::string wasmLastError;
    uint64_t wasmLastTurnProcessed = 0;

    std::vector<std::string> splitTokens(const char *input) {
        std::vector<std::string> tokens;
        if (!input) {
            return tokens;
        }
        std::string current;
        for (const char *p = input; *p != '\0'; ++p) {
            if (std::isspace(static_cast<unsigned char>(*p))) {
                if (!current.empty()) {
                    tokens.push_back(current);
                    current.clear();
                }
            } else {
                current.push_back(*p);
            }
        }
        if (!current.empty()) {
            tokens.push_back(current);
        }
        return tokens;
    }

    bool buildResultsFromInput(const char *input) {
        wasmLastError.clear();
        if (input == nullptr) {
            wasmLastError = "input is null";
            return false;
        }

        // A worker reuses the same WASM instance for multiple searches.
        // ProcessInputBuilder appends through valuesIndex, so carrying the
        // previous request's state forward eventually writes past these
        // fixed-size buffers and also leaves stale actions in the next search.
        valuesIndex = 0;
        foundTurnOffset = 0;
        std::memset(values1, 0, sizeof(values1));
        std::memset(aActions1, 0, sizeof(aActions1));

        auto tokens = splitTokens(input);
        std::vector<std::string> argvStorage;
        argvStorage.reserve(tokens.size() + 4);
        argvStorage.push_back("wasm");
        argvStorage.push_back("0");
        argvStorage.push_back("0");
        argvStorage.push_back("0");
        for (const auto &token : tokens) {
            if (!token.empty()) {
                argvStorage.push_back(token);
            }
        }

        std::vector<char *> argv;
        argv.reserve(argvStorage.size());
        for (auto &arg : argvStorage) {
            argv.push_back(const_cast<char *>(arg.c_str()));
        }


        // values[] はダメージやホイミ/味方行動マーカー、麻痺マーカー (-10) を格納する



        if (!ProcessInputBuilder(static_cast<int>(argv.size()), argv.data(), aActions1, values1, valuesIndex)) {
            wasmLastError = "input parse failed";
            return false;
        }

        return true;
    }

    std::string buildDumpOutput(const Player copiedPlayers[2], uint64_t seed, int numThreads, bool dropbug) {
        if (isDefeated(copiedPlayers, seed, aActions1, values1)) {
            return "**YOU WILL NOW LOSE!**\n";
        }

        int32_t gene[350] = {0};
        int turns = 0;
        for (int i = 0; i < 349; ++i) {
            if (aActions1[i] != -1) {
                gene[i] = aActions1[i];
                turns++;
                continue;
            }
            gene[i] = -1;
            break;
        }
        if (turns >= 349) {
            gene[349] = -1;
        }

        std::stringstream ss;
        Player players[2] = {copiedPlayers[0], copiedPlayers[1]};
        SearchRequest(players, seed, gene, turns, 1, ss);

        return ss.str();
    }
}

extern "C" {
EMSCRIPTEN_KEEPALIVE int wasm_prepare_input(const char *input) {;
    if (!buildResultsFromInput(input)) {
        return 0;
    }

    return 1;
}

EMSCRIPTEN_KEEPALIVE const char *wasm_get_last_error() {
    return wasmLastError.c_str();
}

EMSCRIPTEN_KEEPALIVE uint64_t wasm_bruteforce_range(int resultIndex, uint64_t startSeed, uint64_t endSeed) {
    BattleEmulator::ResetTurnProcessed();
    foundSeeds = 0;
    FoundSeed = 0;
    seedMatches.clear();
    BruteForceMainLoop(BasePlayers, startSeed, endSeed, foundTurn + foundTurnOffset, aActions1, values1);
    wasmLastTurnProcessed = BattleEmulator::getTurnProcessed();

    if (foundSeeds == 1) {
        return FoundSeed;
    }
    return 0;
}

EMSCRIPTEN_KEEPALIVE uint64_t wasm_get_turn_processed() {
    return wasmLastTurnProcessed;
}

EMSCRIPTEN_KEEPALIVE int wasm_get_found_turn() {
    return foundSeeds == 1 ? foundTurn : 0;
}

EMSCRIPTEN_KEEPALIVE int wasm_get_input_turns(int) {
    return valuesIndex;
}

EMSCRIPTEN_KEEPALIVE int wasm_get_found_seeds() {
    return foundSeeds;
}

EMSCRIPTEN_KEEPALIVE const char *wasm_search_dump(int resultIndex, uint64_t seed, int numThreads, int dropbug) {
    BattleEmulator::ResetTurnProcessed();
    if (resultIndex < 0) {
        wasmLastError = "invalid result index";
        wasmLastDump.clear();
        return wasmLastDump.c_str();
    }

    wasmLastDump = buildDumpOutput(BasePlayers, seed, numThreads,
                                   dropbug != 0);
    wasmLastTurnProcessed = BattleEmulator::getTurnProcessed();
    return wasmLastDump.c_str();
}
}
#endif



int main(int argc, char *argv[]) {
    showHeader();

#ifdef DEBUG
    auto t0 = std::chrono::high_resolution_clock::now();
#endif
    //https://zenn.dev/reputeless/books/standard-cpp-for-competitive-programming/viewer/library-ios-iomanip#3.1-c-%E8%A8%80%E8%AA%9E%E3%81%AE%E5%85%A5%E5%87%BA%E5%8A%9B%E3%82%B9%E3%83%88%E3%83%AA%E3%83%BC%E3%83%A0%E3%81%A8%E3%81%AE%E5%90%8C%E6%9C%9F%E3%82%92%E7%84%A1%E5%8A%B9%E3%81%AB%E3%81%99%E3%82%8B
    //std::cin.tie(0)->sync_with_stdio(0);

#if defined(OPTIMIZE_MODE)

    int act[350] = {0};
    int counter = 0;
    act[counter++] = BattleEmulator::ATTACK_ALLY;
    act[counter++] = -1;
    SimpleParameterOptimizer::optimize(BasePlayers, 139924927+2, act, 1000, counter);

    return 0;
#endif




#ifdef DEBUG2
    uint64_t time1 = 0xa726623;

    int dummy[100];
    lcg::init(time1, false);
    int *position1 = new int(1);

    //ver: v4.0.3_vW_aa, seed: 0x3cc2e2c, actions: 25, 25, 25, 25, 26, 25, 59, 25, 27, 27, 59, 59, 23, 61, 27, 23, 59, 59, 61, 59, 23, 25, 25, 23, 25, 59, 25, 25, 61,

    /*
        *NowStateの各ビットの使用状況は下記の通りである。
        +-+-+-+-+-+-+-+-+- (* NowState) -+-+-+-+-+-+-+-+-+
           |            Name            |     size      |
        0  | Current Rotation Table     |     4bit      |
        4  | Rotation Internal State    |     4bit      |
        8  | Free Camera State          |     4bit      |
        12 | Turn Count Processed       |     20bit     |
        32 | Combo Previous Attack Id   |     2byte     |
        40 | Combo Counter              |     1byte     |
        +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
                                     合計 6Byte
    */

    auto *NowState = new uint64_t(0); //エミュレーターの内部ステートを表すint

    Player players1[2];

    int32_t gene1[350] = {
        25, 25, 25, 26, 61, 61, 25, 26, 56, 59, 26, 59, 59, 59, 59, 61, 59, 56, 59, 25, 59, 61, 25,
        BattleEmulator::ATTACK_ALLY};
    //0x22e2dbaf:
    //0x44dbafa: 25, 25, 25, 50, 54, 25, 50, 54, 56, 54, 25, 54, 53, 53, 25, 50, 25, 56, 54, 25, 54,
    //ver: v4.0.3_vS_aa, seed: 0x3e5f51b, actions: 25, 22, 22, 25, 25, 26, 25, 25, 59, 61, 25, 59, 23, 56, 25, 61, 61, 23, 61, 25, 56, 61, 59, 25,
    // int32_t gene1[350] = {
    //     25, 25, 25, 26, 25, 24, 25, 61, 23, 59, 61, 61, 23, 25, 23, 25, 59, 61, 61, 23, 25, 56, 25, 59, 59, 59, 25,
    //     BattleEmulator::ATTACK_ALLY};
    //gene1[19-1] = BattleEmulator::DEFENCE;
    int counter = 0;
    // int32_t gene1[350] = {0};
    // gene1[counter++] = BattleEmulator::ATTACK_ALLY;
    // gene1[counter++] = BattleEmulator::ATTACK_ALLY;
    // gene1[counter++] = BattleEmulator::ATTACK_ALLY;
    // gene1[counter++] = BattleEmulator::ATTACK_ALLY;
    // gene1[counter++] = BattleEmulator::ATTACK_ALLY;
    // gene1[counter++] = BattleEmulator::ATTACK_ALLY;
    // gene1[counter++] = BattleEmulator::ATTACK_ALLY;
    // gene1[counter++] = BattleEmulator::ATTACK_ALLY;
    // gene1[counter++] = BattleEmulator::ATTACK_ALLY;
    // //


    //
    // gene1[counter++] = BattleEmulator::MIRACLE_SLASH;
    // gene1[counter++] = BattleEmulator::MIRACLE_SLASH;
    // gene1[counter++] = BattleEmulator::ATTACK_ALLY;
    // gene1[counter++] = BattleEmulator::ATTACK_ALLY;
    // gene1[counter++] = BattleEmulator::CRACKLE;
    // gene1[counter++] = BattleEmulator::CRACKLE;
    // gene1[counter++] = BattleEmulator::CRACKLE;
    // gene1[counter++] = BattleEmulator::CRACKLE;
    // gene1[counter++] = BattleEmulator::ATTACK_ALLY;
    // gene1[counter++] = BattleEmulator::MIRACLE_SLASH;
    // gene1[counter++] = BattleEmulator::MIRACLE_SLASH;
    // gene1[counter++] = BattleEmulator::MIRACLE_SLASH;
    // gene1[counter++] = BattleEmulator::MIRACLE_SLASH;
    // gene1[counter++] = BattleEmulator::MIRACLE_SLASH;
    // gene1[counter++] = BattleEmulator::MIRACLE_SLASH;

    //for (int i = 0; i < 10; ++i) {
    (*NowState) = 0;
    (*position1) = 1;
    BattleResult dummy1;
    std::memcpy(players1, BasePlayers, sizeof(players1));
    BattleEmulator::Main(position1, (counter == 0 ? 1000 : counter), gene1, players1, &dummy1, time1, dummy, dummy, -1,
                         NowState);

    std::stringstream ss1;
    ss1 << time1 << " ";

    std::cout << dumpTable(dummy1, gene1, -1) << std::endl;
    //}
    delete position1;
    delete NowState;

    return 0;
#endif

#ifdef DEBUG3
    uint64_t seed = 0x01a44cc5;

    int actions[350] = {
        25, -1,
        //25, 25, 26, 25, 22, 25, 25, -1
        //        25, 25, 26, 25, 22, 25, 25, -1
    };
    Player Player5[2] = {BasePlayers[0], BasePlayers[1]};
    int debugTurns = 0;
    while (debugTurns < 349 && actions[debugTurns] != -1) ++debugTurns;
    std::stringstream ss;
    SearchRequest(Player5, seed, actions, debugTurns, 1, ss);
    std::cout << ss.str() << std::endl;

    std::cout << performanceLogger.rdbuf() << std::endl;

    return 0;
#endif

    if (argc < 5) {
        help(argv[0]);
        return 1;
    }

    // 戦闘発生時間の取得
    const int hours = toint(argv[1]);
    const int minutes = toint(argv[2]);
    const int seconds = toint(argv[3]);

    if (hours < 0 || minutes < 0 || seconds < 0) {
        std::cerr << "Invalid time parameters" << std::endl;
        return 1;
    }

    Player players2[2] = {BasePlayers[0], BasePlayers[1]};

    auto exitCode = ProgramMain(players2, hours, minutes, seconds, argc, argv);
    std::cout << performanceLogger.rdbuf();
#ifdef DEBUG
    auto t1 = std::chrono::high_resolution_clock::now();
    auto elapsed_time =
            std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count();
    std::cout << "elapsed time: " << double(elapsed_time) / 1000 << " ms" << std::endl;
#endif

    return exitCode;
}