// Shared native/WASM continuation. A row is public only if its visible result
// agrees in all surviving histories. Grouping never discards hidden states.
struct Row {
    int turn=0, damage=0, hp=0, mp=0, ehp=0, timer=0, defenseTimer=0, charge=0;
    bool initiative=false;
    std::string equip,hero,target,allies,visible;
    std::vector<std::string> acts;
    std::vector<int> amounts;
    Row(const B::CombatState& s,const BattleResult& result,bool changed,Cmd command):turn(s.turn+1),hp(s.players[0].hp),mp(s.players[0].mp),ehp(s.players[1].hp),timer(s.attackTimer),defenseTimer(s.defenseTimer),charge(s.charge){
        if(command.action==B::FLEE_ALLY)hero=B::getActionName(command.action);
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
        col(r.timer?std::to_string(r.timer):"");col(r.defenseTimer?std::to_string(r.defenseTimer):"");col(r.charge?std::to_string(r.charge):"");o<<'\n';
    }
    return o.str();
}
// This branch appends one BattleRecord per event instead of incrementing a
// BattleResult::position field. State::position is an unrelated RNG cursor.
using Cost=std::pair<int,int>;
constexpr Cost infinity{1000000,1000000};
using Clock=std::chrono::steady_clock;
struct EnemyCount {
    int live=0;
    bool friendlyFire=false;
    explicit EnemyCount(const B::CombatState& s){
        for(int i=1;i<s.count;i++)if(s.players[i].alive()){
            ++live;
            friendlyFire|=s.players[i].charmAilment==Player::CharmAilment::Confusion;
        }
        friendlyFire&=live>1;
    }
};
Cost lowerBound(const B::CombatState& s,Cost cost){
    const EnemyCount enemies(s);
    const int live=enemies.live;
    cost.first+=live;
    // A confused enemy's action can itself be another enemy's kill record.
    if(enemies.friendlyFire)return cost;
    // Otherwise each surviving foe must still act. Only Multithrust can
    // clear both groups in a single hero action.
    if(s.sleep)cost.first+=live;
    else if(live>1&&s.players[1].alive()){
        // Best spear with the current buff, maximum spread and a critical.
        // Each slime needs at least one of the four hits in addition to Kira.
        const int attack=B::SPEAR_ATTACK*(4+std::max(0,s.attackLevel))/4;
        const int maxBase=((attack*2-s.players[1].def)*17/64+1)/2;
        const int hit=std::max(2*maxBase,int((maxBase*B::TENSION_MULTIPLIER[s.tension]+5*s.tension)*1.2f));
        if(live>4||s.players[0].mp<B::MpCost(B::MULTITHRUST)||s.players[1].hp>(5-live)*hit)++cost.first;
    }
    return cost;
}
struct World {
    Branch b;
    Cost cost{};
    bool prepare(Cmd c,B::CameraContinuation& cam,BattleResult* log=nullptr){
        auto& s=b.state;
        const bool bare=s.bareHands;
        lcg::RestoreRuntimeState(b.rng);
        if(log)log->clear();
        if(!B::PrepareTurn(s,c,cam,log))return false;
        cost.first+=log?int(log->records.size()):cam.records;
        cost.second+=bare!=s.bareHands;
        b.rng=lcg::CaptureRuntimeState();
        return true;
    }
    Cost bound() const {return lowerBound(b.state,cost);}
    bool won() const {
        const auto& s=b.state;
        if(!s.finished||s.heroDead||!s.players[0].alive())return false;
        for(int i=1;i<s.count;i++)if(s.players[i].hp!=0)return false;
        return true;
    }
    bool matches(const World& other) const {
        const auto& x=b.state;const auto& y=other.b.state;
        return cost==other.cost&&b.rng.seed==other.b.rng.seed&&b.rng.counter==other.b.rng.counter&&b.rng.cached==other.b.rng.cached
            &&static_cast<const B::CombatState&>(x)==static_cast<const B::CombatState&>(y)
            &&x.nowState==y.nowState&&x.cameraRuntime==y.cameraRuntime;
    }
};
using Worlds=std::vector<World>;
// Camera siblings from different parents frequently converge a turn later.
// Merge only identical checkpoints, including the prefix observation offsets.
struct HistoryIndex {
    std::vector<unsigned> slots;
    static unsigned key(const State& s){
        unsigned h=s.position+unsigned(s.nowState);
        for(int i=0;i<s.count;i++){
            auto& a=s.cameraRuntime.presentationActors[i];
            h=(h*16777619u)^(a.startNode+83u*a.targetNode+6911u*a.auxiliaryTargetId);
        }
        return h^(h>>16);
    }
    void retain(Worlds& states,const World& w){
        auto same=[&](const World& old){
            return old.b.state.position==w.b.state.position&&old.b.cmd==w.b.cmd&&old.b.e==w.b.e&&old.b.d==w.b.d&&old.matches(w);
        };
        if(states.size()<12){
            for(auto& old:states)if(same(old))return;
        }else{
            if(slots.size()<=states.size()*2){
                slots.assign(slots.empty()?32:slots.size()*2,0);
                for(unsigned i=0;i<states.size();i++){
                    unsigned j=key(states[i].b.state)&(slots.size()-1);
                    while(slots[j])j=(j+1)&(slots.size()-1);
                    slots[j]=i+1;
                }
            }
            unsigned j=key(w.b.state)&(slots.size()-1);
            while(slots[j]){
                if(same(states[slots[j]-1]))return;
                j=(j+1)&(slots.size()-1);
            }
            slots[j]=unsigned(states.size()+1);
        }
        states.push_back(w);
    }
};
struct Policy {
    Cmd move;
    std::vector<Policy> next;
    Worlds terminal;
    Cost cost{};
};
struct Answer {
    std::string text;
    Cost cost=infinity;
    int prefix=0,suffix=0;
};
constexpr int selfMoves[]={B::PSYCHE_UP_ALLY,B::DEFENCE,B::BUFF,B::MAGIC_MIRROR,B::DOUBLE_UP,
    B::DEFENDING_CHAMPION,B::HEAL,B::MIDHEAL,B::MORE_HEAL,B::FULLHEAL,B::SPECIAL_MEDICINE,
    B::GOSPEL_SONG,B::FLEE_ALLY};
struct Moves {
    struct Choice {Cmd move;int priority=0;};
    Choice items[2*10+1+2*std::size(selfMoves)]; // two enemy groups, Multithrust, self commands
    int count=0;
    Choice* begin(){return items;}
    Choice* end(){return items+count;}
    void sort(){
        for(int i=1;i<count;i++){
            auto entry=items[i];int j=i;
            while(j&&entry.priority<items[j-1].priority){items[j]=items[j-1];--j;}
            items[j]=entry;
        }
    }
};
Moves legalMoves(const State& s){
    Moves moves;
    auto add=[&](int action,int target=-1,bool bare=false){
        Cmd c{action,target,bare};
        if(B::IsHeroCommandSelectable(s,c))moves.items[moves.count++]={c};
    };
    if(s.sleep){add(B::TURN_SKIPPED);return moves;}
    // The menu selects a group, not an arbitrary member of a slime group.
    int slime=-1;
    for(int i=2;i<s.count;i++)if(s.players[i].alive()){slime=i;break;}
    for(int target:{-1,slime}){
        for(int id:{B::ZAKI,B::ZARAKI,B::VITAL_POINT_THRUST,B::THUNDER_THRUST,
                    B::ATTACK_ALLY,B::MERCURIAL_THRUST,B::BEAST_THRUST})add(id,target);
        for(int id:{B::ZAKI,B::ZARAKI,B::ATTACK_ALLY})add(id,target,true);
        if(slime<0||!s.players[1].alive())break;
    }
    add(B::MULTITHRUST);
    for(bool bare:{false,true})for(int id:selfMoves)add(id,-1,bare);
    return moves;
}
struct Search {
    Clock::time_point deadline;
    BattleResult log;
    std::vector<Branch> children;
    bool expired() const {return Clock::now()>=deadline;}
    // As in Matcher, finish the complete prefix, including forced sleep turns.
    // Keep counts per history; the seed scan itself needs neither counts nor a deadline.
    bool prefix(Worlds& roots,bool replay=false){
        Worlds stack(1);
        if(!B::InitializeBattle(stack.front().b.state))throw std::runtime_error("camera initialization failed");
        stack.front().b.rng=lcg::CaptureRuntimeState();
        Worlds layer;HistoryIndex nextIndex,rootIndex;
        while(!stack.empty()||!layer.empty()){
            if(expired()||stack.size()+layer.size()+roots.size()>8192)return false;
            if(stack.empty()){stack.swap(layer);nextIndex.slots.clear();}
            World w=stack.back();stack.pop_back();auto& b=w.b;
            if(b.cmd==commands.size()&&b.e==enemy.size()&&b.d==damages.size()){rootIndex.retain(roots,w);continue;}
            if(b.state.finished||(b.cmd==commands.size()&&!b.state.sleep))continue;
            Cmd c{B::TURN_SKIPPED};
            if(b.cmd<commands.size()&&!automatic(b.state,commands[b.cmd]))c=commands[b.cmd++];
            B::CameraContinuation cam;
            if(!B::IsHeroCommandSelectable(b.state,c))continue;
            // A simulation failure is not evidence against this camera history.
            if(!w.prepare(c,cam,replay?&log:nullptr))return false;
            if(!observations(b,cam))continue;
            children.clear();expand(b,cam,c,children);
            for(auto& child:children)nextIndex.retain(layer,{child,w.cost});
        }
        return true;
    }
    struct Outcome {
        int hp;
        decltype(B::CameraContinuation::events) events;
        Worlds worlds;
        HistoryIndex index;
        int firstEdge=-1;
    };
    // Iterative record limits revisit the same path. Keep completed transitions
    // by parent and command, not by a lossy battle hash. No replay uses this.
    struct Edge {Cmd cmd;int next;std::vector<Outcome> groups;};
    static constexpr int cacheLimit=4096,maxDepth=48;
    int cachedWorlds=0,rootEdge=-1;
    std::vector<Edge> edges;
    // One fixed seed: equal combat inputs at the same draw index share a
    // preparation, not a renderer. Keep the original order for each preview.
    struct Batch {
        struct Prepared {
            size_t parent, group;
            B::CombatState after;
            B::CameraContinuation cam;
        };
        std::vector<Prepared> moves;
        std::vector<size_t> moveAt;
        size_t retained=0;
    } batches[maxDepth+1]; // reusable scratch; slot zero is for previews/replay
    static Cost afterCost(const World& parent,const Batch::Prepared& p){
        return {parent.cost.first+p.cam.records,parent.cost.second+(p.after.bareHands!=parent.b.state.bareHands)};
    }
    bool appendHistory(const World& parent,const Batch::Prepared& p,Cmd c,Batch& batch,Outcome& g,bool replay){
        Branch b=parent.b;
        static_cast<B::CombatState&>(b.state)=p.after;
        if(b.state.bareHands!=parent.b.state.bareHands)B::SyncEquipment(b.state);
        children.clear();expand(b,p.cam,c,children,!replay);
        if(children.empty())return false;
        auto before=g.worlds.size();
        const auto cost=afterCost(parent,p);
        for(auto& child:children)g.index.retain(g.worlds,{child,cost});
        batch.retained+=g.worlds.size()-before;
        return batch.retained<=16384;
    }
    bool prepareGroups(const Worlds& parents,Cmd c,Cost limit,std::vector<Outcome>& groups,
                       Batch& batch,std::vector<Row>* replay=nullptr){
        batch.moves.clear();batch.moveAt.resize(parents.size());batch.retained=0;
        size_t slots[32]{};
        for(size_t i=0;i<parents.size();++i){
            if(expired())return false;
            const auto& parent=parents[i];
            const B::CombatState& s=parent.b.state;
            bool firstInGroup=false;
            auto& slot=slots[unsigned(s.position)%std::size(slots)];
            if(replay||!slot||!(s==parents[batch.moves[slot-1].parent].b.state)){
                auto& p=batch.moves.emplace_back();slot=batch.moves.size();
                p.parent=i;p.after=s;
                if(replay)log.clear();
                if(!B::PrepareCombat(p.after,c,p.cam,replay?&log:nullptr)||p.after.heroDead)return false;
                if(replay&&int(log.records.size())!=p.cam.records)return false;
                int hp=p.after.players[0].hp;
                auto g=std::find_if(groups.begin(),groups.end(),[&](auto& x){return x.hp==hp&&x.events==p.cam.events;});
                p.group=size_t(g-groups.begin());
                if(g==groups.end()){
                    if(!groups.empty()&&c.target>=0)return false;
                    firstInGroup=true;
                    groups.push_back({hp,p.cam.events,{},{}});
                    if(replay)replay->emplace_back(p.after,log,p.after.bareHands!=s.bareHands,c);
                }
            }
            batch.moveAt[i]=slot-1;
            const auto& p=batch.moves[slot-1];
            if(lowerBound(p.after,afterCost(parent,p))>=limit)return false;
            // Check one witness per group before expanding its siblings. No
            // common reply on a subset implies none on the full group.
            auto& g=groups[p.group];
            if(firstInGroup&&parents.size()>=4&&limit!=infinity&&!p.after.finished){
                if(!appendHistory(parent,p,c,batch,g,false)||!order(g.worlds,limit,true).count)return false;
            }
        }
        return true;
    }
    // Defer the remaining siblings of [2+] until [1] has a continuation.
    // Winning policies still require every group and a fresh exhaustive replay.
    bool materialize(const Worlds& parents,Cmd c,Batch& batch,size_t group,Outcome& g,bool replay=false){
        bool haveWitness=!g.worlds.empty();
        for(size_t i=0;i<parents.size();++i){
            const auto& p=batch.moves[batch.moveAt[i]];
            if(p.group!=group)continue;
            if(haveWitness){haveWitness=false;continue;}
            if(expired()||!appendHistory(parents[i],p,c,batch,g,replay))return false;
        }
        return true;
    }
    bool advance(const Worlds& parents,Cmd c,std::vector<Outcome>& groups,std::vector<Row>* replay=nullptr){
        auto& batch=batches[0];
        if(!prepareGroups(parents,c,infinity,groups,batch,replay))return false;
        for(size_t i=0;i<groups.size();++i)
            if(!materialize(parents,c,batch,i,groups[i],replay!=nullptr))return false;
        return true;
    }
    Moves order(const Worlds& parents,Cost limit,bool witness=false){
        // Probe distinct RNG offsets before paying for camera branching. The
        // samples only order moves; advance() still checks every history.
        const World* samples[12];int count=0;
        for(auto& w:parents){
            if(std::none_of(samples,samples+count,[&](auto p){return p->b.state.position==w.b.state.position;}))samples[count++]=&w;
            if(count==12)break;
        }
        const auto& first=parents.front();
        const auto& state=first.b.state;
        Moves choices=legalMoves(state);
        const EnemyCount enemies(state);
        const int live=enemies.live;
        int accepted=0;
        for(auto choice:choices){
            Cmd c=choice.move;
            // One eventual kill record per foe. All foes not killed this
            // turn also get an action. A canceled command can lose its own
            // record, so don't charge a hero record for support or Flee.
            int kills=1;
            if(state.sleep||B::SelfCommand(c.action)||c.action==B::FLEE_ALLY)kills=0;
            else if(c.action==B::MULTITHRUST)kills=std::min(4,live);
            else if(c.action==B::ZARAKI&&(c.target>=2||!state.players[1].alive()))kills=live-state.players[1].alive();
            if(!enemies.friendlyFire&&Cost{first.cost.first+2*live-kills,first.cost.second}>=limit)continue;
            int worst=0,sum=0;bool ok=true;
            decltype(B::CameraContinuation::events) firstEvents;
            int firstHp=0;
            for(int i=0;i<count;i++){
                const World& parent=*samples[i];
                B::CombatState s=parent.b.state;
                B::CameraContinuation cam;
                lcg::RestoreRuntimeState(parent.b.rng);
                if(!B::PrepareCombat(s,c,cam)||s.heroDead){ok=false;break;}
                Cost cost{parent.cost.first+cam.records,parent.cost.second+(s.bareHands!=parent.b.state.bareHands)};
                if(lowerBound(s,cost)>=limit){ok=false;break;}
                // advance cannot publish an explicit-target split. Detect
                // such a split before expanding any camera hypotheses.
                if(c.target>=0&&limit!=infinity){
                    if(!i){firstEvents=cam.events;firstHp=s.players[0].hp;}
                    else if(firstHp!=s.players[0].hp||firstEvents!=cam.events){ok=false;break;}
                }
                // Removing the summoner prevents both roster growth and new
                // camera ambiguities. Reward kills even when healing resets HP.
                int pressure=0;
                for(int j=1;j<s.count;j++)if(s.players[j].alive())pressure+=(j==1?850:500)+s.players[j].hp;
                int value=pressure+cam.records*45-65*s.tension+240*(s.sleep!=0);
                worst=std::max(worst,value);sum+=value;
            }
            if(ok){
                choices.items[accepted++]={c,(worst+sum/count)*2+(c.bareHands!=state.bareHands)};
                if(witness)break;
            }
        }
        choices.count=accepted;choices.sort();return choices;
    }
    // In a crowded room, a harmless-looking spell can line up an instant
    // kill while a damaging hit lets Kira summon again. Probe one reply per
    // visible outcome; sample camera histories only for this ordering pass.
    void lookAhead(const Worlds& states,Moves& choices){
        Worlds sample;
        for(auto& w:states){
            if(std::none_of(sample.begin(),sample.end(),[&](auto& p){return p.b.state.position==w.b.state.position;}))sample.push_back(w);
            if(sample.size()==5)break;
        }
        for(auto& choice:choices){
            if(expired())return;
            std::vector<Outcome> groups;
            if(!advance(sample,choice.move,groups)){choice.priority+=100000;continue;}
            int worst=0,sum=0;
            for(auto& g:groups){
                if(g.worlds.front().won())continue;
                auto replies=order(g.worlds,infinity);
                int score=replies.count?replies.items[0].priority:100000;
                worst=std::max(worst,score);sum+=score;
            }
            choice.priority+=worst+sum/int(groups.size())+int(groups.size())*60;
        }
        choices.sort();
    }
    size_t rolloutCap=512;
    bool solve(const Worlds& states,Cost limit,int depth,Policy& plan,bool rollout,int* firstEdge){
        if(expired())return false;
        if(states.front().b.state.finished){
            for(auto& w:states)if(!w.won()||w.cost>=limit)return false;
            plan.terminal=states;
            for(auto& w:states)plan.cost=std::max(plan.cost,w.cost);
            return true;
        }
        if(!depth)return false;
        auto& s=states.front().b.state;
        // Once the summoner is dead even a large set of camera siblings
        // can collapse quickly. Never truncate a group to fit the rollout.
        if(rollout&&depth<maxDepth&&states.size()>(s.players[1].alive()?512:rolloutCap))return false;
        auto choices=order(states,limit);
        if(rollout&&choices.count>1&&s.count>2&&s.players[1].alive())lookAhead(states,choices);
        for(auto choice:choices){
            if(expired())return false;
            Cmd c=choice.move;
            int edge=firstEdge?*firstEdge:-1;
            while(edge>=0){
                const auto& old=edges[edge].cmd;
                if(old.action==c.action&&old.bareHands==c.bareHands&&old.target==c.target)break;
                edge=edges[edge].next;
            }
            std::vector<Outcome> scratch;
            if(edge<0){
                auto& batch=batches[depth];
                if(!prepareGroups(states,c,limit,scratch,batch)||!materialize(states,c,batch,0,scratch[0]))continue;
                if(firstEdge&&scratch.size()==1&&cachedWorlds<cacheLimit){
                    int n=int(scratch[0].worlds.size());
                    if(cachedWorlds+n<=cacheLimit){
                        if(edges.empty())edges.reserve(cacheLimit);
                        edge=int(edges.size());edges.push_back({c,*firstEdge,std::move(scratch)});
                        *firstEdge=edge;cachedWorlds+=n;
                    }
                }
            }
            auto& groups=edge<0?scratch:edges[edge].groups;
            Policy candidate{c};
            candidate.next.resize(groups.size());
            size_t i=0;
            for(;i<groups.size();i++){
                auto& g=groups[i];
                if(i&&!materialize(states,c,batches[depth],i,g))break;
                if(!solve(g.worlds,limit,depth-1,candidate.next[i],rollout,edge<0?nullptr:&g.firstEdge))break;
                candidate.cost=std::max(candidate.cost,candidate.next[i].cost);
            }
            if(i==groups.size()){plan=std::move(candidate);return true;}
            if(rollout&&depth<maxDepth)break;
        }
        return false;
    }
    // Improve the critical paths of an AND/OR policy bottom-up. Siblings
    // below the current worst cost already fit and need not be searched.
    void repair(const Worlds& states,Policy& plan,int depth){
        if(expired()||plan.next.empty())return;
        std::vector<Outcome> groups;
        if(!advance(states,plan.move,groups)||groups.size()!=plan.next.size())return;
        Cost revised{};
        for(size_t i=0;i<groups.size();++i){
            auto& child=plan.next[i];
            if(child.cost==plan.cost)repair(groups[i].worlds,child,depth-1);
            revised=std::max(revised,child.cost);
        }
        plan.cost=revised;
        if(expired()||states.front().b.state.sleep)return;
        Cost floor{};
        for(auto& w:states)floor=std::max(floor,w.bound());
        auto end=deadline;
        deadline=std::min(end,Clock::now()+std::chrono::milliseconds(12));
        while(floor<plan.cost&&!expired()){
            Policy alternative;
            if(!solve(states,plan.cost,depth,alternative,false,nullptr))break;
            plan=std::move(alternative);
        }
        deadline=end;
    }
    struct Verified {
        Cost cost{};
        int suffix=0;
        std::vector<Row> rows;
        std::string preview;
    };
    bool verify(const Worlds& states,const Policy& plan,Verified& result,int depth=0,bool publish=true){
        if(expired())return false;
        if(plan.next.empty()){
            if(states.size()!=plan.terminal.size())return false;
            for(size_t i=0;i<states.size();i++){
                const auto& w=states[i];
                if(!w.won()||!w.matches(plan.terminal[i]))return false;
                if(w.cost>result.cost){result.cost=w.cost;result.suffix=depth;}
            }
            return true;
        }
        std::vector<Outcome> groups;
        std::vector<Row> rows;
        if(!advance(states,plan.move,groups,&rows)||groups.size()!=plan.next.size())return false;
        bool split=groups.size()>1;
        if(publish&&!split)result.rows.push_back(std::move(rows.front()));
        if(publish&&split){
            std::ostringstream o;o<<'T'<<states.front().b.state.turn+1<<" 共通手: "<<B::getActionName(plan.move.action)<<(plan.move.bareHands?" (sude)":" (on)")<<'\n';
            for(size_t i=0;i<groups.size();i++)o<<(i+1==groups.size()?"└── ":"├── ")<<'['<<i+1<<"] "<<rows[i].visible<<'\n';
            result.preview=o.str();
        }
        for(size_t i=0;i<groups.size();i++)if(!verify(groups[i].worlds,plan.next[i],result,depth+1,publish&&!split))return false;
        return true;
    }
};
Answer SearchRequest(uint64_t seed){
    auto start=Clock::now();
    auto deadline=start+std::chrono::milliseconds(1480);
    Search search{deadline};
    // Probes share the table. Verification reinitializes from the input seed.
    lcg::init(seed,true);
    camera::ScopedRow4Search scope;
    Worlds states;bool complete=search.prefix(states);
    if(complete&&states.empty())return {"SearchRequest failed: observation mismatch\n"};
    if(complete&&std::all_of(states.begin(),states.end(),[](auto& w){return w.b.state.heroDead;}))return {"**YOU WILL NOW LOSE!**\n"};
    Answer best;
    if(!states.empty())best.prefix=states.front().b.state.turn;
    Cost floor{};
    for(auto& w:states)floor=std::max(floor,w.bound());
    // Only a complete replay can replace the incumbent. For uncertain
    // histories require the bound on every leaf (worst lexicographic cost).
    auto accept=[&](const Policy& policy,Cost limit){
        Worlds fresh;Search::Verified result;
        lcg::init(seed,true);
        if(!search.prefix(fresh,true)||fresh.size()!=states.size()||!search.verify(fresh,policy,result))return false;
        if(result.cost!=policy.cost||result.cost>=limit||result.cost>=best.cost)return false;
        // A verified policy can still require an observation at its first split.
        best.text=dumpTable(result.rows)+(result.preview.empty()?"SEARCH_STATUS complete\n":result.preview);
        best.cost=result.cost;best.suffix=result.suffix;return true;
    };
    auto attempt=[&](Cost limit){
        Policy policy;
        return search.solve(states,limit,Search::maxDepth,policy,false,&search.rootEdge)&&accept(policy,limit);
    };
    if(complete&&std::none_of(states.begin(),states.end(),[](auto& w){return w.b.state.heroDead;})){
        // A turn has at most eight enemy records and eight hero recipients.
        for(int n=floor.first;!search.expired()&&n<=floor.first+Search::maxDepth*16;n++){
            // Search the cheapest record limits before paying for a rollout.
            // If the narrow rollout fails, allow more histories after Kira's
            // death. Both passes, local repairs and refinement share one clock.
            if(n==floor.first+5&&best.cost==infinity){
                search.deadline=start+std::chrono::milliseconds(260);
                Policy policy;
                bool found=search.solve(states,infinity,Search::maxDepth,policy,true,nullptr);
                if(!found){
                    search.rolloutCap=8192;
                    search.deadline=states.size()>256?deadline:start+std::chrono::milliseconds(620);
                    found=search.solve(states,infinity,Search::maxDepth,policy,true,nullptr);
                }
                search.deadline=deadline;
                if(found&&accept(policy,infinity)){
                    // A large gap leaves more room for local improvements
                    // before the global record frontier reaches the incumbent.
                    int gap=best.cost.first-floor.first;
                    search.deadline=std::min(deadline,Clock::now()+std::chrono::milliseconds(std::clamp(12*gap,100,400)));
                    for(int i=0;i<5&&!search.expired();i++){
                        search.repair(states,policy,Search::maxDepth);
                        if(policy.cost>=best.cost||!accept(policy,best.cost))break;
                    }
                }
                search.deadline=deadline;
            }
            if(best.cost==floor||n>best.cost.first)break;
            if(n<best.cost.first&&!attempt({n+1,0}))continue;
            // Smaller record limits have already failed, and equipment
            // changes cannot decrease below those in the observed prefix.
            Cost minimum{n,states.front().cost.second};
            for(const auto& w:states)minimum.second=std::min(minimum.second,w.cost.second);
            while(!search.expired()&&best.cost>minimum&&attempt(best.cost)){}
            break;
        }
    }
    std::ostringstream out;out<<"seed=0x"<<std::hex<<seed<<std::dec<<'\n';
    if(best.cost!=infinity)out<<best.text;
    else out<<"SEARCH_STATUS no_verified_win_within_budget\n";
    out<<"startturn="<<best.prefix<<'\n';best.text=out.str();return best;
}
#ifdef DEBUG3
int benchmark(){
    camera::ScopedRow4Search scope;
    std::mt19937 random(0x4b495241);
    for(int trial=0;trial<32;trial++){
        commands.clear();enemy.clear();damages.clear();
        const uint64_t seed=random();
        const int length=std::uniform_int_distribution<int>(1,5)(random);
        World w;lcg::init(seed);B::InitializeBattle(w.b.state);w.b.rng=lcg::CaptureRuntimeState();
        for(int t=0;t<length&&!w.b.state.finished;t++){
            auto moves=legalMoves(w.b.state);
            Cmd c=moves.items[std::uniform_int_distribution<size_t>(0,moves.count-1)(random)].move;
            commands.push_back(c);
            B::CameraContinuation cam;BattleResult log;
            if(!w.prepare(c,cam,&log))throw std::runtime_error("unavailable benchmark command");
            for(auto& r:log.records){
                if(r.actor)enemy.push_back(r.action);
                if(displaysDamage(r.action))
                    damages.push_back(r.damage|((r.actor?damage_source::enemy:damage_source::ally)<<16));
            }
            std::vector<Branch> next;expand(w.b,cam,c,next);
            if(next.empty())throw std::runtime_error("unresolved benchmark camera");
            w.b=next[std::uniform_int_distribution<size_t>(0,next.size()-1)(random)];
        }
        auto start=Clock::now();auto answer=SearchRequest(seed);
        auto ms=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
        std::cout<<"seed="<<seed<<" prefix="<<commands.size()<<" commands=";
        for(auto c:commands)std::cout<<B::PackHeroAction(c.action,c.target,c.bareHands)<<',';
        if(answer.cost!=infinity)std::cout<<" suffix="<<answer.suffix<<" enemy_hp=0 position="<<answer.cost.first<<" changes="<<answer.cost.second;
        else std::cout<<(w.b.state.heroDead?" prefix_loss":" no_verified_win");
        std::cout<<" elapsed_ms="<<ms<<'\n';
    }
    return 0;
}
#endif
