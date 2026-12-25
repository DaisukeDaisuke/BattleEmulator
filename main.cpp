#include "Search.h"
#include "lcg.h"
#include <algorithm>
#include <charconv>
#include <chrono>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <thread>

namespace {
using namespace metaru;
using namespace std::literals;
using Clock = std::chrono::steady_clock;
using Str = std::string_view;
constexpr std::array labels{"Metal Slash"sv,"Attack"sv,"Dragon Slash"sv,"Defend"sv,
    "Hoimi"sv,"Hyado"sv,"Bagi"sv,"Flee"sv,"Herb"sv,"Strong Herb"sv,"Special Herb"sv};
constexpr std::array codes{"m"sv,"a"sv,"d"sv,"b"sv,"h"sv,"i"sv,"w"sv,"f"sv,"y"sv,"j"sv,"t"sv};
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
        if (s == "m" || s == "mera" || s == "メラ") return BE::MERA;
        if (s == "f" || s == "flee" || s == "逃走") return BE::FLEE_ENEMY;
        if (s == "c" || s == "みとれ") return BE::CHARMED;
        if (s == "none") return BE::NONE;
    } else {
        for (size_t i=0; i<codes.size(); ++i) {
            auto a = BE::commands[i];
            if (s == codes[i] || s == BE::name(a) || s == labels[i] || s == std::to_string(a)) return a;
        }
        if (s == "attack") return BE::ATTACK_ALLY;
        if (s == "metal") return BE::METAL_SLASH;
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
    if (e.action == BE::MERA) return "Mera";
    if (e.action == BE::CHARMED) return "Charmed";
    if (e.action == BE::FLEE_ENEMY) return "FleeEnemy";
    if (e.action == BE::ATTACK_ENEMY) return "Attack";
    auto i = std::find(BE::commands.begin(),BE::commands.end(),e.action) - BE::commands.begin();
    return std::string(labels.at(i));
}
std::string visible(const BE::Event& e, bool self) {
    if (e.action == BE::NONE) return {};
    std::string text = self ? "自" : e.action == BE::ATTACK_ENEMY ? "攻撃" : std::string(BE::name(e.action));
    if (e.critical) text += "!";
    if (e.evaded) return text + "回避";
    if (e.guarded) return text + "盾";
    if (e.damage || e.action == BE::ATTACK_ALLY || e.action == BE::DRAGON_SLASH ||
        e.action == BE::ATTACK_ENEMY) text += std::to_string(e.damage);
    return text;
}
void printHeader(std::ostream& out) {
    out << std::left << std::setw(6) << "turn" << std::setw(8) << "equip" << std::setw(18) << "aAct"
        << std::setw(8) << "target" << std::setw(18) << "eAct1";
    for (auto field : {"aD","eD1","ahp","ehp","amp","ini","ATT","DET","Sct"}) out << std::setw(6) << field;
    out << '\n' << std::string(112,'-') << '\n';
}
void dumpRow(std::ostream& out, size_t n, const Outcome& g) {
    const auto& t = g.turn;
    const auto& s = g.after;
    auto a = t.player.action;
    bool target = a == BE::ATTACK_ALLY || a == BE::DRAGON_SLASH || a == BE::METAL_SLASH || a == BE::HYADO || a == BE::BAGI;
    auto desc = [](const BE::Event& e) {
        return label(e) + (e.critical ? "!" : "") + (e.evaded ? "(ev)" : e.guarded ? "(guard)" : "");
    };
    out << std::left << std::setw(6) << n << std::setw(8) << (s.off ? "off" : "") << std::setw(18) << desc(t.player)
        << std::setw(8) << (target ? "Metal" : "") << std::setw(18) << desc(t.enemy)
        << std::setw(6) << t.player.damage << std::setw(6) << t.enemy.damage << std::setw(6) << s.hp
        << std::setw(6) << s.enemyHp << std::setw(6) << s.mp << std::setw(6) << (t.playerFirst ? "yes" : "")
        << std::setw(6) << "" << std::setw(6) << "" << (s.charge ? std::to_string(s.charge) : "") << '\n';
}

}

// The plan may contain speculative camera choices. Never publish those as
// commands. Carry *all* invisible histories until the next visible split.
void metaru::dumpTable(std::ostream& out, const Node& initial, uint64_t seed, const Result& plan,
               std::span<const Input> fixed) {
    lcg::init(seed);
    std::vector<Node> nodes{initial};
    bool printed = false;
    for (size_t i=0; i<plan.path.size(); ++i) {
        const bool past = i < fixed.size();
        Input in = past ? fixed[i] : Input{plan.path[i].command,plan.path[i].off};
        if (!past && std::any_of(nodes.begin(),nodes.end(),[&](const Node& n) { return !n.battle.selectable(in.command,in.off); })) {
            out << "BRANCH: no verified common move.\n";
            return;
        }
        auto groups = outcomes(nodes,in);
        if (groups.empty()) throw std::logic_error("no compatible camera history");
        if (groups.size() > 1 && !past) {
            out << 'T' << i+1 << " 共通手: " << BE::name(in.command) << (in.off ? " off\n" : "\n");
            for (size_t j=0; j<groups.size(); ++j) {
                const auto& g = groups[j];
                const auto& t = g.turn;
                auto first = visible(t.player,true), second = visible(t.enemy,false);
                if (!t.playerFirst) std::swap(first,second);
                out << (j+1 == groups.size() ? "└── " : "├── ") << '[' << j+1 << "] " << first;
                if (!second.empty()) out << " → " << second;
                out << '\n';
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
void usage() {
    std::cout << R"(metaru --search SEED [確定手 ...] [--depth N] [--budget N] [--stats]
       --replay SEED 手 ... | --trace SEED 手 ... | --branches SEED 手 ...
       --brute START END 観測 ... [--threads N]
       --time H M S 観測 ... | --benchmark START COUNT
手: m メタル斬り / a こうげき / d ドラゴン斬り / b ぼうぎょ / f にげる
    h ホイミ / i ヒャド / w バギ / y やくそう / j 上やくそう / t 特やくそう
    素手は a/off, b/off 等。剣技では使用不可。
観測: 手[:敵[:被ダメ[:与ダメまたは回復量[:主人公先行0/1]]]]  * は不問
敵: a こうげき / m メラ / f 逃走 / c みとれ / none 未行動
例: metaru --brute 0x29ada00 0x29adc00 m:m:8:2 m:a:0:2
    metaru --search 0x029adb04 m:m:8:2
共通: --enemy-hp 3|4 --position N (消費済みC数)
にげる: 失敗して戦闘が続く場合のみ。自分の行動とカメラの消費をスキップ。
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
    Node initial{{},BE::initialCamera()};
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
        else if (s == "--position") initial.battle.position = int(number(next(),4096))+1;
        else if (s == "--enemy-hp") {
            int hp = int(number(next(),4));
            if (hp<3) throw std::invalid_argument("enemy HP must be 3 or 4");
            initial.battle.maxEnemyHp = initial.battle.enemyHp = hp;
        } else inputs.push_back(parse(s));
    }
    if (inputs.size()>64 || initial.battle.position + 48*(inputs.size()+depth)>6800)
        throw std::invalid_argument("sequence too long");
    if (mode == "--replay" || mode == "--trace") {
        replay(initial,seed,inputs,true,mode == "--trace");
        return 0;
    }
    if (mode == "--branches") {
        auto paths = branches(initial,seed,inputs);
        std::cout << "histories=" << paths.size() << '\n';
        for (const auto& path : paths) replay(initial,seed,path,true,false);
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
    std::cerr << "metaru: " << e.what() << '\n';
    return 1;
}
#endif
