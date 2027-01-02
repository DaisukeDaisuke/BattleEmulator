#include "BaramosSearch.h"
#include "DamageSources.h"
#include "lcg.h"
#include <charconv>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string_view>
#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#else
#define EMSCRIPTEN_KEEPALIVE
#endif

namespace {
using Engine = BattleEmulator;
// バラモス.dst, first command menu. Current HP/MP differ from their maxima.
const Player copiedPlayers[2] = {
    {312, 314, 326, 326, 298, 298, 196, 238, 155, 171},
    {6500, 6500, 400, 400, 400, 400, 200, 0, 255, 255}
};

BaramosInput input;
auto &aActions5 = input.hero; // native Frontend adapter
std::string wasmLastError, dump;
uint64_t turnsProcessed = 0;
int hits = 0, foundTurn = 0;

template<size_t N>
bool parseList(std::string_view text, int (&values)[N], int &count) {
    const char *p = text.data(), *end = p + text.size();
    while (p < end) {
        if (*p == ' ') { ++p; continue; }
        if (count >= int(N)) return false;
        auto [next, error] = std::from_chars(p, end, values[count]);
        if (error != std::errc{} || values[count] < 0 || (next < end && *next != ' ')) return false;
        ++count;
        p = next;
    }
    return true;
}

bool parse(std::string text) {
    input = {};
    damage_source::Sources sources;
    if (!sources.split(text, 3)) return false;
    const std::string_view line(text);
    const auto a = line.find('-');
    if (a == line.npos) return false;
    const auto b = line.find('-', a + 1);
    if (b == line.npos) return false;
    if (!parseList(line.substr(0, a), input.enemy, input.enemyCount) ||
        !parseList(line.substr(a+1, b-a-1), input.hero, input.heroCount) ||
        !parseList(line.substr(b+1), input.amounts, input.amountCount) ||
        !sources.bind(input.amounts, input.amountCount)) return false;
    int expected = 0;
    for (int i = 0; i < input.heroCount; ++i) {
        if (Engine::cost(input.hero[i]) < 0) return false;
        expected += Engine::damaging(input.hero[i]);
    }
    for (int i = 0; i < input.enemyCount; ++i) expected += Engine::damaging(input.enemy[i]);
    return input.heroCount + input.enemyCount > 0 && input.amountCount == expected;
}

const char *getActionName(int packed) {
    switch (packed & 0xffff) {
        case Engine::ATTACK_ALLY:
        case Engine::ATTACK_ENEMY: return "通常攻撃";
        case Engine::CRITICAL_ATTACK: return "痛恨の一撃";
        case Engine::MERA_ZOMA: return "メラゾーマ";
        case Engine::DISRUPTIVE_WAVE: return "いてつくはどう";
        case Engine::INACTIVE_ENEMY: return "みとれ";
        case Engine::KABOOM: return "イオナズン";
        case Engine::SCORCH: return "しゃくねつ";
        case Engine::HEAL: return "ホイミ";
        case Engine::DEFENCE: return "ぼうぎょ";
        case Engine::BUFF: return "スカラ";
        case Engine::MAGIC_MIRROR: return "ミラーシールド";
        case Engine::MORE_HEAL: return "ベホイム";
        case Engine::DOUBLE_UP: return "すてみ";
        case Engine::MULTITHRUST: return "さみだれづき";
        case Engine::MIDHEAL: return "ベホイミ";
        case Engine::FULLHEAL: return "ベホマ";
        case Engine::DEFENDING_CHAMPION: return "大ぼうぎょ";
        case Engine::MERCURIAL_THRUST: return "しっぷうづき";
        case Engine::THUNDER_THRUST: return "一閃づき";
        case Engine::GOSPEL_SONG: return "ゴスペルソング";
        case Engine::PSYCHE_UP_ALLY: return "ためる";
        case Engine::INSULATE: return "バーハ";
        case Engine::FUBAAHA: return "フバーハ";
        default: return "不明";
    }
}

const char *weaponName(int attack) {
    switch (attack) {
        case Engine::SpearATK: return "槍";
        case Engine::BareATK: return "素手";
        case Engine::GanannATK: return "ガナンのおうしゃく";
        case Engine::UminariATK: return "うみなりの杖";
        default: return "不明";
    }
}

// setw counts UTF-8 bytes. Our labels contain only ASCII and full-width
// Japanese characters, so each three-byte character needs one extra byte.
void label(std::ostream &out, int width, std::string_view text) {
    for (unsigned char c : text) if (c >= 0xe0) ++width;
    out << std::setw(width) << text;
}

std::string amount(const BaramosRow &row, int i, int startingHp) {
    const auto &turn = row.turn;
    if (Engine::damaging(turn.actions[i])) return std::to_string(turn.damages[i]);
    if (!turn.damages[i]) return "";
    // One hero action per turn. Show actual HP restored, not Fullheal's 999.
    int healed = row.hp - startingHp;
    for (int j = 0; j < turn.position; ++j)
        if (Engine::enemy(turn.actions[j]) && !turn.reflected[j]) healed += turn.damages[j];
    return "+" + std::to_string(healed);
}

int startingHp(const BaramosResult &result, int t) {
    return t ? result.rows[t-1].hp : copiedPlayers[0].hp;
}

void dumpRows(std::ostream &out, const BaramosResult &result, int limit) {
    if (limit <= result.prefixLength) return;
    out << std::left << std::setw(6) << "turn" << std::setw(20) << "equip" << std::setw(24) << "aAct"
        << std::setw(18) << "eAct1" << std::setw(18) << "eAct2";
    for (auto title : {"aD", "eD1", "eD2", "ahp", "ehp", "amp", "ini", "ATT", "DET", "MMT", "BHT", "Sct"})
        out << std::setw(6) << title;
    out << '\n' << std::string(158, '-') << '\n';
    for (int t = result.prefixLength; t < limit; ++t) {
        const auto &row = result.rows[t];
        const auto &turn = row.turn;
        std::string enemy[2], damage[2], heroDamage;
        int count = 0;
        for (int i = 0; i < turn.position; ++i) {
            if (Engine::enemy(turn.actions[i])) {
                enemy[count] = getActionName(turn.actions[i]);
                if (turn.reflected[i]) enemy[count] += "(反射)";
                damage[count++] = amount(row, i, startingHp(result, t));
            } else heroDamage = amount(row, i, startingHp(result, t));
        }
        const int before = t ? result.rows[t-1].weapon : copiedPlayers[0].defaultATK;
        out << std::setw(6) << t+1;
        label(out, 20, before != row.weapon ? weaponName(row.weapon) : "");
        // A reflected killing blow can end combat before the selected action.
        std::string action = getActionName(result.actions[t]);
        if (count == turn.position) action += "(未行動)";
        label(out, 24, action);
        label(out, 18, enemy[0]);
        label(out, 18, enemy[1]);
        out << std::setw(6) << heroDamage << std::setw(6) << damage[0] << std::setw(6) << damage[1]
            << std::setw(6) << row.hp << std::setw(6) << row.bossHp << std::setw(6) << row.mp
            << std::setw(6) << (Engine::enemy(turn.actions[0]) ? "" : "yes");
        for (int turns : {row.attackTurns, row.defenceTurns, row.mirrorTurns, row.insulateTurns, row.chargeTurns})
            out << std::setw(6) << (turns < 0 ? "" : std::to_string(turns));
        out << '\n';
    }
}

void dumpTable(std::ostream &out, const BaramosResult &result) {
    const bool split = !result.previews.empty();
    const int rows = result.publishedLength - int(split);
    dumpRows(out, result, rows);
    if (!split) {
        out << "SEARCH_STATUS complete\n";
        return;
    }
    out << 'T' << rows + 1 << " 共通手: " << getActionName(result.actions[rows])
        << " (" << weaponName(result.rows[rows].weapon) << ")\n";
    for (size_t n = 0; n < result.previews.size(); ++n) {
        const auto &row = result.previews[n];
        out << (n + 1 == result.previews.size() ? "└── " : "├── ") << '[' << n+1 << "] ";
        for (int i = 0; i < row.turn.position; ++i) {
            const int id = row.turn.actions[i];
            if (i) out << " - ";
            out << (Engine::enemy(id) ? "敵:" : "自:") << getActionName(id);
            if (const auto value = amount(row, i, startingHp(result, rows)); !value.empty()) out << '(' << value << ')';
            if (row.turn.reflected[i]) out << "反射";
        }
        out << "  HP=" << row.hp << (row.bossHp ? "" : "  勝利") << '\n';
    }
}
} // namespace

extern "C" {
EMSCRIPTEN_KEEPALIVE int wasm_prepare_input(const char *text) {
    wasmLastError.clear();
    if (text && parse(text)) return 1;
    wasmLastError = "Expected enemy IDs-hero IDs-amounts[-source IDs-]";
    return 0;
}
EMSCRIPTEN_KEEPALIVE const char *wasm_get_last_error() { return wasmLastError.c_str(); }
EMSCRIPTEN_KEEPALIVE uint64_t wasm_get_turn_processed() { return turnsProcessed; }
EMSCRIPTEN_KEEPALIVE int wasm_get_input_turns(int) { return input.heroCount; }
EMSCRIPTEN_KEEPALIVE int wasm_get_found_seeds() { return hits; }
EMSCRIPTEN_KEEPALIVE int wasm_get_found_turn() { return hits == 1 ? foundTurn : 0; }
EMSCRIPTEN_KEEPALIVE uint64_t wasm_bruteforce_range(int, uint64_t begin, uint64_t end) {
    turnsProcessed = hits = 0;
    uint64_t match = 0;
    for (auto seed = begin; seed < end; ++seed) {
        const int turn = BaramosSearch::Match(copiedPlayers, seed, input, turnsProcessed);
        if (!turn) continue;
        foundTurn = turn;
        ++hits;
        match = seed;
    }
    return hits == 1 ? match : 0;
}
EMSCRIPTEN_KEEPALIVE const char *wasm_search_dump(int, uint64_t seed, int, int) {
    const auto result = BaramosSearch::SearchRequest(copiedPlayers, seed, input.hero, input.heroCount, 1500, &input);
    std::ostringstream out;
    if (!result.replayVerified) out << "SearchRequest failed: no verified win within budget\n";
    else dumpTable(out, result);
    out << "startturn=" << input.heroCount << '\n';
    dump = out.str();
    return dump.c_str();
}
}

int main(int argc, char **argv) {
#ifdef DEBUG3
    BaramosSearch::Benchmark(copiedPlayers);
    return 0;
#endif
    if (argc != 4 || !wasm_prepare_input(argv[3])) {
        std::cerr << "barabosu lo hi 'enemy-hero-damage[-source-]'\n";
        return 2;
    }
    auto seed = wasm_bruteforce_range(0, std::stoull(argv[1], nullptr, 0), std::stoull(argv[2], nullptr, 0));
    std::cout << "hits=" << hits << " seed=" << seed << '\n';
    if (hits == 1) std::cout << wasm_search_dump(0, seed, 1, 0);
    return 0;
}
