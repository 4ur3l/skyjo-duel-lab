// Deterministic checks on the public contract and on the bridge to frozen V1.
#include "legacy-reference.hpp"
#include <set>
using namespace arena;

static void check(bool ok,const char* label){if(!ok)throw logic_error(label);}
static int history_quiet(const View& v){
    array<array<bool,12>,2> exposed{};
    int q=0;
    for(const auto& e:v.history){
        if(e.round!=v.round)continue;
        if(e.type==EventType::opening)exposed[e.actor][e.slot]=true;
        else if(e.type==EventType::move){
            q=exposed[e.actor][e.slot]?q+1:0;
            exposed[e.actor][e.slot]=true;
        }
    }
    return q;
}
struct Audit {
    int choices=0,finals=0,matched_checks=0;
    set<pair<int,int>> unique;
    void inspect(const View& v){
        ++choices;
        check(v.quiet==history_quiet(v),"view quiet matches history");
        Counts visible=full_counts();
        int holes=0;
        for(const auto &g:v.boards)for(int x:g){
            if(x==hidden)++holes;
            else if(x!=empty_slot)--visible[x+2];
        }
        check(!v.discards.empty(),"top is public");
        for(int x:v.discards)--visible[x+2];
        if(v.phase==Phase::drawn)--visible[v.drawn+2];
        check(visible==v.unseen,"public multiset consistency");
        check(accumulate(visible.begin(),visible.end(),0)==v.stock_size+holes,"mass conservation");
        unique.clear();
        for(auto action:v.actions()){
            check(v.legal(action),"invalid enumerated action");
            check(unique.emplace(int(action.kind),action.slot).second,"duplicate action");
        }
        int live=12-count(v.own().begin(),v.own().end(),empty_slot);
        int blind=count(v.own().begin(),v.own().end(),hidden);
        int possible=v.phase==Phase::opening?blind:v.phase==Phase::pile?live+1:live+blind;
        check(int(unique.size())==possible,"all legal moves represented");
        check(!v.legal({Kind::draw,0})&&!v.legal({Kind::reject,12}),"illegal move rejected");
        if(v.closer>=0){check(v.closer!=v.me,"closer only has one reply");++finals;}
    }
};
struct Bridge {
    int last_round=-1,last_turn=-1,quiet=0,last_h=0;
    string name;
    Action act(const View& v){
        int h=0;for(const auto &g:v.boards)h+=count(g.begin(),g.end(),hidden);
        if(v.round!=last_round){last_round=v.round;last_turn=-1;quiet=0;}
        if(v.phase==Phase::pile&&last_turn!=v.turn){
            quiet=last_turn==-1||h!=last_h?0:quiet+1;last_h=h;last_turn=v.turn;
        }
        if(quiet<12||v.phase==Phase::opening)return classic(v,name);
        if(v.phase==Phase::pile)return {Kind::draw};
        auto p=policy(name=="v1"?"patient":name);p.guard=false;
        Counts c=v.unseen;++c[v.drawn+2];
        auto m=choose(v.own(),v.opp(),c,v.top(),p,v.closer>=0,true).stock[v.drawn+2];
        return {m.flip?Kind::reject:Kind::exchange,m.slot};
    }
};
static void test_legal_matrix(){
    array<Grid,2> boards{
        Grid{empty_slot,empty_slot,empty_slot, 5,hidden,7, hidden,hidden,hidden, 0,1,2},
        Grid{hidden,hidden,hidden, 3,4,hidden, hidden,hidden,hidden, hidden,hidden,hidden}
    };
    Counts unseen=full_counts();
    vector<int> pile{4};
    vector<Event> hist;
    // Observation phase rejects every action kind.
    View obs{boards,unseen,pile,hist,{0,0},0,0,1,-1,50,-99,Phase::observation,0};
    for(Kind k:{Kind::reveal,Kind::take,Kind::draw,Kind::exchange,Kind::reject})
        for(int s:{-1,0,3,4,12})check(!obs.legal({k,s}),"observation rejects all");
    // Opening phase: only reveal on hidden slots.
    View op{boards,unseen,pile,hist,{0,0},0,0,0,-1,50,-99,Phase::opening,0};
    check(op.legal({Kind::reveal,4}),"opening reveal hidden");
    check(!op.legal({Kind::reveal,3}),"opening rejects exposed");
    check(!op.legal({Kind::reveal,0}),"opening rejects empty_slot");
    check(!op.legal({Kind::reveal,-1})&&!op.legal({Kind::reveal,12}),"opening rejects OOB");
    for(Kind k:{Kind::take,Kind::draw,Kind::exchange,Kind::reject})
        check(!op.legal({k,4})&&!op.legal({k,-1}),"opening rejects non-reveal");
    // Pile phase: draw (slot==-1, stock>0) or take on live slot.
    View pl{boards,unseen,pile,hist,{0,0},0,0,1,-1,50,-99,Phase::pile,0};
    check(pl.legal({Kind::draw,-1}),"pile draw with stock");
    check(!pl.legal({Kind::draw,0}),"pile draw with slot rejected");
    check(pl.legal({Kind::take,3})&&pl.legal({Kind::take,4}),"pile take exposed/hidden");
    check(!pl.legal({Kind::take,0}),"pile take empty_slot rejected");
    check(!pl.legal({Kind::take,-1})&&!pl.legal({Kind::take,12}),"pile take OOB rejected");
    for(Kind k:{Kind::reveal,Kind::exchange,Kind::reject})check(!pl.legal({k,4}),"pile rejects wrong kind");
    View pl_empty{boards,unseen,pile,hist,{0,0},0,0,1,-1,0,-99,Phase::pile,0};
    check(!pl_empty.legal({Kind::draw,-1}),"pile draw with stock_size==0 rejected");
    // Drawn phase: exchange on live slot, reject on hidden slot only.
    View dr{boards,unseen,pile,hist,{0,0},0,0,1,-1,49,6,Phase::drawn,0};
    check(dr.legal({Kind::exchange,3})&&dr.legal({Kind::exchange,4}),"drawn exchange live");
    check(!dr.legal({Kind::exchange,0}),"drawn exchange empty_slot rejected");
    check(!dr.legal({Kind::exchange,-1})&&!dr.legal({Kind::exchange,12}),"drawn exchange OOB rejected");
    check(dr.legal({Kind::reject,4}),"drawn reject hidden");
    check(!dr.legal({Kind::reject,3}),"drawn reject exposed rejected");
    check(!dr.legal({Kind::reject,0}),"drawn reject empty_slot rejected");
    check(!dr.legal({Kind::reject,-1})&&!dr.legal({Kind::reject,12}),"drawn reject OOB rejected");
    for(Kind k:{Kind::reveal,Kind::take,Kind::draw})check(!dr.legal({k,4})&&!dr.legal({k,-1}),"drawn rejects wrong kind");
}
static void test_baseline_split(){
    int rounds_checked=0;
    Observers obs;
    obs[0]=[&](const View& v){
        if(v.history.empty())return;
        const auto& e=v.history.back();
        if(e.type!=EventType::score)return;
        array<vector<int>,2> opened;
        for(const auto& ev:v.history)
            if(ev.round==v.round && ev.type==EventType::opening)opened[ev.actor].push_back(ev.slot);
        check(opened[0]==(vector<int>{0,3}),"split opens slots 0 and 3");
        check(opened[1]==(vector<int>{0,1}),"tactical opens slots 0 and 1");
        ++rounds_checked;
    };
    auto r=match(baseline("split"),baseline("tactical"),mix(1760060000ULL),&obs);
    check(r.status==Status::finished && rounds_checked>=2,"baseline split exercised");
}
int main(){
    Audit audit;
    test_legal_matrix();
    test_baseline_split();
    // One bridge sees decisions from both seats, including the public board on each successive turn.
    for(int n=0;n<250;n++)for(int seat=0;seat<2;seat++){
        auto seed=mix(1760010000ULL+n);
        Bridge bridge;
        Bot shared=[&](const View& v){
            bridge.name=v.me==seat?"v1":"patient";
            return bridge.act(v);
        };
        auto r=match(shared,shared,seed);
        auto fm=frozen_match(seed,seat);
        check(r.status==Status::finished&&r.scores==fm.scores&&r.rounds==fm.rounds&&fm.rounds>0,"V1 compatibility");
        ++audit.matched_checks;
    }
    // Exercise all five action kinds, negative clears, post-closure replies and a stock recycle.
    bool saw_recycle=false,saw_clear=false,saw_negative=false,saw_score=false,saw_neg_bury=false;
    array<int,2> terminal_views{};
    for(int n=0;n<48;n++){
        mt19937_64 rng(45912+n);
        Bot varied=[&](const View& v){
            audit.inspect(v);
            if(v.phase==Phase::pile){
                for(const auto& ev:v.history){
                    if(ev.type==EventType::clear){saw_clear=true;if(ev.rank<0)saw_negative=true;}
                    if(ev.type==EventType::score)saw_score=true;
                }
            }
            auto list=v.actions();return list[rng()%list.size()];
        };
        Observers observers;
        for(auto &observe:observers)observe=[&](const View& v){
            check(v.phase==Phase::observation&&v.actions().empty()&&v.drawn==-99,"public observer phase");
            check(v.quiet==history_quiet(v),"observer quiet matches history");
            if(max(v.scores[0],v.scores[1])>=100){
                check(v.history.back().type==EventType::score,"terminal public result");
                ++terminal_views[v.me];
            }
        };
        auto outcome=match(varied,varied,mix(1760020000ULL+n),&observers);
        check(outcome.status==Status::finished,"random match finishes");
    }
    check(terminal_views[0]==48&&terminal_views[1]==48,"both seats see the final result");
    // Actively build a negative triple and verify 4-card burial order (old underneath 3 cleared cards).
    for(int n=0;n<64&&!saw_neg_bury;n++){
        Bot seek=[](const View& v)->Action{
            if(v.phase==Phase::opening)return classic(v,"patient");
            int x=v.phase==Phase::drawn?v.drawn:v.top();
            if(x<0){
                int best=-1,value=-1;
                for(int k=0;k<12;k++){
                    if(v.own()[k]==x||v.own()[k]==empty_slot)continue;
                    int c=k-k%3,similar=0;
                    for(int j=c;j<c+3;j++)similar+=v.own()[j]==x;
                    if(similar>value){value=similar;best=k;}
                }
                if(best>=0)return {v.phase==Phase::pile?Kind::take:Kind::exchange,best};
            }
            if(v.phase==Phase::pile)return {Kind::draw};
            for(int k=0;k<12;k++)if(v.own()[k]==hidden)return {Kind::reject,k};
            throw logic_error("responder lacks a hidden slot");
        };
        Observers obs;obs[0]=[&](const View& v){
            const auto& e=v.history.back();
            if(e.type==EventType::clear&&e.rank<0){
                saw_negative=true;auto p=v.discards.end();
                check(v.discards.size()>=4&&p[-1]==e.rank&&p[-2]==e.rank&&p[-3]==e.rank,"negative bury order");
                if(v.history.size()>=2&&v.history[v.history.size()-2].type==EventType::move){
                    const auto& mv=v.history[v.history.size()-2];
                    int under=mv.kind==Kind::reject?mv.rank:mv.old;
                    check(p[-4]==under,"4-card burial order: old under cleared triple");
                    saw_neg_bury=true;
                }
            }
        };
        match(seek,seek,mix(1760040000ULL+n),&obs);
    }
    check(saw_negative&&saw_neg_bury,"negative clear & 4-card burial exercised");
    // Scoring rules: closer tie-doubling, <=0 non-doubling, and final-reveal clears (incl. negatives).
    bool saw_tie_double=false,saw_nonpos_no_double=false,saw_final_clear=false,saw_final_neg_clear=false;
    auto verify_round_score=[&](const View& v){
        if(v.history.empty()||v.history.back().type!=EventType::score)return;
        const auto& sc=v.history.back();
        array<int,2> raw{};
        for(int s=0;s<2;s++)for(int x:v.boards[s])if(x!=empty_slot)raw[s]+=x;
        int c=sc.actor;
        array<int,2> exp=raw;
        if(raw[c]>0 && raw[c]>=raw[1-c])exp[c]*=2;
        check(sc.points==exp,"round score doubling rule");
        if(raw[c]>0 && raw[c]==raw[1-c])saw_tie_double=true;
        if(raw[c]<=0 && raw[c]>=raw[1-c])saw_nonpos_no_double=true;
        bool flipped=false;
        for(const auto& ev:v.history){
            if(ev.round!=v.round)continue;
            if(ev.type==EventType::final_flip)flipped=true;
            if(flipped && ev.type==EventType::clear){
                saw_final_clear=true;
                if(ev.rank<0)saw_final_neg_clear=true;
            }
        }
    };
    // Closer tie-doubling and positive final-reveal clears from normal fast/patient matches.
    for(int n=0;n<300&&(!saw_tie_double||!saw_final_clear);n++){
        Observers obs;obs[0]=verify_round_score;
        match(baseline("fast"),baseline("patient"),mix(1760070000ULL+n),&obs);
    }
    check(saw_tie_double,"closer tie-doubling exercised");
    check(saw_final_clear,"final-reveal clear exercised");
    // Negative final-reveal clear: seat 0 closes fast while seat 1 builds (-1/-2, -1/-2, ?) pairs and leaves ? untouched.
    Bot fast_close=[](const View& v)->Action{
        if(v.phase==Phase::opening)return classic(v,"patient");
        if(v.phase==Phase::pile)return {Kind::draw};
        for(int k=0;k<12;k++)if(v.own()[k]==hidden)return {Kind::reject,k};
        return v.actions().front();
    };
    Bot neg_pair_wait=[](const View& v)->Action{
        if(v.phase==Phase::opening)return classic(v,"patient");
        int x=v.phase==Phase::drawn?v.drawn:v.top();
        if(x<0){
            // Place x into a column that has 0 or 1 copy of x and at least 1 hidden card, keeping 1 hidden for final reveal.
            for(int col=0;col<12;col+=3){
                int cnt=(v.own()[col]==x)+(v.own()[col+1]==x)+(v.own()[col+2]==x);
                int hid=(v.own()[col]==hidden)+(v.own()[col+1]==hidden)+(v.own()[col+2]==hidden);
                if(cnt==1 && hid>=1){
                    for(int j=0;j<3;j++)if(v.own()[col+j]!=x && (v.own()[col+j]!=hidden||hid>=2))
                        return {v.phase==Phase::pile?Kind::take:Kind::exchange,col+j};
                }
            }
            for(int col=0;col<12;col+=3){
                int cnt=(v.own()[col]==x)+(v.own()[col+1]==x)+(v.own()[col+2]==x);
                int hid=(v.own()[col]==hidden)+(v.own()[col+1]==hidden)+(v.own()[col+2]==hidden);
                if(cnt==0 && hid>=1){
                    for(int j=0;j<3;j++)if(v.own()[col+j]>=0 && v.own()[col+j]!=empty_slot && (v.own()[col+j]!=hidden||hid>=2))
                        return {v.phase==Phase::pile?Kind::take:Kind::exchange,col+j};
                }
            }
        }
        if(v.phase==Phase::pile)return {Kind::draw};
        for(int k=0;k<12;k++)if(v.own()[k]<hidden && v.own()[k]>=0)return {Kind::exchange,k};
        return v.actions().front();
    };
    for(int n=0;n<200&&!saw_final_neg_clear;n++){
        Observers obs;obs[0]=verify_round_score;
        match(fast_close,neg_pair_wait,mix(1760080000ULL+n),&obs);
    }
    check(saw_final_neg_clear,"negative final-reveal clear exercised");
    // Clear all 4 columns (raw score == 0) + <=0 closer non-doubling.
    bool saw_all_4_cleared=false;
    Bot clear_all_four=[](const View& v)->Action{
        if(v.phase==Phase::opening)return classic(v,"patient");
        int x=v.phase==Phase::drawn?v.drawn:v.top();
        // Complete a triple first (even on last hidden slot).
        for(int col=0;col<12;col+=3){
            if(v.own()[col]==empty_slot)continue;
            int cnt=(v.own()[col]==x)+(v.own()[col+1]==x)+(v.own()[col+2]==x);
            if(cnt==2){
                for(int j=0;j<3;j++)if(v.own()[col+j]!=x)
                    return {v.phase==Phase::pile?Kind::take:Kind::exchange,col+j};
            }
        }
        // Build a pair in any live column containing 1 copy of x, avoiding closing early.
        int h=count(v.own().begin(),v.own().end(),hidden);
        for(int col=0;col<12;col+=3){
            if(v.own()[col]==empty_slot)continue;
            int cnt=(v.own()[col]==x)+(v.own()[col+1]==x)+(v.own()[col+2]==x);
            if(cnt==1){
                for(int j=0;j<3;j++)if(v.own()[col+j]!=x && (v.own()[col+j]!=hidden||h>1))
                    return {v.phase==Phase::pile?Kind::take:Kind::exchange,col+j};
            }
        }
        // Seed an empty-of-rank column only if no exposed card yet.
        if(v.phase==Phase::pile)return {Kind::draw};
        // Avoid closing until all 4 columns are cleared; replace a non-paired exposed card if h==1.
        for(int k=0;k<12;k++){
            int c=k-k%3,u=v.own()[k];
            if(u==empty_slot||u==hidden)continue;
            int cnt=(v.own()[c]==u)+(v.own()[c+1]==u)+(v.own()[c+2]==u);
            if(cnt==1)return {Kind::exchange,k};
        }
        for(int k=0;k<12;k++)if(v.own()[k]==hidden && h>1)return {Kind::reject,k};
        for(int k=0;k<12;k++)if(v.own()[k]<hidden)return {Kind::exchange,k};
        return v.actions().front();
    };
    Bot low_staller=[](const View& v)->Action{
        if(v.phase==Phase::opening)return classic(v,"patient");
        int x=v.phase==Phase::drawn?v.drawn:v.top();
        int h=count(v.own().begin(),v.own().end(),hidden);
        if(x<=0){
            int best=-1,hi=-3;
            for(int k=0;k<12;k++){
                int u=v.own()[k];
                if(u==empty_slot||(u==hidden&&h<=1))continue;
                int score=u==hidden?5:u;
                if(score>hi&&score>x){hi=score;best=k;}
            }
            if(best>=0)return {v.phase==Phase::pile?Kind::take:Kind::exchange,best};
        }
        if(v.phase==Phase::pile)return {Kind::draw};
        if(h>1 && v.turn%15==0){for(int k=0;k<12;k++)if(v.own()[k]==hidden)return {Kind::reject,k};}
        for(int k=0;k<12;k++)if(v.own()[k]<hidden&&v.own()[k]>0)return {Kind::exchange,k};
        for(int k=0;k<12;k++)if(v.own()[k]<hidden)return {Kind::exchange,k};
        return v.actions().front();
    };
    for(int n=0;n<64&&(!saw_all_4_cleared||!saw_nonpos_no_double);n++){
        Observers obs;
        obs[0]=[&](const View& v){
            verify_round_score(v);
            if(!v.history.empty()&&v.history.back().type==EventType::score){
                for(int s=0;s<2;s++)
                    if(all_of(v.boards[s].begin(),v.boards[s].end(),[](int x){return x==empty_slot;}))
                        saw_all_4_cleared=true;
            }
        };
        match(clear_all_four,low_staller,mix(1760090000ULL+n),&obs,Limits{512,8});
    }
    check(saw_all_4_cleared,"clearing all 4 columns exercised");
    check(saw_nonpos_no_double,"<=0 closer non-doubling exercised");
    // At each simultaneous opening the other seat has exactly the same number of exposed cards.
    Bot opening_check=[](const View& v){
        if(v.phase==Phase::opening){
            int mine=count(v.own().begin(),v.own().end(),hidden);
            int theirs=count(v.opp().begin(),v.opp().end(),hidden);
            check(mine==theirs&&(mine==11||mine==12),"simultaneous opening information");
            return Action{Kind::reveal,mine==12?11:3};
        }
        return classic(v,"v1");
    };
    match(opening_check,opening_check,1760050000);
    Bot slow=[&](const View& v)->Action{
        audit.inspect(v);
        if(v.phase==Phase::opening)return classic(v,"patient");
        for(const auto &e:v.history)if(e.type==EventType::recycle)saw_recycle=true;
        if(v.phase==Phase::pile)return {Kind::draw};
        bool reveal_now=v.turn%25==0;
        for(int k=0;k<12;k++)if(v.own()[k]!=empty_slot&&(v.own()[k]==hidden)==reveal_now)
            return reveal_now?Action{Kind::reject,k}:Action{Kind::exchange,k};
        return v.actions().front();
    };
    match(slow,slow,1760030000);
    Bot loop=[](const View& v)->Action{
        if(v.phase==Phase::opening)return classic(v,"patient");
        return {Kind::take,0};
    };
    check(match(loop,loop,4).status==Status::stalled_round,"stall detection");
    auto sm=match(baseline("patient"),baseline("patient"),mix(1760100000ULL),nullptr,Limits{96,1});
    check(sm.status==Status::stalled_match&&sm.rounds==1&&max(sm.scores[0],sm.scores[1])<100,"stalled_match detection");
    bool threw=false;try{match([](const View&){return Action{Kind::take,12};},loop,1);}
    catch(const runtime_error&){threw=true;}
    check(threw,"illegal input");check(saw_recycle&&saw_clear&&saw_score&&audit.finals>0,"event coverage");
    cout<<"v1_exact_match_score_checks="<<audit.matched_checks<<" public_decisions_checked="<<audit.choices
        <<" recycle="<<saw_recycle<<" clear="<<saw_clear<<" negative_clear="<<saw_negative
        <<" neg_bury="<<saw_neg_bury<<" tie_double="<<saw_tie_double<<" nonpos_no_double="<<saw_nonpos_no_double
        <<" final_clear="<<saw_final_clear<<" final_neg_clear="<<saw_final_neg_clear
        <<" all4="<<saw_all_4_cleared<<" final_actions="<<audit.finals<<"\n";
}
