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

struct Input {
    int enemy[2 * Engine::MaxTurns]{};
    int hero[Engine::MaxTurns]{};
    int amounts[3 * Engine::MaxTurns]{};
    int enemyCount = 0, heroCount = 0, amountCount = 0;
};
Input input;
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

bool matches(uint64_t seed) {
    // Streaming mode does not precompute a search-length sequence for every
    // seed. Most candidates are rejected before the very first camera update.
    lcg::init(seed);
    Player players[] = {copiedPlayers[0], copiedPlayers[1]};
    uint64_t cameraState = 0;
    int pos = 1, enemy = 0, hero = 0, amount = 0;
    for (int t = 0; t < Engine::MaxTurns; ++t) {
        ++turnsProcessed;
        // Enemy-first KO can end the capture with no hero announcement.
        const int command = hero < input.heroCount ? input.hero[hero] : Engine::ATTACK_ALLY;
        if (!Engine::legal(players[0], command)) return false;
        const auto turn = Engine::resolve(players, &pos, command);
        for (int i = 0; i < turn.position; ++i) {
            const int id = turn.actions[i];
            if (Engine::enemy(id)) {
                if (enemy == input.enemyCount || input.enemy[enemy++] != id) return false;
            } else if (hero == input.heroCount || (input.hero[hero++] & 0xffff) != id) return false;
            if (!Engine::damaging(id)) continue;
            if (amount == input.amountCount || !damage_source::matches(
                    input.amounts[amount++], turn.damages[i], id, Engine::enemy(id))) return false;
        }
        if (hero == input.heroCount && enemy == input.enemyCount) {
            foundTurn = t + 1;
            return amount == input.amountCount;
        }
        if (!players[0].hp || !players[1].hp) return false;
        Engine::finish(players, &pos, &cameraState, turn);
    }
    return false;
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
        if (!matches(seed)) continue;
        ++hits;
        match = seed;
    }
    return hits == 1 ? match : 0;
}
EMSCRIPTEN_KEEPALIVE const char *wasm_search_dump(int, uint64_t seed, int, int) {
    const auto result = BaramosSearch::SearchRequest(copiedPlayers, seed, input.hero, input.heroCount);
    std::ostringstream out;
    if (!result.replayVerified) out << "SearchRequest failed: no verified win within budget\n";
    else {
        out << "turn  aAct  eAct1  eAct2  ahp  ehp  amp\n";
        Player players[] = {copiedPlayers[0], copiedPlayers[1]};
        int pos = 1;
        uint64_t state = 0;
        lcg::init(seed, true);
        for (int t = 0; t < result.length; ++t) {
            auto turn = Engine::resolve(players, &pos, result.actions[t]);
            int enemy[2]{}, count = 0;
            for (int i = 0; i < turn.position; ++i)
                if (Engine::enemy(turn.actions[i])) enemy[count++] = turn.actions[i];
            out << t+1 << ' ' << result.actions[t] << ' ' << enemy[0] << ' ' << enemy[1]
                << ' ' << players[0].hp << ' ' << players[1].hp << ' ' << players[0].mp << '\n';
            Engine::finish(players, &pos, &state, turn);
        }
    }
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
