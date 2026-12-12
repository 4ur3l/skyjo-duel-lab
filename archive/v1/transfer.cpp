// Validate the rule frozen after discovery as a full-match strategy.
#define SKYJO_REPLAY_LIBRARY
#include "replay.cpp"
enum class Timing { original, take, wait, both };
struct TransferResults {
    double wins=0,delta=0,delta_squared=0;
    long long changes=0,rounds=0;
};
Move select_move(RoundState &r,Policy p,Timing timing,bool &take,long long &changes) {
    ensure_stock(r);
    const int side=r.side, top=r.pile.back();
    bool quiet=r.quiet>=12;
    if(quiet) p.guard=false;
    const Counts *recycled=r.recycled?&r.stock_counts:nullptr;
    Choices base=choose(r.g[side],r.g[1-side],r.unseen,top,p,r.closer>=0,quiet,recycled);
    take=base.take_discard;
    if(timing==Timing::original || r.closer>=0 || quiet || !has_pair(r.g[side],top))
        return base.stock[(take?top:r.stock.back())+2];
    // inspect expects the decision maker's public grid in seat zero.
    if(side==1) swap(r.g[0],r.g[1]);
    r.side=0;
    Opportunity o=inspect(r);
    r.side=side;
    if(side==1) swap(r.g[0],r.g[1]);
    bool prefer_draw=o.stratum==1 || o.stratum==4;
    bool prefer_clear=o.stratum==0 || o.stratum==2 || o.stratum>=5;
    // Condition overrides on the baseline clear-vs-draw action so non-clearing swaps are preserved.
    if(prefer_draw && timing!=Timing::take && take && base.stock[top+2].slot==o.slot) {
        take=false; changes++;
        if(r.stock.back()==top) {
            Choices drawn=choose(r.g[side],r.g[1-side],r.unseen,top,p,false,true,recycled);
            return drawn.stock[r.stock.back()+2];
        }
        return base.stock[r.stock.back()+2];
    }
    if(prefer_clear && timing!=Timing::wait && !take) {
        take=true; changes++;
        return {o.slot,false,0};
    }
    return base.stock[(take?top:r.stock.back())+2];
}
double run_game(Policy other,Timing timing,int actor,uint64_t seed,TransferResults &out) {
    array<int,2> score{};
    int closer=-1;
    array<bool,2> split{actor==0?false:other.split, actor==1?false:other.split};
    for(int round=0;max(score[0],score[1])<100;round++) {
        if(round>=max_rounds) throw runtime_error("round limit");
        RoundState r=start_round(mix(seed+round),closer,split);
        for(int turn=0;!r.done;turn++) {
            if(turn>=max_turns) throw runtime_error("turn limit");
            ensure_stock(r);
            bool take=false;
            Move m=select_move(r,r.side==actor?policy("patient"):other,
                               r.side==actor?timing:Timing::original,take,out.changes);
            play(r,take,m.slot,m.flip);
        }
        closer=r.closer;
        auto points=round_points(r);
        for(int s=0;s<2;s++) score[s]+=points[s];
        out.rounds++;
    }
    return score[actor]<score[1-actor]?1.0:score[0]==score[1]?0.5:0.0;
}
int main(int argc,char **argv) {
    if(argc!=4) return 2;
    const int pairs=stoi(argv[2]);
    if(pairs<2) return 2;
    auto other=policy(argv[1]);
    auto first=stoull(argv[3]);
    array<Timing,4> variants{Timing::original,Timing::take,Timing::wait,Timing::both};
    array<TransferResults,4> stats{};
    for(int i=0;i<pairs;i++) {
        double reference=0;
        for(int v=0;v<4;v++) {
            double score=0;
            for(int seat=0;seat<2;seat++) score+=run_game(other,variants[v],seat,mix(first+i),stats[v])/2;
            if(v==0) reference=score;
            double delta=score-reference;
            stats[v].wins+=score;stats[v].delta+=delta;stats[v].delta_squared+=delta*delta;
        }
    }
    const char *names[]={"patient","clear-only","wait-only","combined"};
    for(int v=0;v<4;v++) {
        const auto &s=stats[v]; double avg=s.delta/pairs;
        double se=sqrt(max(0.0,s.delta_squared-pairs*avg*avg)/(pairs*(pairs-1.0)));
        cout<<names[v]<<","<<argv[1]<<","<<pairs<<","<<first<<","<<setprecision(9)
            <<s.wins/pairs<<","<<avg<<","<<1.96*se<<","<<s.changes<<","<<s.rounds<<"\n";
    }
}
