#include "BattleEmulator.h"
#include "DamageSources.h"
#include "lcg.h"
#include <algorithm>
#include <charconv>
#include <chrono>
#ifdef DEBUG3
#include <random>
#endif
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string_view>
#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#else
#define EMSCRIPTEN_KEEPALIVE
#endif

namespace {
using B=BattleEmulator;
using Cmd=B::Command;
using State=B::State;
std::vector<Cmd> commands;
std::vector<int> enemy,damages;
std::string error,dump;
int found,foundTurn;
uint64_t turns;
uint64_t number(std::string_view x) {
    int base=10;
    if(x.starts_with("0x")||x.starts_with("0X")){base=16;x.remove_prefix(2);}
    uint64_t n=0;auto [end,ec]=std::from_chars(x.data(),x.data()+x.size(),n,base);
    if(ec!=std::errc{}||end!=x.data()+x.size())throw std::invalid_argument("invalid number");
    return n;
}
int small(std::string_view x) {
    auto n=number(x);if(n>0x7fffffff)throw std::invalid_argument("value too large");return int(n);
}
Cmd command(std::string_view x){
    auto sep=x.find(':');auto a=x.substr(0,sep);
    int v=a=="attack"?25:a=="defend"?27:a=="skip"?46:small(a);
    Cmd c{B::HeroActionId(v),B::HeroTargetId(v),B::HeroBareHands(v),B::HeroCameraActor(v),B::HeroCameraParam5(v)};
    if(sep!=x.npos){
        auto args=x.substr(sep+1);auto equip=args.find(':');auto target=args.substr(0,equip);
        if(target=="sude"||target=="on")c.bareHands=target=="sude";
        else if(!target.empty())c.target=small(target);
        if(equip!=args.npos){auto mode=args.substr(equip+1);if(mode!="sude"&&mode!="on")throw std::invalid_argument("expected sude/on");c.bareHands=mode=="sude";}
    }
    if(c.target==0||c.target>=B::ACTOR_COUNT||v>=1<<21||c.cameraActor>=B::ACTOR_COUNT||(c.cameraActor<0&&c.cameraParam5))
        throw std::invalid_argument("invalid target/equipment/camera bits");
    if(B::SelfCommand(c.action)||c.action==B::FLEE_ALLY){
        if(c.target>=0)throw std::invalid_argument("unexpected enemy target");
        return c;
    }
    switch(c.action){case 25:case 34:case 35:case 40:case 44:case 45:case 46:case 69:case 70:case 71:case 72:return c;}
    throw std::invalid_argument("unsupported hero action");
}
void prepare(const char* text){
    if(!text)throw std::invalid_argument("missing input");
    std::string input(text);damage_source::Sources tags;
    if(!tags.split(input,3))throw std::invalid_argument("invalid damage sources");
    auto a=input.find('-'),b=a==input.npos?a:input.find('-',a+1);
    if(b==input.npos)throw std::invalid_argument("enemyActions-heroActions-damages[-sources]");
    std::replace(input.begin(),input.end(),',',' ');
    auto parse=[](std::string str,auto append){
        std::istringstream in(str);int count=0;
        for(std::string token;in>>token;){if(++count>349)throw std::invalid_argument("too many inputs");append(token);}
    };
    parse(input.substr(0,a),[](auto x){
        int id=small(x);
        switch(id){
        case B::ATTACK_ENEMY:case B::INACTIVE_ENEMY:case B::LARIHOMA:case B::CALL_HELP:
        case B::BLADE_BLUNTER:case B::CURESLIME_HEAL:case B::PARALYSIS:case B::CURE_PARALYSIS:
        case B::CONFUSION_PARTY_ATTACK:case B::CONFUSION_CANT_DECIDE:case B::CONFUSION_TO_PARALYSIS:
        case B::CONFUSION_FAILED_ATTACK:case B::CONFUSION_FAILED_CALL:case B::CURE_CONFUSION:
            enemy.push_back(id);break;
        default:throw std::invalid_argument("invalid enemy action");
        }
    });
    parse(input.substr(a+1,b-a-1),[](auto x){commands.push_back(command(x));});
    parse(input.substr(b+1),[](auto x){int d=small(x);if(d>65535)throw std::invalid_argument("invalid damage");damages.push_back(d);});
    if(!tags.bind(damages.data(),int(damages.size())))throw std::invalid_argument("expected one source per damage");
    if(commands.empty()||(enemy.empty()&&damages.empty()))throw std::invalid_argument("expected commands and observations");
}
struct Cursor { size_t cmd=0,e=0,d=0; };
struct Branch : Cursor {
    State state;
    lcg::RuntimeState rng;
};
bool displaysDamage(int action){
    switch(action){
    case B::ATTACK_ENEMY:case B::CONFUSION_PARTY_ATTACK:case B::BLADE_BLUNTER:
    case B::ATTACK_ALLY:case B::MULTITHRUST:case B::MERCURIAL_THRUST:case B::THUNDER_THRUST:
    case B::BEAST_THRUST:case B::VITAL_POINT_THRUST:return true;
    default:return false;
    }
}
bool observations(Cursor& b,const B::CameraContinuation& cam){
    for(int i=0;i<cam.records;++i){
        const auto& r=cam.events[i];
        bool foe=r.actor!=0;
        if(foe&&b.e<enemy.size()&&enemy[b.e++]!=r.action)return false;
        if(!displaysDamage(r.action))continue;
        if(b.d<damages.size()){
            const int v=damages[b.d++],source=v>>16;
            // OCR supplies one message per Multithrust. Legacy observations
            // still carry a separate amount (including zero) for every hit.
            if(source==1034||source==1035){
                if(r.action!=B::MULTITHRUST)return false;
                int total=0,recipients=0;
                std::array<bool,B::ACTOR_COUNT> struck{};
                for(;;){
                    const auto& hit=cam.events[i];
                    const auto target=cam.hitTargets[i];
                    total+=hit.damage;
                    if(hit.damage&&!struck[target]){struck[target]=true;++recipients;}
                    if(i+1==cam.records||cam.events[i+1].action!=B::MULTITHRUST)break;
                    ++i;
                }
                if((source==1035)!=(recipients>1)||total/std::max(1,recipients)!=(v&65535))return false;
                continue;
            }
            if(source==1070){
                if(r.action!=B::VITAL_POINT_THRUST||!cam.instantDeath||(v&65535)!=0)return false;
                continue;
            }
            if(!damage_source::matches(v,r.damage,r.action,foe)&&!(foe&&r.actor>1&&(v>>16)==999+r.actor&&(v&65535)==r.damage))return false;
        }
    }
    return true;
}
bool automatic(const State& s,Cmd c){return s.sleep&&c.action!=35&&c.action!=40&&c.action!=46;}
// The first probe is allowed to fail only at an actual unknown row+4 read.
// Every sibling starts at the same pre-camera checkpoint; no beam or cap.
void expand(const Branch& b,const B::CameraContinuation& cam,Cmd c,std::vector<Branch>& out,bool probe=false){
    const auto begin=out.size();
    auto complete=[&](int slot,bool param){
        auto child=b;lcg::RestoreRuntimeState(b.rng);
        if(!B::CompleteCamera(child.state,cam,slot,param))return false;
        child.rng=lcg::CaptureRuntimeState();
        // Only the renderer and C can differ between siblings of this prefix.
        for(size_t i=begin;i<out.size();i++){
            auto& s=out[i].state;
            if(s.position==child.state.position&&s.nowState==child.state.nowState&&s.cameraRuntime==child.state.cameraRuntime)return true;
        }
        out.push_back(child);return true;
    };
    // In speculative search the first hypothesis can double as the probe:
    // if it wasn't read, all choices are identical. Keep the separate unknown
    // probe and exhaustive enumeration for seed matching and fresh replay.
    uint32_t covered=0;
    if(probe&&c.cameraActor<0){
        bool ok=complete(0,false);
        if(!camera::UsedBranchChoice())return;
        covered=ok?camera::EquivalentBranchChoices():1u;
    }else if(complete(c.cameraActor,c.cameraParam5)||c.cameraActor>=0||!camera::BranchPending())return;
    for(int k=0;k<b.state.cameraRuntime.presentationActorCount;k++)for(bool param:{false,true}){
        if(covered&(1u<<(2*k+param)))continue;
        if(complete(k,param)&&probe)covered|=camera::EquivalentBranchChoices();
    }
}
// Each seed is counted once even when multiple camera hypotheses fit.
struct Matcher {
    State initial;
    std::vector<Branch> stack;
    Matcher(){if(!B::InitializeBattle(initial))throw std::runtime_error("camera initialization failed");stack.reserve(16);}
    bool match(uint64_t seed,std::vector<Branch>* final=nullptr){
        camera::ScopedRow4Search search;lcg::init(seed);stack.clear();
        // The initial hero is awake. Materialize the camera checkpoint only
        // for seeds that need another turn or an exact final history.
        B::CombatState combat=initial;
        B::CameraContinuation first;
        Cursor cursor{1};
        if(!B::PrepareCombat(combat,commands.front(),first)||!observations(cursor,first))return false;
        if(!final&&cursor.e==enemy.size()&&cursor.d==damages.size()){foundTurn=1;return true;}
        if(!final&&commands.size()==1&&!combat.sleep)return false;
        Branch root{cursor,initial,lcg::CaptureRuntimeState()};
        static_cast<B::CombatState&>(root.state)=combat;
        if(combat.bareHands!=initial.bareHands)B::SyncEquipment(root.state);
        expand(root,first,commands.front(),stack);
        while(!stack.empty()){
            Branch b=stack.back();stack.pop_back();
            if(final&&b.cmd==commands.size()&&b.e==enemy.size()&&b.d==damages.size()){final->push_back(b);continue;}
            if(b.state.finished||(b.cmd==commands.size()&&!b.state.sleep))continue;
            Cmd c{46};
            if(b.cmd<commands.size()&&!automatic(b.state,commands[b.cmd]))c=commands[b.cmd++];
            B::CameraContinuation cam;lcg::RestoreRuntimeState(b.rng);
            if(!B::PrepareTurn(b.state,c,cam,nullptr)||!observations(b,cam))continue;
            if(!final&&b.e==enemy.size()&&b.d==damages.size()){foundTurn=int(b.cmd);return true;}
            if(!final&&b.cmd==commands.size()&&!b.state.sleep)continue;
            b.rng=lcg::CaptureRuntimeState();expand(b,cam,c,stack);
        }
        return final&&!final->empty();
    }
};
#include "KiraSearch.inc"
void replay(uint64_t seed,int position,const std::vector<Cmd>& path,bool trace){
    State s;lcg::init(seed);
    if(position>=6499||!B::InitializeBattle(s,position+1))throw std::invalid_argument("invalid position or camera");
#if defined(gerunikku)
    camera::SetDebugCapture(true);camera::ClearDebugEvents();
#endif
    size_t index=0;int at=0;auto live=seed;
    while(!s.finished&&(index<path.size()||s.sleep)){
        auto c=index<path.size()?path[index]:Cmd{46};
        if(automatic(s,c))c={46};else if(index<path.size())++index;
        BattleResult result;
        if(!B::StepBattle(s,c,&result,trace))throw std::runtime_error(std::string(camera::BranchPending()?"unresolved row+4: specify a camera choice at turn ":"command unavailable at turn ")+std::to_string(s.turn+1));
        if(c.action==B::FLEE_ALLY)std::cout<<"TRACE command turn="<<s.turn<<" action=53 name=Flee blocked=1\n";
        for(auto& r:result.records)std::cout<<"TRACE record turn="<<r.turn<<" actor="<<r.actor<<" action="<<r.action<<" name="<<B::getActionName(r.action)<<" target="<<r.target<<" damage="<<r.damage<<" critical="<<r.critical<<" evaded="<<r.evaded<<" rng="<<r.rngBefore<<"->"<<r.rngAfter<<" recovered="<<r.recovered<<'\n';
        while(at<s.position-1){live=live*0x5d588b656c078965ULL+0x269ec3;++at;}
        std::cout<<"TRACE turn-end turn="<<s.turn<<" consumed="<<at<<" live=0x"<<std::hex<<live<<std::dec<<" finished="<<s.finished<<" hp=";
        for(int i=0;i<s.count;i++)std::cout<<(i?",":"")<<s.players[i].hp;
        std::cout<<" mp=";for(int i=0;i<s.count;i++)std::cout<<(i?",":"")<<s.players[i].mp;
        std::cout<<" atk="<<s.players[0].atk<<" sleep="<<s.sleep<<" tension="<<s.tension<<" charge="<<s.charge
                 <<" def="<<s.players[0].def<<" mirror="<<s.mirror<<" rage="<<s.armorRage<<'\n';
    }
#if defined(gerunikku)
    for(size_t i=0;i<camera::DebugEventCount();i++){
        auto e=camera::DebugEventAt(i);std::cout<<"TRACE main-camera turn="<<e.turnSerial+1<<" dq9="<<e.dq9ActionId<<" actor="<<e.actorId<<" target="<<e.targetId<<" call="<<e.productionCalledFreeCamera<<" param5="<<e.runtimeParam5<<" route="<<int(e.actorRouteCount)<<" start=";
        for(int j=0;j<e.presentationActorCount;j++)std::cout<<(j?",":"")<<int(e.startNodesBefore[j]);
        std::cout<<'\n';
    }
    camera::SetDebugCapture(false);
#endif
}
}
extern "C" {
EMSCRIPTEN_KEEPALIVE int wasm_prepare_input(const char* input){
    commands.clear();enemy.clear();damages.clear();error.clear();found=foundTurn=0;turns=0;
    try{prepare(input);return 1;}catch(const std::exception& ex){commands.clear();error=ex.what();return 0;}
}
EMSCRIPTEN_KEEPALIVE const char* wasm_get_last_error(){return error.c_str();}
EMSCRIPTEN_KEEPALIVE uint64_t wasm_bruteforce_range(int index,uint64_t start,uint64_t end){
    B::ResetTurnProcessed();found=foundTurn=0;turns=0;error.clear();uint64_t hit=0;
    if(index<0||commands.empty()||start>end){error="prepare input and specify [start,end)";return 0;}
    try{Matcher m;for(auto seed=start;seed<end;seed++)if(m.match(seed)){++found;hit=seed;}}
    catch(const std::exception& ex){error=ex.what();found=0;}
    turns=B::getTurnProcessed();return found==1?hit:0;
}
EMSCRIPTEN_KEEPALIVE uint64_t wasm_get_turn_processed(){return turns;}
EMSCRIPTEN_KEEPALIVE int wasm_get_found_seeds(){return found;}
EMSCRIPTEN_KEEPALIVE int wasm_get_found_turn(){return found==1?foundTurn:0;}
EMSCRIPTEN_KEEPALIVE int wasm_get_input_turns(int){return int(commands.size());}
EMSCRIPTEN_KEEPALIVE const char* wasm_search_dump(int index,uint64_t seed,int,int){
    B::ResetTurnProcessed();error.clear();dump.clear();
    try{if(index<0||commands.empty())throw std::invalid_argument("prepare input first");dump=SearchRequest(seed).text;}
    catch(const std::exception& ex){error=ex.what();}
    turns=B::getTurnProcessed();return dump.c_str();
}
}
int main(int argc,char** argv){
    try{
#ifdef DEBUG3
        if(argc==1)return benchmark();
#endif
        if(argc<2||std::string_view(argv[1])=="--help"){
            std::cout<<"--trace-main-sequence SEED CONSUMED COMMAND...\n--trace-camera-sequence SEED CONSUMED COMMAND...\n--trace-turn SEED COMMAND\n--trace-battle SEED TURNS COMMAND\n--frontend-range START END INPUT\n--search SEED INPUT\n";return 0;
        }
        if(argc<4)throw std::invalid_argument("missing arguments");
        std::string_view mode=argv[1];auto seed=number(argv[2]);
        if(mode=="--frontend-range"||mode=="--search"){
            if(argc!=(mode=="--search"?4:5))throw std::invalid_argument("wrong argument count");
            if(!wasm_prepare_input(argv[argc-1]))throw std::invalid_argument(error);
            if(mode=="--search")std::cout<<wasm_search_dump(0,seed,1,0);
            else{auto hit=wasm_bruteforce_range(0,seed,number(argv[3]));std::cout<<"found="<<found<<" uniqueSeed=0x"<<std::hex<<hit<<std::dec<<" turns="<<turns<<" foundTurn="<<wasm_get_found_turn()<<'\n';}
            if(!error.empty())throw std::runtime_error(error);
            return 0;
        }
        int position=0;std::vector<Cmd> path;
        if(mode=="--trace-main-sequence"||mode=="--trace-camera-sequence"){
            position=small(argv[3]);for(int i=4;i<argc;i++)path.push_back(command(argv[i]));
        }else if(mode=="--trace-turn"||mode=="--trace-battle"){
            int i=mode=="--trace-turn"?3:4,n=i==3?1:small(argv[3]);
            if(argc<=i||n>100)throw std::invalid_argument("expected 1..100 turns and command");
            auto c=command(argv[i]);if(argc>i+1&&std::string_view(argv[i+1])!="-1")c.target=small(argv[i+1]);
            if(argc>i+2)position=small(argv[i+2]);
            path.assign(n,c);
        }else throw std::invalid_argument("unknown mode");
        if(path.empty())throw std::invalid_argument("no commands");
        replay(seed,position,path,mode!="--trace-camera-sequence");return 0;
    }catch(const std::exception& ex){std::cerr<<"error: "<<ex.what()<<'\n';return 2;}
}
