// Shared native/WASM continuation. A row is public only if its visible result
// agrees in all surviving histories. Grouping never discards hidden states.
struct Row {
    int turn=0, damage=0, hp=0, mp=0, ehp=0, timer=0, charge=0;
    bool initiative=false;
    std::string equip,hero,target,allies,visible;
    std::vector<std::string> acts;
    std::vector<int> amounts;
    Row(const State& s,const BattleResult& result,bool changed):turn(s.turn+1),hp(s.players[0].hp),mp(s.players[0].mp),ehp(s.players[1].hp),timer(s.attackTimer),charge(s.charge){
        if(changed)equip=s.bareHands?"sude":"on";
        initiative=!result.records.empty()&&result.records.front().actor==0;
        for(int j=2;j<s.count;j++)if(s.players[j].alive())allies+=char('A'+j-2);
        for(auto& r:result.records){
            std::string name=B::getActionName(r.action);
            if(r.actor>1)name=std::string(1,char('A'+r.actor-2))+":"+name;
            if(!visible.empty())visible+=" - ";
            if(!r.actor)visible+="自:";
            visible+=name+"("+std::to_string(r.damage)+")";
            if(r.actor){acts.push_back(name);amounts.push_back(r.damage);}
            else{
                hero=name;damage+=r.damage;
                if(r.action==B::MULTITHRUST)target="all";
                else if(r.target)target=r.target==1?"Kira":std::string(1,char('A'+r.target-2));
            }
        }
        visible+="  HP="+std::to_string(hp);
    }
};
std::string dumpTable(const std::vector<Row>& rows){
    if(rows.empty())return {};
    std::ostringstream o;o<<std::left;
    size_t n=4;for(auto& r:rows)n=std::max(n,r.acts.size());
    auto col=[&](auto value,int width=6){o<<std::setw(width)<<value;};
    col("turn");col("equip",8);col("aAct",32);col("target",8);
    for(size_t j=1;j<=n;j++)col("eAct"+std::to_string(j),18);
    col("aD");for(size_t j=1;j<=n;j++)col("eD"+std::to_string(j));
    for(auto h:{"ahp","ehp","AB","amp","ini","ATT","DET","Sct"})col(h);
    o<<'\n'<<std::string(219+24*(n-4),'-')<<'\n';
    for(auto& r:rows){
        col(r.turn);col(r.equip,8);col(r.hero,32);col(r.target,8);
        for(size_t i=0;i<n;i++)col(i<r.acts.size()?r.acts[i]:"",18);
        col(r.damage);for(size_t i=0;i<n;i++)col(i<r.amounts.size()?r.amounts[i]:-1);
        col(r.hp);col(r.ehp);col(r.allies,8);col(r.mp);col(r.initiative?"yes":"");
        col(r.timer?std::to_string(r.timer):"");col("");col(r.charge?std::to_string(r.charge):"");o<<'\n';
    }
    return o.str();
}
struct Plan {
    struct Outcome { Row row; std::vector<Branch> branches; };
    int budget=18000;
    std::vector<Row> rows;
    std::string preview;
    bool solve(const std::vector<Branch>& states,int depth,bool publish){
        bool won=true;
        for(auto& b:states){if(b.state.heroDead)return false;won&=b.state.finished;}
        if(won)return true;
        if(depth==0||budget<=0)return false;
        const auto& initial=states.front().state;
        constexpr Cmd moves[]={{71},{70},{72},{45},{34},{25},{62},{44},{27},{69},{25,-1,true},{27,-1,true},{62,-1,true},{71,-1,true},{72,-1,true}};
        for(Cmd c:moves){
            if(initial.sleep)c={46};
            std::vector<Outcome> groups;
            bool ok=true;
            for(auto& parent:states){
                if(--budget<0)return false;
                Branch b=parent;B::CameraContinuation cam;BattleResult r;
                lcg::RestoreRuntimeState(b.rng);
                if(!B::PrepareTurn(b.state,c,cam,&r)||b.state.heroDead){ok=false;break;}
                Row row(b.state,r,b.state.bareHands!=parent.state.bareHands);
                auto g=std::find_if(groups.begin(),groups.end(),[&](auto& x){return x.row.visible==row.visible;});
                if(g==groups.end()){groups.push_back({std::move(row),{}});g=groups.end()-1;}
                b.rng=lcg::CaptureRuntimeState();
                if(b.state.finished)g->branches.push_back(b);
                else{
                    auto before=g->branches.size();expand(b,cam,c,g->branches);
                    if(g->branches.size()==before){ok=false;break;}
                }
            }
            const size_t previous=rows.size();
            bool split=groups.size()>1;
            if(ok&&publish&&!split)rows.push_back(groups[0].row);
            if(ok)for(auto& g:groups)if(!solve(g.branches,depth-1,publish&&!split)){ok=false;break;}
            if(ok){
                if(publish&&split){
                    std::ostringstream o;o<<'T'<<initial.turn+1<<" 共通手: "<<B::getActionName(c.action)<<(c.bareHands?" (sude)":" (on)")<<'\n';
                    for(size_t i=0;i<groups.size();i++)o<<(i+1==groups.size()?"└── ":"├── ")<<'['<<i+1<<"] "<<groups[i].row.visible<<'\n';
                    preview=o.str();
                }
                return true;
            }
            while(rows.size()>previous)rows.pop_back();
            if(initial.sleep)break;
        }
        return false;
    }
};
std::string forecast(uint64_t seed){
    camera::ScopedRow4Search search;
    std::vector<Branch> states;Matcher matcher;
    if(!matcher.match(seed,&states))return "SearchRequest failed: observation mismatch\n";
    if(std::all_of(states.begin(),states.end(),[](auto& b){return b.state.heroDead;}))return "**YOU WILL NOW LOSE!**\n";
    Plan plan;bool solved=false;
    for(int depth=0;depth<=12&&plan.budget>0;depth++)if(plan.solve(states,depth,true)){solved=true;break;}
    std::ostringstream out;out<<"seed=0x"<<std::hex<<seed<<std::dec<<'\n';
    if(solved)out<<dumpTable(plan.rows)<<plan.preview;
    else out<<"SEARCH_STATUS no_verified_win_within_budget\n";
    out<<"startturn="<<states.front().state.turn<<'\n';return out.str();
}
