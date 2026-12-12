// Tournament for extending the frozen ordinary-turn table to unrelated-pair boards.
#define SKYJO_POCKET_LIBRARY
#include "pocket-policy.cpp"
enum class Rule{buffer,narrow,wide,pair};
struct Use {long long turns=0,source=0,drawn=0,second=0;};
struct Slots {int high=-3, high_slot=-1, blind=-1, flip=-1; bool safe=false;};
Slots safe_slots(const Grid& g,const Grid& other,int min_target=7) {
    Slots s;
    for(int x:g)if(x<hidden)s.high=max(s.high,x);
    int neighbors=-1;
    for(int k=0;k<12;k++) {
        int c=k-k%3,v=g[k],a=g[c+(k%3+1)%3],b=g[c+(k%3+2)%3];
        if(v==hidden && (a!=b || a==hidden)){
            if(s.blind<0)s.blind=k;
            int sum=(a<hidden?max(0,a):0)+(b<hidden?max(0,b):0);
            if(sum>neighbors){neighbors=sum;s.flip=k;}
        }
        if(v==s.high && a!=v && b!=v && !has_pair(other,v) && s.high_slot<0)s.high_slot=k;
    }
#ifdef SKYJO_V2_FROZEN_EVAL
    (void)min_target;
    s.safe=s.blind>=0 && (s.high==-3 || s.high_slot>=0);
#else
    s.safe=s.blind>=0 && (s.high<min_target || s.high_slot>=0);
#endif
    return s;
}
bool ordinary_rank(int x,const Grid& g,const Grid& other) {
    return !matches_exposed(g,x) && !has_pair(other,x);
}
// A second-copy overlay used in one arm. Positive immediate clears, late decisions,
// shown pair breakage and certain feeds are handled by the usual tactical evaluator.
int build_slot(int x,const Grid& g,const Grid& other,double mu) {
    if(x<4 || has_pair(g,x) || has_pair(other,x))return -1;
    int best=-1;double highest=-1e6;
    for(int k=0;k<12;k++){
        int old=g[k];if(old==empty_slot || old==x)continue;
        int c=k-k%3,a=g[c+(k%3+1)%3],b=g[c+(k%3+2)%3];
        if(a!=x && b!=x)continue;
        if(old!=hidden && (has_pair(other,old) || (old>0 && (a==old || b==old))))continue;
        double val=old==hidden?mu:old;
        if(val>highest){highest=val;best=k;}
    }
    return best;
}
const Table wide_default={"wide",2,3,7,7,7,3,3};
void play_wide(RoundState& r,Rule rule,Use& use,const Table &t=wide_default,int stock_ceiling=12) {
    ensure_stock(r);
    const Grid &g=r.g[r.side], &other=r.g[1-r.side];const int top=r.pile.back();
    const Counts *recycled=r.recycled?&r.stock_counts:nullptr;
    use.turns++;
    if(r.closer>=0 || r.quiet>=12 || count(g.begin(),g.end(),hidden)<3 || count(other.begin(),other.end(),hidden)<3){
        ActivityTotals unused;turn(r,side_for("buffer"),unused);return;
    }
    Slots slot=safe_slots(g,other,min(t.visible_target,t.stock_target));
    bool take=false,source_table=slot.safe && ordinary_rank(top,g,other);
    bool forced_draw=false;
    if(rule==Rule::pair){
        int k=build_slot(top,g,other,mean_hidden(r.unseen));
        if(k>=0){
            double cost=top-estimate(g[k],mean_hidden(r.unseen));
            if(cost<=0){use.second++;play(r,true,k,false);return;}
            if(cost>=3){use.second++;forced_draw=true;}
        }
    }
    if(source_table){
        use.source++;
        take=top<=clamp(slot.high-t.visible_gap,t.visible_floor,t.visible_cap);
        if(take){play(r,true,slot.high>=t.visible_target?slot.high_slot:slot.blind,false);return;}
    }
    Choices base;bool have_base=false;
    if(!source_table && !forced_draw){
        base=choose(g,other,r.unseen,top,policy("patient"),false,false,recycled);have_base=true;
        if(base.take_discard){play(r,true,base.stock[top+2].slot,false);return;}
    }
    int x=r.stock.back();  // pile choice above uses public information exclusively
    if(slot.safe && ordinary_rank(x,g,other)){
        use.drawn++;
        if(slot.high>=t.stock_target && x<=stock_ceiling && (x<=slot.high-t.stock_gap || x<=t.blind_keep))play(r,false,slot.high_slot,false);
        else if(x<=t.blind_keep)play(r,false,slot.blind,false);
        else play(r,false,slot.flip,true);
    }else{
        if(!have_base)base=choose(g,other,r.unseen,top,policy("patient"),false,true,recycled);
        auto move=base.stock[x+2];play(r,false,move.slot,move.flip);
    }
}
double game_value(int seat,const Side& rival,Rule rule,uint64_t seed,Use &u,const Table &t=wide_default,int stock_ceiling=12) {
    array<int,2> scores{};int starter=-1;
    ActivityTotals ignored;
    const Side narrow=side_for("hold-high"),buffer=side_for("buffer");
    array<bool,2> split{seat==0?false:rival.p.split, seat==1?false:rival.p.split};
    for(int round=0;max(scores[0],scores[1])<100;round++){
        if(round>=max_rounds)throw runtime_error("round limit");
        auto r=start_round(mix(seed+round),starter,split);
        for(int turn_i=0;!r.done;turn_i++){
            if(turn_i>=max_turns)throw runtime_error("turn limit");
            ensure_stock(r);
            if(r.side!=seat)turn(r,rival,ignored);
            else if(rule==Rule::buffer || rule==Rule::narrow){
                ActivityTotals a;turn(r,rule==Rule::buffer?buffer:narrow,a);
                u.turns+=a.turns;u.source+=a.normal;u.drawn+=a.swap_high+a.swap_blind+a.flips;
            }else play_wide(r,rule,u,t,stock_ceiling);
        }
        starter=r.closer;auto pts=round_points(r);for(int s=0;s<2;s++)scores[s]+=pts[s];
    }
    return scores[0]==scores[1]?0.5:double(scores[seat]<scores[1-seat]);
}
#ifndef SKYJO_META_LIBRARY
int main(int argc,char**argv){
    if(argc!=4)return 2;
    int blocks=stoi(argv[2]);uint64_t first=stoull(argv[3]);Side rival=side_for(argv[1]);
    array<Difference,4> win,vs_buffer,vs_narrow,vs_wide;
    array<Use,4> use{};const char* labels[]={"buffer","narrow","wide","wide+pair"};
    for(int k=0;k<blocks;k++){
        array<double,4> result{};
        for(int i=0;i<4;i++){
            for(int seat=0;seat<2;seat++)result[i]+=0.5*game_value(seat,rival,static_cast<Rule>(i),mix(first+k),use[i]);
            win[i].add(result[i]);
        }
        for(int i=0;i<4;i++){
            vs_buffer[i].add(result[i]-result[0]);vs_narrow[i].add(result[i]-result[1]);vs_wide[i].add(result[i]-result[2]);
        }
    }
    for(int i=0;i<4;i++)cout<<setprecision(8)<<argv[1]<<","<<labels[i]<<","<<blocks<<","<<first<<","<<win[i].mean()<<","<<100*vs_buffer[i].mean()<<","<<196*vs_buffer[i].se()<<","<<100*vs_narrow[i].mean()<<","<<196*vs_narrow[i].se()<<","<<100*vs_wide[i].mean()<<","<<196*vs_wide[i].se()<<","<<use[i].turns<<","<<use[i].source<<","<<use[i].drawn<<","<<use[i].second<<"\n";
}

#endif
