#include "Search.h"
#include "lcg.h"
#include <algorithm>
#include <charconv>
#include <chrono>
#include <iomanip>
#include <iostream>
#include <random>
#include <sstream>
#include <stdexcept>
#include <thread>

namespace {
using namespace gaikotu;
using namespace std::literals;
using Clock = std::chrono::steady_clock;
using Str = std::string_view;
constexpr std::array labels{"Attack"sv,"Dragon Slash"sv,"Hoimi"sv,"Herb"sv,"Defend"sv,"Flee"sv};
constexpr std::array codes{"a"sv,"d"sv,"h"sv,"y"sv,"b"sv,"f"sv};
static_assert(labels.size() == BE::commands.size() && codes.size() == labels.size());

uint64_t number(Str s, uint64_t limit = UINT64_MAX) {
    int base = 10;
    if (s.starts_with("0x") || s.starts_with("0X")) { base = 16; s.remove_prefix(2); }
    uint64_t v = 0;
    auto [end,ec] = std::from_chars(s.data(), s.data()+s.size(), v, base);
    if (ec != std::errc{} || end != s.data()+s.size() || v > limit) throw std::invalid_argument("invalid number: " + std::string(s));
    return v;
}
BE::Action action(Str s, bool enemy = false) {
    if (enemy) {
        if (s == "a" || s == "attack" || s == "こうげき") return BE::ATTACK_ENEMY;
        if (s == "k" || s == "181" || s == "かぶと割り") return BE::HELM_SPLITTER;
        if (s == "1") return BE::ATTACK_ENEMY;
        if (s == "none" || s == "0") return BE::NONE;
    } else {
        for (size_t i=0; i<codes.size(); ++i) {
            auto a = BE::commands[i];
            if (s == codes[i] || s == BE::name(a) || s == labels[i] || s == std::to_string(a)) return a;
        }
        if (s == "attack") return BE::ATTACK_ALLY;
        if (s == "dragon") return BE::DRAGON_SLASH;
        if (s == "defend") return BE::DEFENCE;
        if (s == "flee") return BE::FLEE_ALLY;
    }
    throw std::invalid_argument("invalid action: " + std::string(s));
}
Input parse(Str token) {
    auto part = [&]() {
        auto pos = token.find(':');
        auto value = token.substr(0,pos);
        token.remove_prefix(pos == Str::npos ? token.size() : pos+1);
        return value;
    };
    Str cmd = part();
    auto pin = cmd.find('@');
    auto code = cmd.substr(0,pin);
    bool off = code.ends_with("/off");
    if (off) code.remove_suffix(4);
    if (!code.empty() && code.front()>='0' && code.front()<='9') {
        int packed = int(number(code,0x1ffff));
        if (packed & (1<<14)) throw std::invalid_argument("unsupported target");
        off |= (packed & (BE::ACTION_BARE_HANDS | (1<<15))) != 0;
        for (size_t i=0; i<codes.size(); ++i) if ((packed & 0x1fff)==BE::commands[i]) code=codes[i];
    }
    Input in{action(code),off};
    if (!BE::State{}.selectable(in.command,off)) throw std::invalid_argument("sword required");
    if (pin != Str::npos) in.choice = int(number(cmd.substr(pin+1),3));
    auto enemy = part();
    if (!enemy.empty() && enemy != "*") in.enemy = action(enemy,true);
    for (auto ptr : {&in.taken, &in.dealt, &in.first}) {
        Str s = part();
        if (!s.empty() && s != "*") *ptr = int(number(s, ptr == &in.first ? 1 : 999));
    }
    if (!token.empty()) throw std::invalid_argument("extra observation fields");
    return in;
}
std::string label(const BE::Event& e) {
    if (e.action == BE::NONE) return "-";
    if (e.action == BE::HELM_SPLITTER) return "Helm Splitter";
    if (e.action == BE::ATTACK_ENEMY) return "Attack";
    auto i = std::find(BE::commands.begin(),BE::commands.end(),e.action) - BE::commands.begin();
    return std::string(labels.at(i));
}
void printHeader(std::ostream& out) {
    out << std::left << std::setw(6) << "turn" << std::setw(8) << "equip" << std::setw(18) << "aAct"
        << std::setw(8) << "target" << std::setw(18) << "eAct1";
    for (auto field : {"aD","eD1","ahp","ehp","amp","ini","DEF","rage"}) out << std::setw(7) << field;
    out << '\n' << std::string(112,'-') << '\n';
}
void dumpRow(std::ostream& out, size_t n, const Outcome& g) {
    const auto& t = g.turn;
    const auto& s = g.after;
    auto a = t.player.action;
    bool target = a == BE::ATTACK_ALLY || a == BE::DRAGON_SLASH;
    int low = s.lowHp(), high = s.enemyHp;
    for (const auto& node : g.histories) {
        low = std::min(low,node.battle.lowHp());
        high = std::max(high,node.battle.enemyHp);
    }
    const auto range = std::to_string(low) + (low == high ? "" : "~" + std::to_string(high));
    auto desc = [](const BE::Event& e) {
        return label(e) + (e.critical ? "!" : "") + (e.evaded ? "(ev)" : "");
    };
    out << std::left << std::setw(6) << n << std::setw(8) << (s.off ? "off" : "") << std::setw(18) << desc(t.player)
        << std::setw(8) << (target ? "Skel" : "") << std::setw(18) << desc(t.enemy)
        << std::setw(7) << t.player.damage << std::setw(7) << t.enemy.damage << std::setw(7) << s.hp
        << std::setw(7) << range << std::setw(7) << s.mp << std::setw(7) << (t.playerFirst ? "yes" : "")
        << std::setw(7) << s.defence() << s.rage << '\n';
}

}

// The plan may contain speculative camera choices. Never publish those as
// commands. Carry *all* invisible histories until the next visible split.
void gaikotu::dumpTable(std::ostream& out, const Node& initial, uint64_t seed, const Result& plan,
               std::span<const Input> fixed) {
    lcg::init(seed);
    std::vector<Node> nodes{initial};
    bool printed = false;
    for (size_t i=0; i<plan.path.size(); ++i) {
        const bool past = i < fixed.size();
        Input in = past ? fixed[i] : Input{plan.path[i].command,plan.path[i].off};
        if (!past) std::erase_if(nodes,[](const Node& n){return n.battle.won();});
        if (!past && std::any_of(nodes.begin(),nodes.end(),[&](const Node& n) { return !n.battle.selectable(in.command,in.off); })) {
            out << "BRANCH: no verified common move.\n";
            return;
        }
        auto groups = outcomes(nodes,in);
        if (groups.empty()) throw std::logic_error("no compatible camera history");
        if (groups.size() > 1 && !past) {
            out << 'T' << i+1 << " 共通手: " << label({in.command}) << (in.off ? " (sude)\n" : " (on)\n");
            std::vector<std::string> rows;
            for (const auto& g : groups) {
                std::ostringstream row;
                const auto& t = g.turn;
                for (bool enemy : {!t.playerFirst,t.playerFirst}) {
                    const auto& event = enemy ? t.enemy : t.player;
                    if (event.action == BE::NONE) continue;
                    if (row.tellp() > 0) row << " - ";
                    if (!enemy) row << "自:";
                    row << label(event);
                    if (event.damage) row << '(' << event.damage << ')';
                }
                row << "  HP=" << g.after.hp;
                if (g.after.won()) row << " 撃破";
                auto text = row.str();
                if (std::find(rows.begin(),rows.end(),text) == rows.end()) rows.push_back(std::move(text));
            }
            for (size_t j=0; j<rows.size(); ++j) {
                out << (j+1 == rows.size() ? "└── " : "├── ") << '[' << j+1 << "] " << rows[j] << '\n';
            }
            return;
        }
        if (!past) {
            if (!printed) printHeader(out);
            printed = true;
            dumpRow(out,i+1,groups.front());
        }
        nodes = std::move(groups.front().histories);
        for (size_t j=1; j<groups.size(); ++j) {
            auto& extra = groups[j].histories;
            nodes.insert(nodes.end(),extra.begin(),extra.end());
        }
    }
    if (std::all_of(nodes.begin(),nodes.end(),[](const Node& n){return n.battle.won();}))
        out << "SEARCH_STATUS complete\n";
    else out << "STOP: unresolved history\n";
}

#ifndef __EMSCRIPTEN__
namespace {
Path debugPrefix(BE::State resources, uint64_t seed) {
    // Reproducible benchmark input; never draw from the battle C sequence.
    std::mt19937_64 rng(seed);
    const int length = std::uniform_int_distribution<int>(1,2)(rng);
    Path prefix;
    while (int(prefix.size()) < length) {
        Path choices;
        for (auto command : BE::commands) for (bool off : {false,true}) {
            if (command != BE::FLEE_ALLY && resources.selectable(command,off)) choices.push_back({command,off});
        }
        auto move = choices[std::uniform_int_distribution<size_t>(0,choices.size()-1)(rng)];
        prefix.push_back(move);
        if (move.command == BE::HEAL) resources.mp -= 2;
        if (move.command == BE::HERB) --resources.herbs;
    }
    return prefix;
}

void usage() {
    std::cout << R"(gaikotu --search SEED [確定手 ...] [--depth N] [--budget N] [--stats]
        --replay SEED 手 ... | --trace SEED 手 ...
        --brute START END 観測 ... [--threads N]
        --time H M S 観測 ... | --benchmark START COUNT
手: a こうげき / d ドラゴン斬り / b ぼうぎょ / h ホイミ / y やくそう / f 逃走失敗
    素手は a/off, b/off 等。剣技では使用不可。
観測: 手[:敵[:被ダメ[:与ダメまたは回復量[:主人公先行0/1]]]]  * は不問
敵: a こうげき / k かぶと割り / none 未行動
共通: --level 6|7 --hp N --mp N --herbs N --enemy-hp 34..42 --preemptive --cap --position N
敵HP省略時は全候補を保持。--preemptive は初回だけ主人公単独行動。
)";
}
}

int main(int argc, char** argv) try {
    if (argc < 2 || Str(argv[1]) == "--help") { usage(); return 0; }
    int idx = 1;
    auto next = [&]() -> Str { if (idx>=argc) throw std::invalid_argument("missing argument"); return argv[idx++]; };
    const Str mode = next();
    const bool scan = mode == "--brute" || mode == "--time";
    uint64_t seed = number(next()), end = 0;
    if (mode == "--time") {
        if (seed > 23) throw std::invalid_argument("invalid hours");
        const auto minutes = number(next(),59), seconds = number(next(),59);
        const double t = double(seed*3600+minutes*60+seconds)-15;
        seed = uint64_t(std::max(0.,t-5)/0.12515) << 16;
        end = uint64_t(std::max(0.,t+5)/0.125155) << 16;
    } else if (scan) end = number(next());
    if (mode == "--benchmark") end = number(next(),1000000);
    BE::Setup setup;
    int position = 1;
    int depth = 8, threads = std::clamp(int(std::thread::hardware_concurrency()),1,8);
    uint64_t budget = 100000;
    bool stats = false;
    Path inputs;
    while (idx < argc) {
        auto s = next();
        if (s == "--depth") depth = int(number(next(),32));
        else if (s == "--budget") budget = number(next());
        else if (s == "--threads") threads = int(number(next(),64));
        else if (s == "--stats") stats = true;
        else if (s == "--position") position = int(number(next(),4096))+1;
        else if (s == "--level" || s == "--lv") setup.level = int(number(next(),7));
        else if (s == "--hp") setup.hp = int(number(next(),51));
        else if (s == "--mp") setup.mp = int(number(next(),17));
        else if (s == "--herbs") setup.herbs = int(number(next(),8));
        else if (s == "--enemy-hp") setup.enemyHp = int(number(next(),BE::maxHP));
        else if (s == "--preemptive") setup.preemptive = true;
        else if (s == "--cap") setup.leatherCap = true;
        else inputs.push_back(parse(s));
    }
    Node initial{setup.state(),BE::initialCamera()};
    initial.battle.position = position;
    if (mode == "--debug3" && inputs.empty()) inputs = debugPrefix(initial.battle,seed);
    if (inputs.size()>64 || initial.battle.position + 48*(inputs.size()+depth)>6800)
        throw std::invalid_argument("sequence too long");
    if (mode == "--replay" || mode == "--trace" || mode == "--branches") {
        replay(initial,seed,inputs,mode == "--trace");
        return 0;
    }
    if (mode == "--benchmark") {
        if (!end || seed>UINT64_MAX-(end-1)) throw std::invalid_argument("invalid benchmark range");
        const auto start = Clock::now();
        uint64_t won=0,limited=0,turns=0,work=0;
        std::vector<double> latency;
        latency.reserve(end);
        for (uint64_t i=0; i<end; ++i) {
            auto t0 = Clock::now();
            auto result = shortest(initial,seed+i,inputs,depth,budget);
            if (result.won) {
                std::ostringstream table;
                dumpTable(table,initial,seed+i,result,inputs);
            }
            latency.push_back(std::chrono::duration<double,std::micro>(Clock::now()-t0).count());
            won += result.won;
            limited += result.limited;
            work += result.transitions;
            if (result.won) turns += result.path.size();
        }
        const double ms = std::chrono::duration<double,std::milli>(Clock::now()-start).count();
        const auto slow = std::max_element(latency.begin(),latency.end()) - latency.begin();
        std::sort(latency.begin(),latency.end());
        std::cout << "latency_us p50=" << latency[end/2] << " p95=" << latency[end*95/100]
                  << " p99=" << latency[end*99/100] << " max=" << latency.back()
                  << " slowSeed=0x" << std::hex << seed+slow << std::dec << '\n';
        std::cout << "seeds=" << end << " wins=" << won << " limited=" << limited << " transitions=" << work
                  << " meanTurns=" << (won ? double(turns)/won : 0.) << " ms=" << ms << " us/seed=" << ms*1000/end << '\n';
        return 0;
    }
    if (scan) {
        const auto start = Clock::now();
        const auto found = bruteForce(initial,seed,end,inputs,threads);
        std::cout << "found=" << found.count << " ms=" << std::chrono::duration<double,std::milli>(Clock::now()-start).count() << '\n';
        for (auto candidate : found.seeds) std::cout << "0x" << std::hex << candidate << std::dec << '\n';
        if (found.count != 1) return 0;
        seed = found.seeds.front();
    } else if (mode != "--search" && mode != "--debug3") throw std::invalid_argument("unknown mode; use --help");
    const auto start = Clock::now();
    auto result = shortest(initial,seed,inputs,depth,budget);
    const double ms = std::chrono::duration<double,std::milli>(Clock::now()-start).count();
    std::cout << "seed=0x" << std::hex << seed << std::dec << '\n';
    if (result.won) dumpTable(std::cout,initial,seed,result,inputs);
    else if (result.limited) std::cout << "SEARCH_STATUS limited\n";
    else if (!result.prefixMatched) std::cout << "SEARCH_STATUS observation_mismatch\n";
    else std::cout << "SEARCH_STATUS no_win_within_depth\n";
    if (stats) std::cerr << "transitions=" << result.transitions << " cameraReplays=" << result.cameraReplays
                         << " forks=" << result.forks << " ms=" << ms << '\n';
    return 0;
} catch (const std::exception& e) {
    std::cerr << "gaikotu: " << e.what() << '\n';
    return 1;
}
#endif
