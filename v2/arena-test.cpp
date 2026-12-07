// Deterministic checks on the public contract and on the bridge to frozen V1.
#include "legacy-reference.hpp"
#include <set>
using namespace arena;

static void check(bool ok,const char* label){if(!ok)throw logic_error(label);}
struct Audit {
    int choices=0,finals=0,matched_checks=0;
    set<pair<int,int>> unique;
    void inspect(const View& v){
        ++choices;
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
int main(){
    Audit audit;
    // One bridge sees decisions from both seats, including the public board on each successive turn.
    for(int n=0;n<250;n++)for(int seat=0;seat<2;seat++){
        auto seed=mix(1760010000ULL+n);
        Bridge bridge;
        Bot shared=[&](const View& v){
            bridge.name=v.me==seat?"v1":"patient";
            return bridge.act(v);
        };
        auto r=match(shared,shared,seed);
        check(r.status==Status::finished&&r.scores==frozen_scores(seed,seat),"V1 compatibility");
        ++audit.matched_checks;
    }
    // Exercise all five action kinds, negative clears, post-closure replies and a stock recycle.
    bool saw_recycle=false,saw_clear=false,saw_negative=false,saw_score=false;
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
            if(max(v.scores[0],v.scores[1])>=100){
                check(v.history.back().type==EventType::score,"terminal public result");
                ++terminal_views[v.me];
            }
        };
        auto outcome=match(varied,varied,mix(1760020000ULL+n),&observers);
        check(outcome.status==Status::finished,"random match finishes");
    }
    check(terminal_views[0]==48&&terminal_views[1]==48,"both seats see the final result");
    // Actively build a negative triple and verify that all three negative cards reach the pile.
    for(int n=0;n<64&&!saw_negative;n++){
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
                check(p[-1]==e.rank&&p[-2]==e.rank&&p[-3]==e.rank,"negative bury order");
            }
        };
        match(seek,seek,mix(1760040000ULL+n),&obs);
    }
    check(saw_negative,"negative clear exercised");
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
    bool threw=false;try{match([](const View&){return Action{Kind::take,12};},loop,1);}
    catch(const runtime_error&){threw=true;}
    check(threw,"illegal input");check(saw_recycle&&saw_clear&&saw_score&&audit.finals>0,"event coverage");
    cout<<"v1_exact_match_score_checks="<<audit.matched_checks<<" public_decisions_checked="<<audit.choices
        <<" recycle="<<saw_recycle<<" clear="<<saw_clear<<" negative_clear="<<saw_negative<<" final_actions="<<audit.finals<<"\n";
}
