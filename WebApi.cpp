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
using namespace gaikotu;
Path prefix;
std::vector<int> damages;
BE::State initialState;
std::string error, output;
uint64_t turns = 0;
int found = 0;

int decimal(std::string_view s) {
    int v = 0;
    const auto end = s.data()+s.size();
    auto [p,ec] = std::from_chars(s.data(),end,v);
    if (ec != std::errc{} || p != end || v < 0) throw std::invalid_argument("expected a non-negative integer");
    return v;
}
std::vector<int> fields(std::string_view s, const damage_source::Sources* sources = nullptr) {
    std::string line(s);
    std::replace(line.begin(),line.end(),',',' ');
    std::istringstream stream(line);
    std::vector<int> items;
    for (std::string word; stream >> word;) {
        const auto index = items.size();
        const int id = sources && index < size_t(sources->count) ? sources->ids[index] : 0;
        if (id == BE::HEAL || id == BE::HERB) {
            const int amount = word == "?" ? Input::unknownRecovery : decimal(word);
            if (word != "?" && amount > BE::lv7.hp) throw std::invalid_argument("invalid displayed recovery");
            items.push_back(amount);
        } else items.push_back(decimal(word));
    }
    return items;
}

BE::Setup options(std::string_view& s) {
    BE::Setup setup;
#ifdef GAIKOTU_CAP
    setup.leatherCap = true;
#endif
    while (!s.empty()) {
        auto word = s.substr(0,s.find_first_of(" \t\r\n"));
        if (word == "pre") setup.preemptive = true;
        else if (word == "cap") setup.leatherCap = true;
        else if (word.starts_with("hp=")) setup.hp = decimal(word.substr(3));
        else if (word.starts_with("mp=")) setup.mp = decimal(word.substr(3));
        else if (word.starts_with("herbs=")) setup.herbs = decimal(word.substr(6));
        else if (word.starts_with("ehp=")) setup.enemyHp = decimal(word.substr(4));
        else if (!word.empty() && word != "b") break;
        s.remove_prefix(std::min(s.size(),word.size()+1));
    }
    return setup;
}

// Enemy IDs are 1 or 181. A zero at the front reserves the enemy slot
// for an opening turn on which only the player can act.
void grouped(std::string text, BE::Setup& setup) {
    damage_source::Sources sources;
    if (!sources.split(text,3)) throw std::invalid_argument("invalid damage sources");
    std::string_view s(text);
    const auto a = s.find('-'), b = s.find('-',a+1);
    if (b == s.npos || s.find('-',b+1) != s.npos)
        throw std::invalid_argument("input format: enemyActions-heroActions-damages[-sources]");
    auto enemies = fields(s.substr(0,a));
    auto hero = fields(s.substr(a+1,b-a-1));
    damages = fields(s.substr(b+1),&sources);
    const bool logRecovery = std::any_of(sources.ids,sources.ids+sources.count,
        [](int id){ return id == BE::HEAL || id == BE::HERB; });
    if (!enemies.empty() && enemies.front()==0) setup.preemptive = true;
    else if (setup.preemptive) enemies.insert(enemies.begin(),0);
    const bool pending = enemies.size()==hero.size()+1;
    if (pending) hero.push_back(0);
    if (hero.empty() || hero.size()>64 || enemies.size()>hero.size() || damages.size()>2*hero.size()-pending)
        throw std::invalid_argument("expected 1..64 turns and consistent observation lengths");
    if (std::any_of(damages.begin(),damages.end(),[](int n){return n>65535;}) ||
        !sources.bind(damages.data(),int(damages.size()))) throw std::invalid_argument("invalid damage or source count");
    for (size_t i=0; i<hero.size(); ++i) {
        const int packed = hero[i], id = packed & 0x1fff;
        const bool off = (packed & (BE::ACTION_BARE_HANDS | (1<<15))) != 0;
        Input in{static_cast<BE::Action>(id),off};
        const bool waiting = pending && i+1 == hero.size();
        if (waiting) {
            if (enemies[i]==BE::NONE) throw std::invalid_argument("empty observation");
            in.command = BE::NONE;
        } else if (packed == 0 && i+1 == hero.size()) {
            // Killed before executing a command. Do not count it as a hit.
            in.command = BE::ATTACK_ALLY;
            in.unplayed = true;
        }
        if ((packed & ~0x1bfff) || (!waiting && !BE::State{}.selectable(in.command,off)))
            throw std::invalid_argument("unsupported hero action, target or equipment");
        if (i < enemies.size()) {
            in.enemy = enemies[i];
            if (in.enemy != BE::ATTACK_ENEMY && in.enemy != BE::HELM_SPLITTER && in.enemy != BE::NONE)
                throw std::invalid_argument("unsupported enemy action");
        }
        in.damageLog = damages;
        in.logRecovery = logRecovery;
        in.lastObserved = i+1 == hero.size();
        prefix.push_back(in);
    }
}

void chronological(std::string_view s, const BE::Setup& setup) {
    // buildEarlyInput appends sources for hits only. hN / herbN carry their own amounts.
    damage_source::Sources sources;
    const auto sep = s.find('-');
    if (sep != s.npos && !sources.parse(s.substr(sep+1))) throw std::invalid_argument("invalid damage sources");
    int source = 0;
    std::istringstream stream{std::string(s.substr(0,sep))};
    Input in{BE::NONE};
    bool single = setup.preemptive;
    for (std::string word; stream >> word;) {
        if (prefix.size() >= 64) throw std::invalid_argument("too many turns");
        std::string_view token(word);
        const auto digits = token.find_first_of("0123456789");
        const auto tag = token.substr(0,digits);
        int value = digits == token.npos ? -1 : decimal(token.substr(digits));
        if (tag.empty() || tag == "k") {
            if (single || in.enemy >= 0) throw std::invalid_argument("expected hero action");
            in.enemy = tag.empty() ? BE::ATTACK_ENEMY : BE::HELM_SPLITTER;
            in.taken = value;
            in.first = in.command != BE::NONE;
        } else {
            if (in.command != BE::NONE) throw std::invalid_argument("expected enemy action");
            if (tag == "a") in.command = BE::ATTACK_ALLY;
            else if (tag == "g" || tag == "d") in.command = BE::DRAGON_SLASH;
            else if (tag == "def") in.command = BE::DEFENCE;
            else if (tag == "x") in.command = BE::FLEE_ALLY;
            else if (tag == "h") in.command = BE::HEAL;
            else if (tag == "herb" || tag == "y") in.command = BE::HERB;
            else throw std::invalid_argument("unknown action token");
            if (in.command == BE::HEAL || in.command == BE::HERB) in.recovery = value;
            else in.dealt = value;
            in.first = in.enemy < 0;
        }
        const bool enemy = tag.empty() || tag == "k";
        if (sources.count && (enemy || in.command == BE::ATTACK_ALLY || in.command == BE::DRAGON_SLASH)) {
            const int id = enemy ? in.enemy : in.command;
            if (source >= sources.count || !damage_source::matches(sources.ids[source++] << 16,0,id,enemy))
                throw std::invalid_argument("damage source mismatch");
        }
        if (in.command != BE::NONE && (single || in.enemy >= 0)) {
            prefix.push_back(in);
            single = false;
            in = Input{BE::NONE};
        }
    }
    if (source != sources.count) throw std::invalid_argument("extra damage sources");
    if (in.command != BE::NONE || in.enemy >= 0) prefix.push_back(in);
    if (prefix.empty()) throw std::invalid_argument("expected action");
}
void requireInput(int index) {
    if (index != 0 || prefix.empty()) throw std::invalid_argument("prepare input first; resultIndex must be 0");
}
}

extern "C" {
EMSCRIPTEN_KEEPALIVE int wasm_prepare_input(const char* text) {
    prefix.clear(); damages.clear(); error.clear(); output.clear(); turns = 0; found = 0;
    try {
        if (!text) throw std::invalid_argument("missing input");
        std::string_view s(text);
        auto setup = options(s);
        const auto sep = s.find('-');
        if (sep == s.npos || s.substr(0,sep).find_first_not_of("0123456789, \t\r\n") != s.npos)
            chronological(s,setup);
        else grouped(std::string(s),setup);
        initialState = setup.state();
        return 1;
    } catch (const std::exception& e) { error=e.what(); prefix.clear(); return 0; }
}
EMSCRIPTEN_KEEPALIVE const char* wasm_get_last_error() { return error.c_str(); }
EMSCRIPTEN_KEEPALIVE uint64_t wasm_get_turn_processed() { return turns; }
EMSCRIPTEN_KEEPALIVE int wasm_get_found_seeds() { return found; }
EMSCRIPTEN_KEEPALIVE int wasm_get_found_turn() { return found == 1 ? int(prefix.size()) : 0; }
EMSCRIPTEN_KEEPALIVE int wasm_get_input_turns(int index) {
    if (index != 0 || prefix.empty()) return 0;
    return int(prefix.size()) - (prefix.back().command == BE::NONE);
}
EMSCRIPTEN_KEEPALIVE uint64_t wasm_bruteforce_range(int index, uint64_t start, uint64_t end) {
    error.clear(); turns = 0; found = 0;
    try {
        requireInput(index);
        if (start == end) return 0;
        auto hits = bruteForce({initialState,BE::initialCamera()},start,end,prefix,1);
        turns = hits.turns;
        found = int(std::min<uint64_t>(hits.count,INT_MAX));
        return found == 1 ? hits.seeds.front() : 0;
    } catch (const std::exception& e) { error=e.what(); return 0; }
}
EMSCRIPTEN_KEEPALIVE const char* wasm_search_dump(int index, uint64_t seed, int, int) {
    error.clear(); output.clear(); turns = 0;
    try {
        requireInput(index);
        if (prefix.back().command == BE::NONE) throw std::invalid_argument("waiting for hero action");
        const Node initial{initialState,BE::initialCamera()};
        auto result = SearchRequest{initial,seed,prefix}.run();
        turns = result.transitions;
        std::ostringstream os;
        os << "\nseed=0x" << std::hex << seed << std::dec << '\n';
        if (result.won) dumpTable(os,initial,seed,result,prefix);
        else if (!result.prefixMatched) os << "SEARCH_STATUS observation_mismatch\n";
        else os << "SEARCH_STATUS no_verified_win_within_budget\n";
        os << "startturn=" << prefix.size()-1 << '\n';
        output = os.str();
    } catch (const std::exception& e) { error=e.what(); }
    return output.c_str();
}
}
