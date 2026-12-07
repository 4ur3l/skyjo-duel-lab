// Compile as a separate executable; reuse the baseline public-information policies.
#define main skyjo_original_cli
#include "simulator.cpp"
#undef main
#include <fstream>
#include <iomanip>
#include <numeric>
#include <sstream>

struct RoundState {
    array<Grid,2> g, face;
    vector<int> stock, pile;
    Counts unseen=full_counts();
    int side=0, closer=-1, quiet=0;
    bool done=false;
};
const array<Policy,2> profiles{policy("patient"),policy("mirror")};

int popcard(vector<int>& deck) {
    if(deck.empty()) throw runtime_error("exhausted pile");
    int x=deck.back(); deck.pop_back(); return x;
}
void uncover(RoundState& r,int s,int k) {
    if(r.g[s][k]!=hidden) return;
    int x=r.face[s][k]; r.g[s][k]=x;
    if(--r.unseen[x+2]<0) throw runtime_error("inconsistent hidden card");
}
void clear_column(RoundState& r,int s,int col) {
    Grid& g=r.g[s];
    if(g[col]==empty_slot || g[col]==hidden || g[col]!=g[col+1] || g[col]!=g[col+2]) return;
    for(int k=col;k<col+3;k++) { r.pile.push_back(g[k]); g[k]=empty_slot; }
}
vector<int> pool(const Counts& counts) {
    vector<int> v;
    for(int i=0;i<15;i++) for(int k=0;k<counts[i];k++) v.push_back(i-2);
    return v;
}
RoundState start_round(uint64_t seed,int starter) {
    RoundState r; r.stock=pool(r.unseen);
    mt19937_64 rng(seed); shuffle(r.stock.begin(),r.stock.end(),rng);
    for(int s=0;s<2;s++) {
        r.g[s].fill(hidden);
        for(int &x:r.face[s]) x=popcard(r.stock);
        uncover(r,s,0); uncover(r,s,1);
    }
    int a=r.g[0][0]+r.g[0][1], b=r.g[1][0]+r.g[1][1];
    r.side=starter>=0?starter:(a==b?int(rng()%2):int(b>a));
    int top=popcard(r.stock); r.pile.push_back(top); r.unseen[top+2]--;
    return r;
}
// Reconstruct a new world from public information only; replace every unknown
// location and its order, leaving the discard history intact.
RoundState fresh_world(const RoundState& pub,uint64_t seed) {
    RoundState r=pub;
    vector<int> v=pool(r.unseen);
    mt19937_64 rng(seed); shuffle(v.begin(),v.end(),rng);
    for(int s=0;s<2;s++) for(int k=0;k<12;k++)
        if(r.g[s][k]==hidden) r.face[s][k]=popcard(v);
    if(v.size()!=r.stock.size()) throw runtime_error("unseen/stock discrepancy");
    r.stock=std::move(v); return r;
}
void play(RoundState& r,bool discard,int slot,bool flip) {
    int s=r.side;
    int x=discard?popcard(r.pile):popcard(r.stock);
    if(!discard && --r.unseen[x+2]<0) throw runtime_error("inconsistent stock");
    r.quiet=(r.g[s][slot]==hidden)?0:r.quiet+1;
    uncover(r,s,slot);
    if(flip) r.pile.push_back(x);
    else {r.pile.push_back(r.g[s][slot]);r.g[s][slot]=x;}
    clear_column(r,s,slot-slot%3);
    if(r.closer>=0) r.done=true;
    else if(count(r.g[s].begin(),r.g[s].end(),hidden)==0) r.closer=s;
    r.side=1-s;
}
void act(RoundState& r,bool draw_only=false) {
    if(r.stock.empty()) throw runtime_error("unmodelled stock recycle");
    Policy p=profiles[r.side]; if(r.quiet>=12) p.guard=false;
    auto c=choose(r.g[r.side],r.g[1-r.side],r.unseen,r.pile.back(),p,
                  r.closer>=0,draw_only || r.quiet>=12);
    int x=c.take_discard?r.pile.back():r.stock.back();
    Move m=c.stock[x+2]; play(r,c.take_discard,m.slot,m.flip);
}
array<int,2> round_points(RoundState& r) {
    if(!r.done) throw runtime_error("unfinished round");
    array<int,2> pts{};
    for(int s=0;s<2;s++) {
        for(int k=0;k<12;k++) uncover(r,s,k);
        for(int k=0;k<12;k+=3) clear_column(r,s,k);
        for(int x:r.g[s]) if(x!=empty_slot) pts[s]+=x;
    }
    if(pts[r.closer]>0 && pts[r.closer]>=pts[1-r.closer]) pts[r.closer]*=2;
    return pts;
}
double mean_hidden(const Counts& counts) {
    double sum=0;int n=0;
    for(int i=0;i<15;i++){n+=counts[i];sum+=(i-2)*counts[i];}
    return sum/n;
}
double estimate(int x,double mean) {return x==hidden?mean:x;}
double total(const Grid& g,double mean) {
    double result=0;for(int x:g) if(x!=empty_slot) result+=estimate(x,mean);
    return result;
}
int third_slot(const Grid& g,int v,double mean) {
    int slot=-1; double best=-1e6;
    for(int k=0;k<12;k++) {
        int col=k-k%3;
        if(g[col+(k%3+1)%3]!=v || g[col+(k%3+2)%3]!=v) continue;
        double gain=estimate(g[k],mean);
        if(gain>best) {best=gain;slot=k;}
    }
    return slot;
}
const array<string,8> strata{"close-ahead","close-at-risk","mirror-own-third-higher",
    "mirror-similar-thirds","mirror-other-third-higher","bury-opponent-target",
    "uncontested-low","uncontested-high"};
struct Opportunity {
    int slot=-1, other=-1, alternative=-1, stratum=-1, baseline=-1;
    double gap=0, close_margin=0;
};
Opportunity inspect(const RoundState& r) {
    Opportunity o;
    if(r.side!=0 || r.closer>=0 || r.pile.back()<=0 || r.quiet>=12) return o;
    int v=r.pile.back();double mu=mean_hidden(r.unseen);
    const auto &g=r.g[0], &opp=r.g[1];
    o.slot=third_slot(g,v,mu); if(o.slot<0) return o;
    o.other=third_slot(opp,v,mu);
    double own=estimate(g[o.slot],mu);
    double other=o.other<0?0:estimate(opp[o.other],mu);
    o.gap=own-other;
    o.close_margin=total(opp,mu)-max(5.0,o.other<0?0.0:2*v+other)
                  -(total(g,mu)-2*v-own);
    bool closes=g[o.slot]==hidden && count(g.begin(),g.end(),hidden)==1;
    if(closes) o.stratum=o.close_margin>0?0:1;
    else if(o.other>=0) o.stratum=o.gap>=3?2:(o.gap<=-3?4:3);
    else if(has_pair(opp,g[o.slot])) o.stratum=5;
    else o.stratum=v<=3?6:7;
    // A third branch spends the visible discard elsewhere. Preserve the original
    // pair and maximize the expected value displaced outside that column.
    double best=-1e6;
    for(int k=0;k<12;k++) {
        if(k/3==o.slot/3 || g[k]==empty_slot) continue;
        int col=k-k%3;
        if(g[col+(k%3+1)%3]==v && g[col+(k%3+2)%3]==v) continue;
        double score=estimate(g[k],mu);
        if(score>best) {best=score;o.alternative=k;}
    }
    return o;
}
struct Snap {
    RoundState r; Opportunity o; array<int,2> scores; int match_id=0, round=0, turn=0;
};
using Samples=array<vector<Snap>,8>;
struct CountLog {
    long long hero_turns=0, eligible_turns=0, matches=0, rounds=0;
    array<int,8> opportunities{}, matches_with{}, accepted{};
};
Samples collect(uint64_t seed,int games,int quota,CountLog& logs) {
    Samples result; mt19937_64 selection(mix(seed));
    for(int game=0;game<games;game++) {
        array<int,8> found{}; array<Snap,8> representative;
        array<int,2> scores{};int starter=-1;
        for(int rd=0;max(scores[0],scores[1])<100;rd++) {
            RoundState r=start_round(mix(mix(seed+game)+rd),starter); logs.rounds++;
            for(int t=0;!r.done;t++) {
                if(r.side==0 && r.closer<0) logs.hero_turns++;
                Opportunity o=inspect(r);
                if(o.slot>=0) {
                    int z=o.stratum; logs.eligible_turns++; logs.opportunities[z]++;
                    if(uniform_int_distribution<int>(1,++found[z])(selection)==1) {
                        auto move=choose(r.g[0],r.g[1],r.unseen,r.pile.back(),profiles[0],false,false);
                        o.baseline=move.take_discard?(move.stock[r.pile.back()+2].slot==o.slot?1:2):0;
                        representative[z]={r,o,scores,game,rd,t};
                    }
                }
                act(r);
            }
            starter=r.closer; auto p=round_points(r);
            for(int s=0;s<2;s++) scores[s]+=p[s];
        }
        logs.matches++;
        for(int z=0;z<8;z++) if(found[z]) {
            int k=++logs.matches_with[z];
            if(k<=quota) result[z].push_back(std::move(representative[z]));
            else {
                int pick=uniform_int_distribution<int>(0,k-1)(selection);
                if(pick<quota) result[z][pick]=std::move(representative[z]);
            }
        }
    }
    for(int z=0;z<8;z++) logs.accepted[z]=result[z].size();
    return result;
}
struct Result {double win; int gap;};
Result finish(RoundState r,array<int,2> scores,uint64_t future_seed) {
    int gap=0;
    for(int rd=0;;rd++) {
        while(!r.done) act(r);
        auto p=round_points(r);
        if(rd==0) gap=p[1]-p[0];
        for(int s=0;s<2;s++) scores[s]+=p[s];
        if(max(scores[0],scores[1])>=100) break;
        r=start_round(mix(future_seed+rd),r.closer);
    }
    return {scores[0]<scores[1]?1.0:(scores[0]==scores[1]?0.5:0.0),gap};
}
string print_grid(const Grid& g) {
    ostringstream out;
    for(int i=0;i<12;i++) {
        if(i) out<<(i%3?' ':'/');
        if(g[i]==hidden) out<<'?'; else if(g[i]==empty_slot) out<<'.'; else out<<g[i];
    }
    return out.str();
}
string public_counts(const Counts& c) {
    ostringstream out;
    for(int i=0;i<15;i++) {if(i)out<<' ';out<<c[i];}
    return out.str();
}
struct Difference {
    double sum=0,squares=0;int n=0;
    void add(double x){sum+=x;squares+=x*x;n++;}
    double mean() const{return sum/n;}
    double se() const{return sqrt(max(0.,squares-sum*sum/n)/(n*(n-1.)));}
};
#ifndef SKYJO_REPLAY_LIBRARY
int main(int argc,char**argv) {
    if(argc!=6 && argc!=7) {cerr<<"replay split source_seed source_matches quota_per_stratum worlds_per_position [example_ids_file]\n";return 2;}
    string split=argv[1];uint64_t seed=stoull(argv[2]);
    int games=stoi(argv[3]),quota=stoi(argv[4]),reps=stoi(argv[5]);
    vector<array<int,3>> example_ids;
    if(argc==7) {
        ifstream input(argv[6]); array<int,3> id;
        while(input>>id[0]>>id[1]>>id[2]) example_ids.push_back(id);
        if(example_ids.empty()) throw runtime_error("missing example position IDs");
    }
    CountLog logs;auto states=collect(seed,games,quota,logs);
    string prefix="replay-"+split;
    ofstream counts(prefix+"-counts.csv"),positions(prefix+"-states.csv");
    counts<<"stratum,source_matches,source_rounds,hero_nonfinal_turns,all_eligible_turns,opportunities,matches_with,sampled_positions\n";
    positions<<"stratum,match,round,turn,own_total,opponent_total,rank,own_column,own_third,opponent_third,own_hidden,opponent_hidden,close_margin,baseline_action,other_swap_slot,own_grid,opponent_grid,unseen_counts,discard_pile_size,stock_size,quiet,worlds,clear_share,draw_share,other_swap_share,delta_clear_draw,se_clear_draw,round_gap_clear_minus_draw,delta_clear_other,se_clear_other\n";
    positions<<setprecision(10);
    for(int z=0;z<8;z++) {
        counts<<strata[z]<<','<<logs.matches<<','<<logs.rounds<<','<<logs.hero_turns<<','<<logs.eligible_turns<<','<<logs.opportunities[z]<<','<<logs.matches_with[z]<<','<<logs.accepted[z]<<'\n';
        for(const auto& p:states[z]) {
            array<int,3> key{p.match_id,p.round,p.turn};
            if(!example_ids.empty() && find(example_ids.begin(),example_ids.end(),key)==example_ids.end()) continue;
            Difference diff,other,roundgap;
            double wc=0,wd=0,ws=0;
            for(int rep=0;rep<reps;rep++) {
                uint64_t id=mix(seed^mix(p.match_id*1000ULL+p.round)^mix(100000ULL*p.turn+rep));
                if(!example_ids.empty()) id=mix(id^UINT64_C(0xd1299c64238e7415));
                auto base=fresh_world(p.r,mix(id)); uint64_t future=mix(~id);
                auto c=base;play(c,true,p.o.slot,false);auto cr=finish(std::move(c),p.scores,future);
                auto d=base;act(d,true);auto dr=finish(std::move(d),p.scores,future);
                diff.add(cr.win-dr.win);roundgap.add(cr.gap-dr.gap);wc+=cr.win;wd+=dr.win;
                if(p.o.alternative>=0) {
                    play(base,true,p.o.alternative,false);auto sr=finish(std::move(base),p.scores,future);
                    other.add(cr.win-sr.win);ws+=sr.win;
                }
            }
            const auto &g=p.r.g[0], &opp=p.r.g[1];auto o=p.o;
            positions<<strata[z]<<','<<p.match_id<<','<<p.round<<','<<p.turn<<','<<p.scores[0]<<','<<p.scores[1]<<','<<p.r.pile.back()<<','<<o.slot/3<<','<<g[o.slot]<<','<<(o.other<0?-99:opp[o.other])<<','<<count(g.begin(),g.end(),hidden)<<','<<count(opp.begin(),opp.end(),hidden)<<','<<o.close_margin<<','<<o.baseline<<','<<o.alternative<<','<<print_grid(g)<<','<<print_grid(opp)<<','<<public_counts(p.r.unseen)<<','<<p.r.pile.size()<<','<<p.r.stock.size()<<','<<p.r.quiet<<','<<reps<<','<<wc/reps<<','<<wd/reps<<',';
            if(other.n)positions<<ws/reps;
            positions<<','<<diff.mean()<<','<<diff.se()<<','<<roundgap.mean()<<',';
            if(other.n)positions<<other.mean()<<','<<other.se();else positions<<',';
            positions<<'\n';
        }
    }
}

#endif
