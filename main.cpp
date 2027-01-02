#include "BattleEmulator.h"
#include "WebApi.h"
#ifdef DEBUG3
#include "HagureSearch.h"
#endif
#include "lcg.h"
#include <charconv>
#include <iostream>
#include <stdexcept>
#include <string_view>

namespace {
uint64_t num(std::string_view v) {
    uint64_t n;
    const bool hex=v.starts_with("0x");
    if(hex) v.remove_prefix(2);
    auto [end,ec]=std::from_chars(v.data(),v.data()+v.size(),n,hex?16:10);
    if(ec!=std::errc{} || end!=v.data()+v.size()) throw std::invalid_argument("invalid integer");
    return n;
}
int small(std::string_view v) {
    auto n=num(v);
    if(n>100000) throw std::invalid_argument("integer out of range");
    return int(n);
}
}
int main(int argc,char** argv) try {
    using B=BattleEmulator;
#ifdef DEBUG3
    if(argc==1) return hagure::debug3();
#endif
    const std::string_view mode=argc>1?argv[1]:"";
    if(mode=="--brute" && argc==5) {
        if(!wasm_prepare_input(argv[4])) throw std::invalid_argument(wasm_get_last_error());
        auto seed=wasm_bruteforce_range(0,num(argv[2]),num(argv[3]));
        if(*wasm_get_last_error()) throw std::runtime_error(wasm_get_last_error());
        std::cout<<"hits="<<wasm_get_found_seeds()<<" turns="<<wasm_get_turn_processed()<<'\n';
        if(wasm_get_found_seeds()==1) std::cout<<wasm_search_dump(0,seed,1,0);
        return 0;
    }
    if((mode=="--replay" || mode=="--trace") && argc>=7) {
        const bool trace=mode=="--trace";
        lcg::init(num(argv[2]));
        B::State s;
        s.level=small(argv[3]);s.hp=small(argv[4]);s.mp=small(argv[5]);
        auto p=B::stats(s.level);
        if(!s.hp || s.hp>p.hp || s.mp>p.mp) throw std::invalid_argument("invalid HP/MP");
        int i=6;
        if(std::string_view(argv[i])=="pre") {s.preemptive=true;++i;}
        if(i==argc) throw std::invalid_argument("missing action");
        camera::ScopedRow4Search scope;
        auto view=B::initialCamera();
        for(int turn=1;i<argc;++i,++turn) {
            std::string_view arg=argv[i];
            const auto colon=arg.find(':');
            const int choice=colon==arg.npos?-1:small(arg.substr(colon+1));
            if(choice>3) throw std::invalid_argument("invalid camera choice");
            auto t=B::prepare(s,small(arg.substr(0,colon)),trace);
            const int combat=s.position-1;
            if(!B::present(s,view,t,choice,trace)) throw std::runtime_error("camera pending: specify action:0..3");
            std::cout<<turn<<" first="<<t.playerFirst<<" player="<<t.player.action<<" dealt="<<t.player.damage
                     <<" heal="<<t.player.recovered<<" enemy="<<t.enemy.action<<" taken="<<t.enemy.damage
                     <<" hp="<<s.hp<<" mp="<<s.mp<<" ehp="<<s.enemyHp<<" escaped="<<s.escaped
                     <<" combat="<<combat<<" draws="<<s.position-1<<" C=0x"<<std::hex<<lcg::stateAt(s.position-1)<<std::dec<<'\n';
        }
        return 0;
    }
    std::cerr<<"hagure --brute START END 'hp=147 mp=91 lv=25 pre 0-45-0-45-'\n"
             <<"hagure --replay|--trace SEED LV HP MP [pre] ACTION[:CAMERA] ...\n";
    return mode=="--help"?0:2;
} catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
