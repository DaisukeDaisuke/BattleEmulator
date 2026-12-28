#include "Search.h"
#include "DamageSources.h"
#include <algorithm>
#include <charconv>
#include <climits>
#include <sstream>
#include <stdexcept>
#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#else
#define EMSCRIPTEN_KEEPALIVE
#endif

namespace {
using namespace metaru;
Path prefix;
std::vector<int> damages;
std::string error, output;
uint64_t turns = 0;
int found = 0;

std::vector<int> fields(std::string_view field) {
    std::string line(field);
    std::replace(line.begin(),line.end(),',',' ');
    std::istringstream stream(line);
    std::vector<int> items;
    for (std::string word; stream >> word;) {
        int v = 0;
        auto [p,ec] = std::from_chars(word.data(),word.data()+word.size(),v);
        if (ec != std::errc{} || p != word.data()+word.size() || v < 0)
            throw std::invalid_argument("expected non-negative decimal IDs and damages");
        items.push_back(v);
    }
    return items;
}

// bilyouma_new_arugo/public/vision_new.js: buildEarlyInput sends chronological
// tokens, whereas buildGroupedInput sends enemy-ally-damages- (trailing '-').
// A one-on-one turn has one command per side, not Panderm's two enemy actions.
void chronological(std::string_view text) {
    std::istringstream stream{std::string(text)};
    Input in{BE::NONE};
    bool pending = false;
    for (std::string word; stream >> word;) {
        std::string_view token(word);
        const auto digits = token.find_first_of("0123456789");
        const auto tag = token.substr(0,digits);
        int value = -1;
        if (digits != token.npos) {
            const auto end = token.data()+token.size();
            auto [ptr,ec] = std::from_chars(token.data()+digits,end,value);
            if (ec != std::errc{} || ptr != end) throw std::invalid_argument("invalid damage");
        }
        if (tag.empty()) {
            if (in.enemy >= 0) throw std::invalid_argument("expected hero action");
            in.taken = value;
            if (value > 1) in.enemy = BE::MERA;
            // 0 can mean shielded Mera as well as a missed normal attack.
            if (value == 1) in.enemy = BE::ATTACK_ENEMY;
            if (value == 0) in.enemy = -2;
            in.first = pending;
        } else {
            if (in.command != BE::NONE) throw std::invalid_argument("expected enemy action");
            if (tag == "a") in.command = BE::ATTACK_ALLY;
            else if (tag == "g") in.command = BE::DRAGON_SLASH;
            else if (tag == "m") in.command = BE::METAL_SLASH;
            else if (tag == "k") in.command = BE::HYADO;
            else if (tag == "v") in.command = BE::BAGI;
            else if (tag == "def") in.command = BE::DEFENCE;
            else if (tag == "x") in.command = BE::FLEE_ALLY;
            else if (tag == "h") in.command = value < 0 ? BE::SPECIAL_HERB : BE::HEAL;
            else if (tag == "herb") in.command = BE::HERB;
            else throw std::invalid_argument("unknown action token");
            in.dealt = value;
            in.first = !pending;
        }
        if (pending) {
            if (in.command == BE::NONE || prefix.size() >= 64) throw std::invalid_argument("invalid turn");
            prefix.push_back(in);
            in = Input{BE::NONE};
        }
        pending = !pending;
    }
    if (pending && in.command != BE::NONE && prefix.size() < 64) prefix.push_back(in);
    else if (pending || prefix.empty()) throw std::invalid_argument("expected hero action");
}

void requireInput(int index) {
    if (index != 0 || prefix.empty()) throw std::invalid_argument("prepare input first; resultIndex must be 0");
}
}

// The frontend owns the worker pool; each worker holds one prepared input.
// Returned strings remain valid until the next call that updates them.
extern "C" {
EMSCRIPTEN_KEEPALIVE int wasm_prepare_input(const char* text) {
    prefix.clear(); damages.clear(); error.clear(); output.clear(); turns = 0; found = 0;
    try {
        if (!text) throw std::invalid_argument("missing input");
        std::string_view s(text);
        if (s.starts_with("b ")) s.remove_prefix(2); // app.js passes console mode through
        if (s.find('-') == s.npos) { chronological(s); return 1; }
        std::string grouped(s);
        damage_source::Sources sources;
        if (!sources.split(grouped, 3)) throw std::invalid_argument("invalid damage sources");
        s = grouped;
        const auto a = s.find('-'), b = s.find('-',a+1);
        if (b == s.npos || s.find('-',b+1) != s.npos)
            throw std::invalid_argument("input format: enemyActions-heroActions-damages-");
        auto enemy = fields(s.substr(0,a));
        auto hero = fields(s.substr(a+1,b-a-1));
        damages = fields(s.substr(b+1));
        if (!sources.bind(damages.data(), damages.size()))
            throw std::invalid_argument("expected one source ID per damage");
        if (hero.empty() || hero.size()>64 || enemy.size()>hero.size() || damages.size()>2*hero.size())
            throw std::invalid_argument("expected 1..64 hero actions and consistent observation lengths");
        for (size_t i=0; i<hero.size(); ++i) {
            // Burudoga bit 16; accept Gerunikku bit 15 and target 1 too.
            const int packed = hero[i];
            const int raw = packed & 0x1fff;
            const int id = raw == 1001 ? BE::METAL_SLASH : raw;
            const bool off = (packed & (BE::ACTION_BARE_HANDS | (1<<15))) != 0;
            if ((packed & ~0x1bfff) || std::find(BE::commands.begin(),BE::commands.end(),id) == BE::commands.end())
                throw std::invalid_argument("unsupported hero action or target");
            Input in{static_cast<BE::Action>(id),off};
            if (!BE::State{}.selectable(in.command, off)) throw std::invalid_argument("sword required");
            if (i<enemy.size()) {
                in.enemy = enemy[i];
                if (in.enemy != BE::ATTACK_ENEMY && in.enemy != BE::MERA && in.enemy != BE::CHARMED
                    && in.enemy != BE::FLEE_ENEMY && in.enemy != BE::NONE)
                    throw std::invalid_argument("unsupported enemy action");
            }
            in.damageLog = damages;
            in.lastObserved = i+1 == hero.size();
            prefix.push_back(in);
        }
        return 1;
    } catch (const std::exception& e) { error=e.what(); prefix.clear(); return 0; }
}
EMSCRIPTEN_KEEPALIVE const char* wasm_get_last_error() { return error.c_str(); }
EMSCRIPTEN_KEEPALIVE uint64_t wasm_get_turn_processed() { return turns; }
EMSCRIPTEN_KEEPALIVE int wasm_get_found_seeds() { return found; }
// match() succeeds only on the final turn, with one hero command per observation.
EMSCRIPTEN_KEEPALIVE int wasm_get_found_turn() { return found == 1 ? static_cast<int>(prefix.size()) : 0; }
EMSCRIPTEN_KEEPALIVE int wasm_get_input_turns(int) { return static_cast<int>(prefix.size()); }
EMSCRIPTEN_KEEPALIVE uint64_t wasm_bruteforce_range(int index, uint64_t start, uint64_t end) {
    error.clear(); turns = 0; found = 0;
    try {
        requireInput(index);
        if (start == end) return 0;
        auto hits = bruteForce({{},BE::initialCamera()},start,end,prefix,1);
        turns = hits.turns;
        found = int(std::min<uint64_t>(hits.count,INT_MAX));
        return found == 1 ? hits.seeds.front() : 0;
    } catch (const std::exception& e) { error=e.what(); return 0; }
}
EMSCRIPTEN_KEEPALIVE const char* wasm_search_dump(int index, uint64_t seed, int /*numThreads*/, int /*dropbug*/) {
    error.clear(); output.clear(); turns = 0;
    try {
        requireInput(index);
        const Node initial{{},BE::initialCamera()};
        auto result = shortest(initial,seed,prefix,8,100000);
        turns = result.transitions;
        std::ostringstream os;
        os << "\nseed=0x" << std::hex << seed << std::dec << '\n';
        if (result.won) dumpTable(os,initial,seed,result,prefix);
        else if (!result.prefixMatched && !result.limited) os << "SEARCH_STATUS observation_mismatch\n";
        else os << "SEARCH_STATUS no_verified_win_within_budget\n";
        os << "startturn=" << prefix.size()-1 << '\n';
        output = os.str();
    } catch (const std::exception& e) { error=e.what(); }
    return output.c_str();
}
}
