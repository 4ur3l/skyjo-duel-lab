#pragma once
// Single-translation-unit C++17 simulation API. Frozen v1 public evaluators are reused.
#define SKYJO_META_LIBRARY
#define SKYJO_V2_FROZEN_EVAL
#include "../v1/meta-play.cpp"
#include <functional>

namespace arena {
enum class Phase { opening, pile, drawn, observation };
enum class Kind { reveal, take, draw, exchange, reject };
struct Action {
    Kind kind;
    int slot=-1;
};
enum class EventType { deal, opening, first_player, move, clear, closing, final_flip, score, recycle };
// Move: rank=incoming, old=displaced or flipped card, kind identifies source/action.
// Score: points is each player's scored round. Other events use rank/slot as applicable.
struct Event {
    EventType type;
    int round, actor=-1, slot=-1, rank=-99, old=-99;
    Kind kind=Kind::reveal;
    array<int,2> points{};
};
struct View {
    const array<Grid,2>& boards;     // absolute seat order, 20=hidden, 21=removed
    const Counts& unseen;            // unlocated pool, EXCLUDING any card currently drawn
    const vector<int>& discards;     // bottom to top, all public
    const vector<Event>& history;    // complete match history up to this decision
    array<int,2> scores;             // cumulative, updated in end-of-round observations
    int me,round,turn,closer,stock_size,drawn;
    Phase phase;
    int quiet=0;
    const Grid& own() const {return boards[me];}
    const Grid& opp() const {return boards[1-me];}
    int top() const {return discards.back();}
    bool legal(Action a) const {
        if(phase==Phase::observation)return false;
        if(phase==Phase::pile && a.kind==Kind::draw)return a.slot==-1 && stock_size>0;
        if(a.slot<0 || a.slot>=12 || own()[a.slot]==empty_slot)return false;
        if(phase==Phase::opening)return a.kind==Kind::reveal && own()[a.slot]==hidden;
        if(phase==Phase::pile)return a.kind==Kind::take;
        return a.kind==Kind::exchange || (a.kind==Kind::reject && own()[a.slot]==hidden);
    }
    vector<Action> actions() const {
        vector<Action> all;
        if(legal({Kind::draw}))all.push_back({Kind::draw});
        for(int k=0;k<12;k++)for(Kind t:{Kind::reveal,Kind::take,Kind::exchange,Kind::reject})
            if(legal({t,k}))all.push_back({t,k});
        return all;
    }
};
using Bot=function<Action(const View&)>;
using Observers=array<function<void(const View&)>,2>;
enum class Status { finished, stalled_round, stalled_match };
struct Limits {int quiet_turns=96, rounds=1024;};
struct Outcome {
    Status status;
    array<int,2> scores;
    int rounds;
};
inline Action classic(const View& v, const string& name){
    if(v.phase==Phase::opening){
        if(name!="v1" && policy(name).split){
            if(v.own()[0]==hidden)return {Kind::reveal,0};
            if(v.own()[3]==hidden)return {Kind::reveal,3};
        }
        int k=0;while(v.own()[k]!=hidden)++k;
        return {Kind::reveal,k};
    }
    bool guide=name=="v1", stock=v.phase==Phase::drawn, reply=v.closer>=0;
    const Grid &g=v.own(), &other=v.opp();
    int h=count(g.begin(),g.end(),hidden), o=count(other.begin(),other.end(),hidden);
    int x=stock?v.drawn:v.top();
    if(guide&&!reply&&h>=3&&o>=3){
        auto s=safe_slots(g,other);
        if(s.safe&&ordinary_rank(x,g,other)){
            int target=s.high>=7?s.high_slot:s.blind;
            if(stock)return x<=2?Action{Kind::exchange,target}:Action{Kind::reject,s.flip};
            return x<=1||(x==2&&s.high>=9)?Action{Kind::take,target}:Action{Kind::draw};
        }
    }
    Policy p=policy(guide?"patient":name);
    Counts counts=v.unseen;
    if(stock)++counts[x+2];  // frozen evaluator takes counts BEFORE the draw and conditions internally
    if(guide&&!reply&&h==2&&o>=2){
        double mu=mean_hidden(counts),own=total(g,mu);
        if(own>0&&own+8>=total(other,mu))p.tempo=-4;
    }
    auto c=choose(g,other,counts,v.top(),p,reply,stock);
    if(!stock)return c.take_discard?Action{Kind::take,c.stock[x+2].slot}:Action{Kind::draw};
    auto m=c.stock[x+2];return {m.flip?Kind::reject:Kind::exchange,m.slot};
}
inline Bot baseline(string name){return [name](const View& v){return classic(v,name);};}

inline Outcome match(const Bot& a,const Bot& b,uint64_t seed,const Observers* observers=nullptr, Limits limits={}){
    const Bot* bots[]={&a,&b};
    vector<Event> history; history.reserve(512);
    array<int,2> scores{}; int starter=-1;
    for(int round=0;round<limits.rounds;++round){
        mt19937_64 rng(mix(seed+round));
        auto counts=full_counts();auto stock=pool(counts);
        shuffle(stock.begin(),stock.end(),rng);
        array<Grid,2> boards,faces;
        for(int s=0;s<2;s++){boards[s].fill(hidden);for(int& x:faces[s])x=popcard(stock);}
        vector<int> discards{popcard(stock)}; --counts[discards.back()+2];
        history.push_back({EventType::deal,round,-1,-1,discards.back()});
        int closer=-1,turn_id=0,quiet=0;
        auto broadcast=[&]{
            if(!observers)return;
            for(int me=0;me<2;++me)if((*observers)[me]){
                View view{boards,counts,discards,history,scores,me,round,turn_id,closer,int(stock.size()),-99,Phase::observation,quiet};
                (*observers)[me](view);
            }
        };
        auto ask=[&](int me,Phase phase,int draw=-99){
            View v{boards,counts,discards,history,scores,me,round,turn_id,closer,int(stock.size()),draw,phase,quiet};
            Action action=(*bots[me])(v);
            if(!v.legal(action))throw runtime_error("illegal action at round "+to_string(round)+" turn "+to_string(turn_id));
            return action;
        };
        auto reveal=[&](int s,int k){
            if(boards[s][k]==hidden){
                boards[s][k]=faces[s][k];
                if(--counts[boards[s][k]+2]<0)throw logic_error("invalid unseen count");
            }
            return boards[s][k];
        };
        auto clear=[&](int s,int c){
            int val=boards[s][c];
            if(val>=hidden||val!=boards[s][c+1]||val!=boards[s][c+2])return;
            for(int i=c;i<c+3;i++){discards.push_back(val);boards[s][i]=empty_slot;}
            history.push_back({EventType::clear,round,s,c,val});
        };
        array<int,2> openings{};
        for(int n=0;n<2;++n){
            // Simultaneous choices within each reveal, the first two cards are public before the second choices.
            int k[]={ask(0,Phase::opening).slot,ask(1,Phase::opening).slot};
            for(int s=0;s<2;s++){
                int value=reveal(s,k[s]);openings[s]+=value;
                history.push_back({EventType::opening,round,s,k[s],value});
            }
            broadcast();
        }
        int side=starter>=0?starter:(openings[0]==openings[1]?int(rng()%2):int(openings[1]>openings[0]));
        history.push_back({EventType::first_player,round,side});
        for(;;side=1-side){
            ++turn_id;
            if(stock.empty()){
                int top=popcard(discards);stock.swap(discards);discards.push_back(top);
                for(int rank:stock)++counts[rank+2];
                shuffle(stock.begin(),stock.end(),rng);
                history.push_back({EventType::recycle,round});
            }
            Action move=ask(side,Phase::pile);
            // Public top remains in view while choosing the destination of a stock card.
            bool drew=move.kind==Kind::draw;
            int x=drew?popcard(stock):popcard(discards);
            if(drew){--counts[x+2];move=ask(side,Phase::drawn,x);}
            int k=move.slot;
            bool blind=boards[side][k]==hidden;
            int old=reveal(side,k);
            if(move.kind==Kind::reject)discards.push_back(x);
            else {discards.push_back(old);boards[side][k]=x;}
            history.push_back({EventType::move,round,side,k,x,old,move.kind});
            clear(side,k-k%3);
            quiet=blind?0:quiet+1;
            if(closer>=0){broadcast();break;}
            if(count(boards[side].begin(),boards[side].end(),hidden)==0){
                closer=side;history.push_back({EventType::closing,round,side});
            }
            broadcast();
            if(quiet>=limits.quiet_turns)return {Status::stalled_round,scores,round+1};
        }
        array<int,2> pts{};
        for(int s=0;s<2;s++){
            for(int k=0;k<12;k++)if(boards[s][k]==hidden){
                int value=reveal(s,k);history.push_back({EventType::final_flip,round,s,k,value});
            }
            for(int c=0;c<12;c+=3)clear(s,c);
            for(int x:boards[s])if(x!=empty_slot)pts[s]+=x;
        }
        if(pts[closer]>0 && pts[closer]>=pts[1-closer])pts[closer]*=2;
        history.push_back({EventType::score,round,closer,-1,-99,-99,Kind::reveal,pts});
        for(int s=0;s<2;s++)scores[s]+=pts[s];
        broadcast();
        if(max(scores[0],scores[1])>=100)return {Status::finished,scores,round+1};
        starter=closer;
    }
    return {Status::stalled_match,scores,limits.rounds};
}
struct Results {
    Difference pairs; long long wins=0,ties=0,losses=0,stalls=0;
};
inline Results run(const Bot& hero,const Bot& rival,int n,uint64_t first){
    Results out;
    for(int k=0;k<n;k++){
        double block=0;
        for(int s=0;s<2;s++){
            auto r=s?match(rival,hero,mix(first+k)):match(hero,rival,mix(first+k));
            if(r.status!=Status::finished){++out.stalls;continue;}
            if(r.scores[s]<r.scores[1-s]){++out.wins;block+=1;}
            else if(r.scores[s]==r.scores[1-s]){++out.ties;block+=0.5;}
            else ++out.losses;
        }
        out.pairs.add(block/2);
    }
    return out;
}
}  // namespace arena
