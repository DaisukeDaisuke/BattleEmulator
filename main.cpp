#include <iostream>
#include <cstring>
#include <cmath>
#include <vector>
#include <iomanip>
#include <sstream>
#include <fstream>

#include "lcg.h"
#include "BattleEmulator.h"
#include "debug.h"
#include "ActionOptimizer.h"
#include "InputBuilder.h"
#include "LegacyDamageInput.h"

#if defined(DEBUG)


#include <chrono>

#endif

int foundTurn = 0;


namespace {
    // MinGW/GCC用のnoinline属性
#ifndef NOINLINE
#if defined(_MSC_VER)

#define NOINLINE __declspec(noinline)
#else
#define NOINLINE
#endif
#endif

    int toint(char *string);

    NOINLINE std::pair<char, int> toABCint(const char *str);

    //void processResult(const Player *copiedPlayers, const uint64_t seed, std::string input);

    std::string ltrim(const std::string &s);

    std::string rtrim(const std::string &s);

    std::string trim(const char *s);

    std::string trim(const std::string &s);

    bool isMatchStrWithTrim(const char *s1, const char *s2);

    void help(const char *program_name);

    bool SearchRequest(const Player copiedPlayers[2], uint64_t seed, const int aActions[350], int numThreads);

    uint64_t BruteForceRequest(const Player copiedPlayers[2], int hours, int minutes, int seconds, int turns,
                               int aActions[350], int damages[350]);

    void dumpTableMain(BattleResult &result1, Genome &genome, uint64_t seed, int turns);

    void printHeader(std::stringstream &ss);

    int foundSeeds = 0;

    uint64_t FoundSeed = 0;

    const char *version = "v7.0.4_vK_v3";

    std::stringstream performanceLogger = std::stringstream();

#if defined(lv17_sp22_tamahane_atk125_def93)

    constexpr int THREAD_COUNT = 4;

#elif defined(lv17_sp22_hagane_atk108_def93)

    constexpr int THREAD_COUNT = 5;

#endif
    // `InputBuilder` インスタンス作成
    InputBuilder builder;
    LegacyDamageInput sources;
#if defined(HAGANE)


    constexpr Player BasePlayers[2] = {
        // プレイヤー1
        {
            107, 107.0, 113, 113, 100, 100, 72, 72, 46, 38, // 最初のメンバー
            38, false, false, 0, false, 0, -1,
            // specialCharge, dirtySpecialCharge, specialChargeTurn, inactive, paralysis, paralysisLevel, paralysisTurns
            6, 1.0, false, -1, 0, -1, // SpecialMedicineCount, defence, sleeping, sleepingTurn, BuffLevel, BuffTurns
            false, -1, 0, -1, 0, false, 1, 1, 1, -1, 0, -1, false, 2, false, -1
        }, // hasMagicMirror, MagicMirrorTurn, AtkBuffLevel, AtkBuffTurn, TensionLevel

        // プレイヤー2
        {
            796, 796.0, 80, 80, 78, 78, 56, 56, 0, 255, // 最初のメンバー
            255, false, false, 0, false, 0, -1,
            // specialCharge, dirtySpecialCharge, specialChargeTurn, inactive, paralysis, paralysisLevel, paralysisTurns
            0, 1.0, false, -1, 0, -1, // SpecialMedicineCount, defence, sleeping, sleepingTurn, BuffLevel, BuffTurns
            false, -1, 0, -1, 0, false, 0, 0, 0, -1, 0, -1, false, 2, false, -1
        } // hasMagicMirror, MagicMirrorTurn, AtkBuffLevel, AtkBuffTurn, TensionLevel
    };

#elif defined(TAMAHANE)


#elif defined(lv17_sp22_tamahane_atk125_def93)

    constexpr Player BasePlayers[2] = {
        // プレイヤー1
        {
            98, 98.0, 121, 121, 96, 96, 65, 65, 38, 34, // 最初のメンバー
            34, false, false, 0, false, 0, -1,
            // specialCharge, dirtySpecialCharge, specialChargeTurn, inactive, paralysis, paralysisLevel, paralysisTurns
            8, 1.0, false, -1, 0, -1, // SpecialMedicineCount, defence, sleeping, sleepingTurn, BuffLevel, BuffTurns
            false, -1, 0, -1, 0, false, 1, 1, 1, -1, 0, -1, false, 0, false, -1
        }, // hasMagicMirror, MagicMirrorTurn, AtkBuffLevel, AtkBuffTurn, TensionLevel

        // プレイヤー2
        {
            1256, 1256.0, 110, 110, 90, 90, 36, 36, 0, 255, // 最初のメンバー
            255, false, false, 0, false, 0, -1,
            // specialCharge, dirtySpecialCharge, specialChargeTurn, inactive, paralysis, paralysisLevel, paralysisTurns
            0, 1.0, false, -1, 0, -1, // SpecialMedicineCount, defence, sleeping, sleepingTurn, BuffLevel, BuffTurns
            false, -1, 0, -1, 0, false, 0, 0, 0, -1, 0, -1, false, 2, false, -1
        } // hasMagicMirror, MagicMirrorTurn, AtkBuffLevel, AtkBuffTurn, TensionLevel
    };

#elif defined(lv17_sp22_hagane_atk108_def93)
    constexpr Player BasePlayers[2] = {
        // プレイヤー1
        {
            98, 98.0, 104, 104, 96, 96, 65, 65, 38, 34, // 最初のメンバー
            34, false, false, 0, false, 0, -1,
            // specialCharge, dirtySpecialCharge, specialChargeTurn, inactive, paralysis, paralysisLevel, paralysisTurns
            8, 1.0, false, -1, 0, -1, // SpecialMedicineCount, defence, sleeping, sleepingTurn, BuffLevel, BuffTurns
            false, -1, 0, -1, 0, false, 1, 1, 1, -1, 0, -1, false, 2, false, -1
        }, // hasMagicMirror, MagicMirrorTurn, AtkBuffLevel, AtkBuffTurn, TensionLevel

        // プレイヤー2
        {
            1256, 1256.0, 110, 110, 90, 90, 36, 36, 0, 255, // 最初のメンバー
            255, false, false, 0, false, 0, -1,
            // specialCharge, dirtySpecialCharge, specialChargeTurn, inactive, paralysis, paralysisLevel, paralysisTurns
            0, 1.0, false, -1, 0, -1, // SpecialMedicineCount, defence, sleeping, sleepingTurn, BuffLevel, BuffTurns
            false, -1, 0, -1, 0, false, 0, 0, 0, -1, 0, -1, false, 2, false, -1
        } // hasMagicMirror, MagicMirrorTurn, AtkBuffLevel, AtkBuffTurn, TensionLevel
    };
#endif

    // ヘッダーを出力する関数
    void printHeader(std::stringstream &ss) {
        ss << std::left << std::setw(6) << "turn"
                << std::setw(18) << "sp"
                << std::setw(8) << "equip"
                << std::setw(18) << "aAct"
                << std::setw(18) << "eAct1"
                << std::setw(6) << "aD"
                << std::setw(6) << "eD1"
                << std::setw(6) << "ahp"
                << std::setw(6) << "ehp"
                << std::setw(6) << "amp"
                << std::setw(6) << "ini"
                << std::setw(6) << "Sct" << "\n";
        ss << std::string(107, '-') << "\n"; // 区切り線を出力
    }

    std::string dumpTable(BattleResult &result, int32_t gene[350], int PastTurns);

    std::string dumpTable(BattleResult &result, int32_t gene[350], int PastTurns) {
        std::stringstream ss6;
        printHeader(ss6);
        int currentTurn = -1;
        int eDamage[2] = {-1, -1}, aDamage = -1;
        bool initiative_tmp = false;
        std::string eAction[2], aAction, equipmentChange, sp, tmpState, ATKTurn1, DEFTurn1, magicMirrorTurn1, specialChargeTurn1, amp1,
                ahp2,
                ehp2, amp2, poisonTurn1, SpeedTurn1;
        auto counter = 0;
        // データのループ
        for (int i = 0; i < result.position; ++i) {
            auto action = result.actions[i] & BattleEmulator::ACTION_ID_MASK;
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
                                << std::setw(6) << (initiative_tmp == 1 ? "yes" : "")
                                << std::setw(6) << specialChargeTurn1
                                << std::setw(11) << "" << "\n";
                    }
                }
                // ターンの初期化
                currentTurn = turn;
                eAction[0] = "";
                eAction[1] = "";
                aAction = "";
                equipmentChange = "";
                eDamage[0] = 0;
                eDamage[1] = 0;
                aDamage = 0;
                sp = "";
                initiative_tmp = false;
                counter = 0;
                ATKTurn1 = "";
                DEFTurn1 = "";
                poisonTurn1 = "";
                SpeedTurn1 = "";
                magicMirrorTurn1 = "";
                specialChargeTurn1 = "";
            }

            if (result.actions[i] & BattleEmulator::ACTION_EQUIPMENT_CHANGED)
                equipmentChange = (result.actions[i] & BattleEmulator::ACTION_BARE_HANDS) ? "sude" : "on";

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
                    if (!initiative && (action == BattleEmulator::TURN_SKIPPED || action == BattleEmulator::PARALYSIS ||
                                        action == BattleEmulator::SLEEPING)) {
                        sp = "---------------";
                    }
                    if ((action == BattleEmulator::CURE_SLEEPING || action == BattleEmulator::CURE_PARALYSIS)) {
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
                    << std::setw(6) << (initiative_tmp == 1 ? "yes" : "")
                    << std::setw(6) << specialChargeTurn1
                    << std::setw(11) << "" << "\n";
        }

        return ss6.str();
    }

    void showHeader() {
#if defined(BUILD_DATE)

        const auto buildDate = BUILD_DATE;
#else
        const std::string buildDate = "Unknown";
#endif

#if defined(BUILD_TIME)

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

#if __EMSCRIPTEN__
# elif defined(MULTITHREADING)
        std::string multiThreading = ", multithreading is supported, -j " + std::to_string(THREAD_COUNT);
#elif defined(NO_MULTITHREADING)
        std::string multiThreading = ", multithreading is disabled";
#endif
#if defined(OPTIMIZATION_O3_ENABLED)
        std::cout << "dq9 Lleviathan battle emulator " << version << " (Optimized for O3), Build date: " <<
                buildDate
                << ", " <<
                buildTime << " UTC/GMT, Compiler: " << compiler << multiThreading << std::endl;
#elif defined(OPTIMIZATION_O2_ENABLED)
        std::cout << "dq9 Lleviathan battle emulator " << version << " (Optimized for O2), Build date: " << buildDate << ", " << buildTime  << " UTC/GMT, Compiler: " << compiler << multiThreading << std::endl;
#elif defined(NO_OPTIMIZATION)
        std::cout << "dq9 Lleviathan battle emulator " << version << " (No optimization), Build date: " << buildDate <<
                ", " << buildTime << " UTC/GMT, Compiler: " << compiler << multiThreading << std::endl;
#else
        std::cout << "dq9 Corvus battle emulator" << version << " (Unknown build configuration), Build date: " << buildDate << ", " << buildTime   << " UTC, Compiler: " << compiler << std::endl;
#endif
    }

    void help(const char *program_name) {
        std::cout << "Usage: " << program_name << " h m s [actions...]" << std::endl;
        std::cout << "tables" << std::endl;
        std::cout << BattleEmulator::getActionName(BattleEmulator::ATTACK_ENEMY) << R"(: "10")" << std::endl;
        std::cout << BattleEmulator::getActionName(BattleEmulator::MASSIVE_SWIPE) << R"(: "n30")" << std::endl;
        std::cout << BattleEmulator::getActionName(BattleEmulator::DISRUPTIVE_WAVE) << R"(: "t30")" << std::endl;
        std::cout << "WARNING: Please input 0 damage attacks (such as shield guard) correctly" << std::endl;
        std::cout << "example: " << program_name << " 0 9 17 a42 30 a38 30 h t36 a42 32 h 31" << std::endl;
        // std::cout << "example: " << program_name << " 0 2 26 26 r 21 32 r b b 22 35 b 23 36 0 22 h" << std::endl;
        std::cerr << "error: Not enough argc!!" << std::endl;
    }

    NOINLINE bool ProcessInputBuilder(int argc, char *argv[]) {
        if (!sources.separate(argc, argv)) return false;
        // 4番目以降の引数を `push()` に入れる
        for (int i = 4; i < argc; ++i) {
            if (isMatchStrWithTrim(argv[i], "ac") || isMatchStrWithTrim(argv[i], "def")) {
                builder.push(0, isMatchStrWithTrim(argv[i], "ac") ? 'z' : 'd');
                continue;
            }
            if (isMatchStrWithTrim(argv[i], "heal")) {
                builder.pushHeal(BattleEmulator::HEAL);
                continue;
            }
            if (isMatchStrWithTrim(argv[i], "x")) {
                builder.push(0, 'x');
                continue;
            }
            if (isMatchStrWithTrim(argv[i], "h") || isMatchStrWithTrim(argv[i], "ah")) {
                builder.push(-5, 'h');
                continue;
            }
            auto [prefix, damage] = toABCint(argv[i]);
            if (damage >= 0) {
                if (prefix == 'a' || prefix == 'k' || prefix == 'l' || prefix == 'v' || prefix == 'g' || prefix == 'q') {
                    builder.push(-6, 't'); //攻撃フォローアップ
                }
                if (prefix == 't') {
                    builder.push(-7, 'w'); //つなみフォローアップ
                }
                if (prefix == 'n') {
                    builder.push(-8, 'm'); //なぎはらいフォローアップ
                }
                if (prefix == '\0') {
                    builder.push(-9, 'j'); //敵攻撃フォローアップ
                }
                builder.push(damage, prefix);
            } else {
                std::cerr << "Invalid damage value at argv[" << i << "]" << std::endl;
                return false;
            }
        }
        return true;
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

    NOINLINE int ProgramMain(int hours, int minutes, int seconds) {
        // 構造体の組み合わせを作成
        try {
            auto results = sources.checked(builder.makeStructure());
            for (const auto &result: results) {
                result.print(); // 結果の出力

                // スタックを配列に変換
                int aActions[350] = {0};
                int damages[350] = {0};

                // Aactions をスタックにコピー
                for (int i = 0; i < result.AactionsCounter; ++i) {
                    aActions[i] = result.Aactions[i];
                }
                aActions[result.AactionsCounter] = -1;

                // AII_damage をスタックにコピー
                for (int i = 0; i < result.AII_damageCounter; ++i) {
                    damages[i] = result.AII_damage[i];
                }
                damages[result.AII_damageCounter] = -1;


                FoundSeed = 0;
                foundSeeds = 0;
                auto seed = BruteForceRequest(BasePlayers, hours, minutes, seconds, result.AactionsCounter, aActions,
                                              damages);
                if (foundSeeds == 1) {
                    if (isDefeated(BasePlayers, seed, aActions, damages)) {
                        std::cout << "**YOU WILL NOW LOSE!**\n";
                        continue;
                    }
                    if (!SearchRequest(BasePlayers, seed, aActions, THREAD_COUNT)) {
                        std::cout << "The first search request failed." << std::endl;
                    }
                }
            }
        } catch (const std::runtime_error &e) {
            std::cerr << e.what() << std::endl;
            return 1;
        }
        return 0;
    }

    void dumpTableMain(BattleResult &result1, Genome &genome, uint64_t seed, int turns) {
        std::cout << dumpTable(result1, genome.actions, turns) << std::endl;



        std::cout << "ver: "<< version << ", atk: "<< BasePlayers[0].atk << ", def: " << BasePlayers[0].def << ", seed: ";
        std::cout << "0x" << std::hex << seed << std::dec << std::endl << "actions: ";

        for (auto i = 0; i < genome.processed; ++i) {
            if (genome.actions[i] == 0 || genome.actions[i] == -1) {
                break;
            }
            std::cout << genome.actions[i] << ", ";
        }
        std::cout << std::endl;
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
                "Performance: " << std::fixed << std::setprecision(2) << performance << " mann turns/s" << std::endl;
    }

    bool SearchRequest(const Player copiedPlayers[2], uint64_t seed, const int aActions[350], int numThreads) {
#if defined(DEBUG)

        auto t0 = std::chrono::high_resolution_clock::now();
        BattleEmulator::ResetTurnProcessed();
#endif

        int turns = 0;
        while (turns < 350 && aActions[turns] != -1) ++turns;
        if (turns == 350) return false;

        auto genome = ActionOptimizer::RunAlgorithm(copiedPlayers, seed, aActions);
        if (!genome.Initialized || genome.EnemyPlayer.hp != 0) {
            std::cout << "Search result: victory=0 prefix=" << turns
                      << " (no replay-verified victory within the search budget)\n";
            return false;
        }

        BattleResult result1;
        Player players[2] = {copiedPlayers[0], copiedPlayers[1]};

       int position = 1;
        uint64_t nowState = 0;

        lcg::init(seed, true);
        BattleEmulator::Main(&position, genome.processed, genome.actions, players, &result1, seed, nullptr, nullptr, -1,
                             &nowState);
        if (players[1].hp != 0 || result1.position != genome.fitness
            || position != genome.position || nowState != genome.state) return false;
#if defined(DEBUG)
        const auto elapsed = std::chrono::duration_cast<std::chrono::microseconds>(
            std::chrono::high_resolution_clock::now() - t0).count();
        PerformanceDebug("Searcher", BattleEmulator::getTurnProcessed(), static_cast<double>(elapsed), 0);
#endif
        foundTurn = turns;
        std::cout << "Search result: victory=1 enemy_hp=" << players[1].hp
                  << " position=" << result1.position << " turns=" << genome.processed
                  << " prefix=" << turns << " rng_cursor=" << position << "\n";
        dumpTableMain(result1, genome, seed, turns);

        return true;
    }
    void BruteForceMainLoop(const Player copiedPlayers[2], uint64_t start, uint64_t end, int turns, int gene[350],
                            int damages[350]) {
        int *position = new int(1);
        auto *nowState = new uint64_t(0);
        constexpr int maxElement = 350;
        // The last observation can be an enemy hit before the next ally command.
        const int scanTurns = turns < maxElement ? turns + 1 : maxElement;
        for (uint64_t seed = start; seed < end; ++seed) {
            lcg::init(seed);
            (*nowState) = 0;
            (*position) = 1;
            Player players[2] = {copiedPlayers[0], copiedPlayers[1]};


            bool resultBool = BattleEmulator::Main(position, scanTurns, gene, players,
                                                  nullptr, seed, nullptr, damages,
                                                   maxElement,
                                                   nowState);
            if (resultBool) {
                std::cout << seed << std::endl;
                FoundSeed = seed;
                foundSeeds++;
                foundTurn = BattleEmulator::observedTurn;
            }
        }
        delete position;
        delete nowState;
    }

    // ブルートフォースリクエスト関数
    [[nodiscard]] uint64_t BruteForceRequest(const Player copiedPlayers[2], int hours, int minutes, int seconds,
                                             int turns,
                                             int aActions[350], int damages[350]) {
#if defined(DEBUG)

        auto t0 = std::chrono::high_resolution_clock::now();
#endif

        std::cout << "BruteForceRequest executed with time " << hours << ":" << minutes << ":" << seconds << std::endl;
        // std::cout << "\naActions: ";
        // for (int i = 0; i < 350 && aActions[i] != -1; ++i) std::cout << aActions[i] << " ";
        // std::cout << "\ndamages: ";
        // for (int i = 0; i < 350 && damages[i] != -1; ++i) std::cout << damages[i] << " ";
        // std::cout << std::endl;
        BattleEmulator::ResetTurnProcessed();

        foundSeeds = 0;
        FoundSeed = 0;

        int totalSeconds = hours * 3600 + minutes * 60 + seconds;
        totalSeconds = totalSeconds - 15;
        auto time1 = static_cast<uint64_t>(floor((totalSeconds - 4.5) * (1 / 0.12515)));
        time1 = time1 << 16;

        auto time2 = static_cast<uint64_t>(floor((totalSeconds + 4.5) * (1 / 0.125155)));
        time2 = time2 << 16;
        int32_t gene[350] = {0};
        for (int i = 0; i < 349; ++i) {
            gene[i] = aActions[i];
            if (aActions[i] == -1) {
                gene[i] = -1;
                break;
            }
        }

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

        BruteForceMainLoop(copiedPlayers, time1, time2, turns, gene, damages);

        std::cout << std::endl << "found: " << foundSeeds << std::endl;

        if (foundSeeds == 1) {
#if defined(DEBUG)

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
        FoundSeed = 0;
        foundSeeds = 0;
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
}

int main(int argc, char *argv[]) {
    if (argc == 2 && isMatchStrWithTrim(argv[1], "h")) {
        showHeader();
        return 0;
    }
#if defined(DEBUG)

    auto t0 = std::chrono::high_resolution_clock::now();
#endif


    //https://zenn.dev/reputeless/books/standard-cpp-for-competitive-programming/viewer/library-ios-iomanip#3.1-c-%E8%A8%80%E8%AA%9E%E3%81%AE%E5%85%A5%E5%87%BA%E5%8A%9B%E3%82%B9%E3%83%88%E3%83%AA%E3%83%BC%E3%83%A0%E3%81%A8%E3%81%AE%E5%90%8C%E6%9C%9F%E3%82%92%E7%84%A1%E5%8A%B9%E3%81%AB%E3%81%99%E3%82%8B
    //std::cin.tie(0)->sync_with_stdio(0);


#if defined(DEBUG2)
    //THIS DEBUG CODE!
    uint64_t time1 = 0x4161c0b;

    int dummy[100];
    lcg::init(time1, false);
    int *position1 = new int(1);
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
    //int32_t gene1[350] = {0};
    //0x3054ea5: 25, 59, 50, 59, 50, 25, 50, 25, 50, 25, 25, 50, 58, 25, 50, 56, 25, 58, 25, 53, 53, 50, 25, 56, 59, 25, 59,
    int32_t gene1[350] = {
        25, 25, 25, 50, 25, 50, 58, 50, 57, 25, 50, 25, 50, 25, 56, 57, 57, 59, 53, 50, 25, 56, 25, 25, 61, 59, 59,
        BattleEmulator::ATTACK_ALLY
    };
    //gene1[19-1] = BattleEmulator::DEFENCE;
    int counter = 0;
    //
    // gene1[counter++] = BattleEmulator::ATTACK_ALLY;
    // gene1[counter++] = BattleEmulator::DRAGON_SLASH;
    // gene1[counter++] = BattleEmulator::ATTACK_ALLY;
    // gene1[counter++] = BattleEmulator::ATTACK_ALLY;
    // gene1[counter++] = BattleEmulator::SPECIAL_MEDICINE;
    // gene1[counter++] = BattleEmulator::ATTACK_ALLY;
    // gene1[counter++] = BattleEmulator::ATTACK_ALLY;
    // gene1[counter++] = BattleEmulator::ATTACK_ALLY;
    // gene1[counter++] = BattleEmulator::ATTACK_ALLY;
    // gene1[counter++] = BattleEmulator::SPECIAL_MEDICINE;
    // gene1[counter++] = BattleEmulator::ATTACK_ALLY;
    // gene1[counter++] = BattleEmulator::ATTACK_ALLY;
    // gene1[counter++] = BattleEmulator::ATTACK_ALLY;
    // gene1[counter++] = BattleEmulator::SPECIAL_MEDICINE;
    // gene1[counter++] = BattleEmulator::ATTACK_ALLY;
    // gene1[counter++] = BattleEmulator::ATTACK_ALLY;
    // gene1[counter++] = BattleEmulator::SPECIAL_MEDICINE;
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
    std::optional<BattleResult> dummy1;
    dummy1 = BattleResult();
    std::memcpy(players1, BasePlayers, sizeof(players1));
    BattleEmulator::Main(position1, (counter == 0 ? 1000 : counter), gene1, players1, dummy1, time1, dummy, dummy, -1,
                         NowState);

    std::stringstream ss1;
    ss1 << time1 << " ";

    if (dummy1.has_value()) {
        std::cout << dumpTable(dummy1.value(), gene1, -1) << std::endl;
    }
    //}
    delete position1;
    delete NowState;

    return 0;
#endif

#if defined(DEBUG3)

    uint64_t seed = 0x03751013;

    int actions[350] = {BattleEmulator::ATTACK_ALLY, -1,};
    // Optional diagnostic input: DEBUG3 [seed [prefix action IDs...]].
    // The no-argument input and the DEBUG3 -> SearchRequest route remain unchanged.
    try {
        if (argc > 1) {
            size_t end = 0;
            seed = std::stoull(argv[1], &end, 0);
            if (argv[1][end] != '\0' || seed == 0)
                throw std::invalid_argument("invalid seed");
        }
        if (argc > 2) {
            if (argc - 2 >= 350) throw std::invalid_argument("prefix is too long");
            std::fill(std::begin(actions), std::end(actions), -1);
            for (int i = 2; i < argc; ++i) {
                size_t end = 0;
                const int action = std::stoi(argv[i], &end, 0);
                if (argv[i][end] != '\0' || action <= 0)
                    throw std::invalid_argument("invalid prefix action");
                actions[i - 2] = action;
            }
        }
    } catch (const std::exception& e) {
        std::cerr << "DEBUG3 input: " << e.what() << '\n';
        return 1;
    }
    const bool success = SearchRequest(BasePlayers, seed, actions, THREAD_COUNT);

    std::cout << performanceLogger.rdbuf() << std::endl;

    return success ? 0 : 1;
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


    if (!ProcessInputBuilder(argc, argv)) return 1;
    auto exitCode = ProgramMain(hours, minutes, seconds);
    std::cout << performanceLogger.rdbuf();
#if defined(DEBUG)

    auto t1 = std::chrono::high_resolution_clock::now();
    auto elapsed_time =
            std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count();
    std::cout << "elapsed time: " << double(elapsed_time) / 1000 << " ms" << std::endl;
#endif

    return exitCode;
}


#if defined(MINGW_BUILD)
#define __EMSCRIPTEN__
#define EMSCRIPTEN_KEEPALIVE
#endif

#ifdef __EMSCRIPTEN__
#if !defined(MINGW_BUILD) && !defined(MSVC_BUILD)
#include <emscripten/emscripten.h>
#endif

namespace {
    std::vector<ResultStructure> wasmResults;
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

        builder.clear();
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

        if (!ProcessInputBuilder(static_cast<int>(argv.size()), argv.data())) {
            wasmLastError = "input parse failed";
            return false;
        }

        try {
            wasmResults = sources.checked(builder.makeStructure());
        } catch (const std::exception &e) {
            wasmLastError = e.what();
            return false;
        }

        builder.clear();
        if (wasmResults.empty()) {
            wasmLastError = "no input combinations";
            return false;
        }
        return true;
    }

    void fillArraysFromResult(const ResultStructure &result, int aActions[350], int damages[350]) {
        for (int i = 0; i < 350; ++i) {
            aActions[i] = 0;
            damages[i] = 0;
        }
        for (int i = 0; i < result.AactionsCounter; ++i) {
            aActions[i] = result.Aactions[i];
        }
        aActions[result.AactionsCounter] = -1;
        for (int i = 0; i < result.AII_damageCounter; ++i) {
            damages[i] = result.AII_damage[i];
        }
        damages[result.AII_damageCounter] = -1;
    }

    std::string buildDumpOutput(const Player copiedPlayers[2], uint64_t seed, const ResultStructure &result,
                                int numThreads, bool dropbug) {
        if (result.AactionsCounter < 0 || result.AactionsCounter >= 350)
            return "SearchRequest failed: prefix does not fit the action buffer.";
        int32_t gene[350];
        std::fill(std::begin(gene), std::end(gene), -1);
        const int turns = result.AactionsCounter;
        std::copy_n(result.Aactions, turns, gene);

        auto genome = ActionOptimizer::RunAlgorithm(copiedPlayers, seed, gene);

        if (!genome.Initialized || genome.EnemyPlayer.hp != 0) {
            return "SearchRequest failed: no replay-verified victory within the search budget.";
        }

        BattleResult result1;
        result1 = BattleResult();
        Player players[2] = {copiedPlayers[0], copiedPlayers[1]};

        int position = 1;
        uint64_t nowState = 0;

        lcg::init(seed, true);
        BattleEmulator::Main(&position, genome.processed, genome.actions, players, &result1, seed, nullptr, nullptr, -1,
                             &nowState);
        if (players[1].hp != 0 || result1.position != genome.fitness
            || position != genome.position || nowState != genome.state)
            return "SearchRequest failed: exact replay mismatch.";
        foundTurn = turns;

        std::stringstream ss;
        ss << "Search result: victory=1 enemy_hp=" << players[1].hp
           << " position=" << result1.position << " turns=" << genome.processed
           << " prefix=" << turns << " rng_cursor=" << position << "\n";
        ss << dumpTable(result1, genome.actions, foundTurn) << "\n";
        ss << "ver: " << version << ", atk: " << BasePlayers[0].atk << ", def: " << BasePlayers[0].def << ", seed: ";
        ss << "0x" << std::hex << seed << std::dec << "\n" << "actions: ";
        for (auto i = 0; i < genome.processed; ++i) {
            if (genome.actions[i] == 0 || genome.actions[i] == -1) {
                break;
            }
            ss << genome.actions[i] << ", ";
        }
        ss << "\n";
        return ss.str();
    }
}

extern "C" {
EMSCRIPTEN_KEEPALIVE int wasm_prepare_input(const char *input) {
    if (!buildResultsFromInput(input)) {
        return 0;
    }
    return static_cast<int>(wasmResults.size());
}

EMSCRIPTEN_KEEPALIVE const char *wasm_get_last_error() {
    return wasmLastError.c_str();
}

EMSCRIPTEN_KEEPALIVE uint64_t wasm_bruteforce_range(int resultIndex, uint64_t startSeed, uint64_t endSeed) {
    if (resultIndex < 0 || resultIndex >= static_cast<int>(wasmResults.size())) {
        wasmLastError = "invalid result index";
        return 0;
    }

    int aActions[350] = {0};
    int damages[350] = {0};
    const auto &result = wasmResults[static_cast<size_t>(resultIndex)];
    fillArraysFromResult(result, aActions, damages);

    BattleEmulator::ResetTurnProcessed();
    foundSeeds = 0;
    FoundSeed = 0;
    BruteForceMainLoop(BasePlayers, startSeed, endSeed, result.AactionsCounter, aActions, damages);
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

EMSCRIPTEN_KEEPALIVE int wasm_get_input_turns(int index) {
    return index >= 0 && index < static_cast<int>(wasmResults.size()) ? wasmResults[index].AactionsCounter : 0;
}

EMSCRIPTEN_KEEPALIVE int wasm_get_found_seeds() {
    return foundSeeds;
}

EMSCRIPTEN_KEEPALIVE const char *wasm_search_dump(int resultIndex, uint64_t seed, int numThreads, int dropbug) {
    BattleEmulator::ResetTurnProcessed();

    if (resultIndex < 0 || resultIndex >= static_cast<int>(wasmResults.size())) {
        wasmLastError = "invalid result index";
        wasmLastDump.clear();
        return wasmLastDump.c_str();
    }

    const auto &result = wasmResults[static_cast<size_t>(resultIndex)];
    if (result.AactionsCounter >= 0 && result.AactionsCounter < 350 &&
        result.AII_damageCounter >= 0 && result.AII_damageCounter < 350) {
        int actions[350] = {}, damages[350] = {};
        fillArraysFromResult(result, actions, damages);
        if (isDefeated(BasePlayers, seed, actions, damages)) {
            wasmLastDump = "**YOU WILL NOW LOSE!**\n";
            wasmLastTurnProcessed = BattleEmulator::getTurnProcessed();
            return wasmLastDump.c_str();
        }
    }
    wasmLastDump = buildDumpOutput(BasePlayers, seed, wasmResults[static_cast<size_t>(resultIndex)], numThreads,
                                   dropbug != 0);
    wasmLastTurnProcessed = BattleEmulator::getTurnProcessed();
    return wasmLastDump.c_str();
}
}
#endif