// Worker bridge for the native pair matcher. Each '/' ends one observed turn.
namespace {
std::vector<Observation> observations;
std::vector<BE::Action> commands;
std::string webError, webOutput;
Duo webRoot;
int found;
uint64_t processed;
}

extern "C" {
int wasm_prepare_input(const char* text) {
    observations.clear(); commands.clear(); webError.clear(); webOutput.clear();
    found=0; processed=0;
    try {
        std::istringstream input(text ? text : "");
        webRoot=initial();
#ifdef GAIKOTU_PAIR_SEARCH
        BE::Setup setup;
        setup.level=PAIR_LEVEL;
        bool labelled=false;
        while (input>>std::ws && input.peek()>='a' && input.peek()<='z') {
            std::string option;
            input>>option;
            if (option=="pair") labelled=true;
            else if (option=="pre") setup.preemptive=true;
            else if (option!="b") {
                const auto eq=option.find('=');
                if (eq==option.npos) throw std::invalid_argument("invalid pair option");
                const auto value=option.substr(eq+1);
                if (value.find_first_not_of("0123456789")!=value.npos) throw std::invalid_argument("invalid pair value");
                const int n=std::stoi(value);
                if (option.starts_with("hp=")) setup.hp=n;
                else if (option.starts_with("mp=")) setup.mp=n;
                else if (option.starts_with("herbs=")) setup.herbs=n;
                else throw std::invalid_argument("invalid pair option");
            }
        }
        webRoot.s=setup.state();
#endif
        for (std::string line; std::getline(input,line,'/');) {
            std::istringstream row(line);
            Observation obs;
            BE::Action command=BE::NONE;
            int enemies=0;
            while (row >> std::ws && !row.eof()) {
                int id,amount;
                if (!(row>>id>>std::ws)) throw std::invalid_argument("expected action");
#ifdef GAIKOTU_PAIR_SEARCH
                if (row.peek()=='?' && (id==BE::HEAL || id==BE::HERB)) { row.get(); amount=-1; }
                else
#endif
                if (!(row>>amount) || amount<0) throw std::invalid_argument("expected amount");
#ifdef GAIKOTU_PAIR_SEARCH
                if (id==BE::FLEE_ALLY) throw std::invalid_argument("pair flee is unsupported");
                if (id>=0 && id<3000 && (id%1000==BE::ATTACK_ENEMY || id%1000==BE::HELM_SPLITTER)) {
                    if (!labelled && id<1000) id+=2000;
                    ++enemies;
                }
#else
                if (id==BE::ATTACK_ENEMY || id==BE::HELM_SPLITTER) ++enemies;
#endif
                else {
                    if (command!=BE::NONE || std::find(BE::commands.begin(),BE::commands.end(),id)==BE::commands.end())
                        throw std::invalid_argument("expected one hero command per turn");
                    command=static_cast<BE::Action>(id);
                }
                obs.emplace_back(id,amount);
            }
            if (command==BE::NONE || enemies>2 || (!enemies && !commands.empty()) || commands.size()>=60)
                throw std::invalid_argument("invalid skeleton turn");
            observations.push_back(std::move(obs));
            commands.push_back(command);
        }
        if (commands.empty()) throw std::invalid_argument("missing skeleton turn");
        if (webRoot.s.preemptive && observations.front().size()!=1) throw std::invalid_argument("invalid preemptive turn");
        webRoot.s.preemptive=observations.front().size()==1;
        return 1;
    } catch (const std::exception& e) { webError=e.what(); commands.clear(); return 0; }
}
const char* wasm_get_last_error() { return webError.c_str(); }
int wasm_get_found_seeds() { return found; }
int wasm_get_input_turns(int index) { return index ? 0 : int(commands.size()); }
int wasm_get_found_turn() { return found==1 ? int(commands.size()) : 0; }
uint64_t wasm_get_turn_processed() { return processed; }
uint64_t wasm_bruteforce_range(int index,uint64_t lo,uint64_t hi) {
    found=0; processed=0;
    if (index || commands.empty() || lo>=hi) return 0;
    camera::ScopedRow4Search policy;
    const auto& root=webRoot;
    const auto cam=initialCamera();
    uint64_t seed=0;
    for (auto x=lo;x<hi;++x) {
        lcg::init(x);
        ++processed;
        if (!match(root,cam,commands,observations,0)) continue;
        ++found; seed=x;
#ifndef GAIKOTU_PAIR_SEARCH
        std::cout<<x<<'\n'; // Worker deduplicates hits across loadouts.
#endif
    }
    return found==1 ? seed : 0;
}
const char* wasm_search_dump(int index,uint64_t seed,int,int) {
    processed=0;
#ifdef GAIKOTU_PAIR_SEARCH
    webError.clear(); webOutput.clear();
    try {
        if (index || commands.empty()) throw std::invalid_argument("prepare pair input first");
        webOutput=searchPair(webRoot,seed,commands,observations,processed);
    } catch (const std::exception& e) { webError=e.what(); }
    return webOutput.c_str();
#else
    return "1vs2: 照合成功（勝利探索なし）\n通常攻撃・A優先";
#endif
}
}
