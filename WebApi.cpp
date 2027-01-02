#include "WebApi.h"
#include "HagureSearch.h"
#include "BattleEmulator.h"
#include "lcg.h"
#include <algorithm>
#include <charconv>
#include <climits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using B=BattleEmulator;
struct Observation {
    int player,enemy;
};
struct Input {
    B::State initial;
    std::vector<Observation> turns;
    std::vector<int> damage,source;
    int commands=0;
};
Input input;
std::string error,output;
uint64_t processed=0;
int found=0;

void require(bool condition,const char* message) {
    if(!condition) throw std::invalid_argument(message);
}
int number(std::string_view token) {
    int v=0;
    const auto end=token.data()+token.size();
    auto [ptr,ec]=std::from_chars(token.data(),end,v);
    require(ec==std::errc{} && ptr==end && v>=0,"非負の整数を指定してください");
    return v;
}
std::vector<int> column(std::string_view text) {
    std::istringstream stream{std::string(text)};
    std::vector<int> values;
    for(std::string word;stream>>word;) values.push_back(number(word));
    return values;
}
Input parse(std::string_view text) {
    Input in;
    if(text.starts_with("b ")) text.remove_prefix(2);
    std::vector<std::string_view> parts;
    while(true) {
        auto end=text.find('-');
        parts.push_back(text.substr(0,end));
        if(end==text.npos || end+1==text.size()) break;
        text.remove_prefix(end+1);
    }
    require(parts.size()>=2 && parts.size()<=4,"hp=147 mp=91 lv=25 [pre] 敵列-味方列-ダメージ列-発生元列-");
    std::vector<int> enemy;
    std::istringstream stream{std::string(parts[0])};
    int hp=-1,mp=-1,lv=-1;
    for(std::string word;stream>>word;) {
        auto field=[&](int& dest) {
            require(dest==-1,"初期値の重複"); dest=number(std::string_view(word).substr(3));
        };
        if(word.starts_with("hp=")) field(hp);
        else if(word.starts_with("mp=")) field(mp);
        else if(word.starts_with("lv=")) field(lv);
        else if(word=="pre") in.initial.preemptive=true;
        else enemy.push_back(number(word));
    }
    require(hp>0 && mp>=0 && lv>=0,"開戦時の hp=… mp=… lv=… が必要です");
    const auto stats=B::stats(lv);
    require(hp<=stats.hp && mp<=stats.mp,"レベルに対してHPまたはMPが上限を超えています");
    in.initial.level=lv; in.initial.hp=hp; in.initial.mp=mp;
    if(in.initial.preemptive && (enemy.empty() || enemy[0]!=0)) enemy.insert(enemy.begin(),0);
    auto player=column(parts[1]);
    if(parts.size()>2) in.damage=column(parts[2]);
    if(parts.size()>3) in.source=column(parts[3]);
    require(in.source.empty() || in.source.size()==in.damage.size(),"発生元とダメージの件数が異なります");
    for(auto& id:in.source) {
        if(id==1034) id=B::MULTITHRUST;
        require(id==1 || id==201 || id==25 || id==34 || id==44 || id==45 || id==69 || id==70 || id==1070,"不明なダメージ発生元");
    }
    const auto n=std::max(player.size(),enemy.size());
    require(n && n<=64 && player.size()+1>=n && enemy.size()+1>=n && in.damage.size()<=n*2,"行動数が不正です（1～64ターン）");
    for(size_t i=0;i<n;i++) {
        int a=i<player.size()?player[i]:0;
        int e=i<enemy.size()?enemy[i]:0;
        require(e==0 || e==B::ATTACK_ENEMY || e==B::IO || e==B::FLEE_ENEMY || e==B::INACTIVE_ENEMY,"不明な敵行動です");
        require(a || e,"両者未行動のターンです");
        require(i+1==n || (a && e!=B::FLEE_ENEMY && (e || (!i && in.initial.preemptive))),"途中の行動が不足しています");
        if(a) {
            require(in.initial.selectable(a),"未習得・MP不足・装備不一致または未対応の行動です");
            ++in.commands;
        }
        // A missing final entry is a partial observation, unlike explicit 0.
        in.turns.push_back({a,i<enemy.size()?e:-1});
    }
    return in;
}

bool damageMatches(const B::Event& e,size_t& k) {
    switch(e.action) {
        case B::ATTACK_ENEMY: case B::IO: case B::ATTACK_ALLY: case B::THUNDER_THRUST:
        case B::MERCURIAL_THRUST: case B::MULTITHRUST: case B::BEAST_THRUST: case B::VITAL_POINT_THRUST:
            if(k==input.damage.size()) return true; // optional trailing observations
            if(input.damage[k]!=e.damage || (!input.source.empty() && input.source[k]!=(e.instantDeath?1070:e.action))) return false;
            ++k;
    }
    return true;
}

// Allocate once per worker call, not per candidate. The combat-only prefix
// rejects mismatches before copying any of the camera's route state.
struct Matcher {
    std::vector<B::CameraState> views;
    std::vector<B::Turn> replay;
    Matcher():views(input.turns.size()),replay(input.turns.size()) { views[0]=B::initialCamera(); }
    bool match(B::State s,size_t i,size_t k) {
        const auto [player,enemy]=input.turns[i];
        // No player command in a final enemy-only observation. Simulate up
        // to the enemy with ordinary priority; never compare a fictitious hit.
        const int cmd=player?player:int(B::ATTACK_ALLY);
        if(!s.selectable(cmd)) return false;
        ++processed;
        auto t=B::prepare(s,cmd);
        if(!player) {
            if(t.playerFirst || t.enemy.action!=enemy) return false;
            t.player={};
        } else {
            if(t.player.action!=(player&~B::bareMask)) return false;
            if(enemy<0 && t.playerFirst) t.enemy={};
            else if(t.enemy.action!=enemy) return false;
        }
        if(!damageMatches(t.playerFirst?t.player:t.enemy,k) || !damageMatches(t.playerFirst?t.enemy:t.player,k)) return false;
        replay[i]=t;
        if(i+1==input.turns.size()) return k==input.damage.size();
        if(s.finished()) return false;
        // Unknown row+4 only branches if the runtime actually requests it.
        // Each path owns its C position, selector flags and roster state.
        unsigned covered=0;
        for(int choice=-1;choice<4;choice++) {
            if(choice>=0 && (covered & (1u<<choice))) continue;
            auto next=s;
            views[i+1]=views[i];
            if(!B::present(next,views[i+1],t,choice)) continue;
            covered|=camera::EquivalentBranchChoices();
            if(match(next,i+1,k)) return true;
            if(choice==-1) break;
        }
        return false;
    }
    bool run(uint64_t seed) {
        lcg::init(seed);
        return match(input.initial,0,0);
    }
};
void reset() { processed=0; found=0; error.clear(); }
void checkIndex(int index) { require(index==0 && !input.turns.empty(),"先に観測履歴を入力してください"); }
}

std::optional<hagure::BattleResult> hagure::searchPrepared(int index,uint64_t seed,Clock::time_point deadline,
    std::ostream& os,std::span<const int> executed) {
    checkIndex(index);
    camera::ScopedRow4Search scope;
    Matcher m;
    require(m.run(seed),"観測履歴と一致しません");
    std::vector<int> prefix;
    for(auto t:input.turns) if(t.player) prefix.push_back(t.player);
    // The native menu knows the equipped weapon, which text OCR may omit.
    // Never use menu inputs to repair the scan or substitute an action.
    if(!executed.empty()) {
        if(executed.size()!=prefix.size()) return std::nullopt;
        for(size_t i=0;i<prefix.size();++i) {
            if((executed[i]&~B::bareMask)!=(prefix[i]&~B::bareMask)) return std::nullopt;
            prefix[i]=executed[i];
        }
    }
    auto result=SearchRequest(seed,input.initial,prefix,m.replay,deadline);
    if(result && result->steps.size()>prefix.size()) {
        os<<"\nseed=0x"<<std::hex<<seed<<std::dec<<'\n';
        dumpTable(os,*result,prefix.size());
        os<<"SEARCH_STATUS complete\nstartturn="<<int(prefix.size())-1<<'\n';
    } else {
        auto& s=input.initial;
        os<<"seed=0x"<<std::hex<<seed<<std::dec<<" lv="<<s.level<<" hp="<<s.hp<<" mp="<<s.mp<<"\n照合済み履歴（戦術探索なし）\n";
        int i=0;
        for(auto& t:m.replay) os<<++i<<"T "<<(t.playerFirst?"先攻":"後攻")<<" 味方="<<t.player.action<<" 与="<<t.player.damage<<" 敵="<<t.enemy.action<<" 被="<<t.enemy.damage<<'\n';
    }
    return result;
}

extern "C" {
int wasm_prepare_input(const char* text) {
    reset(); input={}; output.clear();
    try { require(text,"入力がありません"); input=parse(text); return 1; }
    catch(const std::exception& e) { error=e.what(); return 0; }
}
const char* wasm_get_last_error() { return error.c_str(); }
uint64_t wasm_get_turn_processed() { return processed; }
int wasm_get_found_seeds() { return found; }
int wasm_get_found_turn() { return found==1?int(input.turns.size()):0; }
int wasm_get_input_turns(int index) { return index==0?input.commands:0; }
uint64_t wasm_bruteforce_range(int index,uint64_t start,uint64_t end) {
    reset();
    try {
        checkIndex(index); require(start<=end,"範囲が逆です");
        camera::ScopedRow4Search scope;
        Matcher m;
        uint64_t hit=0;
        for(auto seed=start;seed<end;++seed) if(m.run(seed)) {
            hit=seed; if(found<INT_MAX) ++found;
        }
        return found==1?hit:0;
    } catch(const std::exception& e) { error=e.what(); found=0; return 0; }
}
const char* wasm_search_dump(int index,uint64_t seed,int,int) {
    const auto start=hagure::Clock::now();
    processed=0; error.clear();
    try {
        std::ostringstream os;
        hagure::searchPrepared(index,seed,start+hagure::searchBudget,os);
        output=os.str();
    } catch(const std::exception& e) { error=e.what(); output="SearchRequest failed: "+error; }
    return output.c_str();
}
}
