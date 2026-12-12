// Complete two-player matches with a simplified policy for quiet early/midround decisions.
#define SKYJO_REPLAY_LIBRARY
#include "replay.cpp"

struct Table {
    const char *name;
    int visible_floor, visible_cap, visible_gap;
    int visible_target, stock_target, blind_keep, stock_gap;
};
const vector<Table> tables{
    {"balanced",   3,5,6, 6,6,5,1},
    {"low-only",   0,0,6, 6,6,5,1},
    {"cap-two",    2,2,6, 6,6,5,1},
    {"cap-three",  3,3,6, 6,6,5,1},
    {"cap-four",   4,4,6, 6,6,5,1},
    {"cap-five",   5,5,6, 6,6,5,1},
    {"scaled",     2,6,6, 6,6,5,1},
    {"blind-first",3,5,6, 8,8,5,1},
    {"exposed-first",3,5,6, 4,4,3,1},
    {"picky-stock",3,5,6, 6,6,3,3},
    {"hold-high",  2,3,7, 7,7,3,3},
    {"progress",   3,5,6, 8,8,4,2},
    {"early-blind",3,5,6, 8,6,5,1},
    {"late-blind", 3,5,6, 6,8,5,1},
    {"take-more",  4,8,4, 6,6,5,1}
};
struct Side {
    Policy p;
    bool buffer;
    const Table *table;
};
Side side_for(const string &name) {
    for(const auto &t:tables) if(name==t.name) return {policy("patient"),true,&t};
    if(name=="buffer") return {policy("patient"),true,nullptr};
    return {policy(name),false,nullptr};
}
struct ActivityTotals {
    long long turns=0, normal=0, took=0, tactical_draw=0, swap_high=0, swap_blind=0, flips=0;
};
bool has_column_pair(const Grid &g) {
    for(int col=0;col<12;col+=3) {
        for(int j=0;j<3;j++)
            if(g[col+j]<hidden && g[col+j]==g[col+(j+1)%3]) return true;
    }
    return false;
}
bool matches_exposed(const Grid &g,int value) { return find(g.begin(),g.end(),value)!=g.end(); }
struct Targets { int high_slot=-1, blind_slot=-1, flip_slot=-1, high=-3; };
Targets targets(const Grid &g) {
    Targets t;
    int best_neighbors=-1;
    for(int i=0;i<12;i++) {
        if(g[i]<hidden && g[i]>t.high) { t.high=g[i]; t.high_slot=i; }
        if(g[i]!=hidden) continue;
        if(t.blind_slot<0) t.blind_slot=i;
        int neighbors=0;
        for(int j=i-i%3;j<i-i%3+3;j++) if(g[j]<hidden) neighbors+=max(0,g[j]);
        if(neighbors>best_neighbors) { best_neighbors=neighbors; t.flip_slot=i; }
    }
    return t;
}
void turn(RoundState &r,const Side &actor,ActivityTotals &stats) {
    ensure_stock(r);
    const Grid &g=r.g[r.side], &other=r.g[1-r.side];
    const int top=r.pile.back(), holes=count(g.begin(),g.end(),hidden);
    const int other_holes=count(other.begin(),other.end(),hidden);
    const Counts *recycled=r.recycled?&r.stock_counts:nullptr;
    bool quiet=r.quiet>=12;
    Policy p=actor.p;
    if(quiet) p.guard=false;
    if(actor.buffer && r.closer<0 && !quiet && holes==2 && other_holes>=2) {
        double mu=mean_hidden(r.unseen), own=total(g,mu);
        if(own>0 && own+8>=total(other,mu)) p.tempo=-4;
    }
    stats.turns++;
    if(actor.table && r.closer<0 && !quiet && holes>=3 && other_holes>=3 &&
       !has_column_pair(g) && !has_column_pair(other) && !matches_exposed(g,top)) {
        const Table &t=*actor.table;
        Targets a=targets(g);
        stats.normal++;
        int cutoff=clamp(a.high-t.visible_gap,t.visible_floor,t.visible_cap);
        if(top<=cutoff) {
            stats.took++;
            play(r,true,a.high>=t.visible_target?a.high_slot:a.blind_slot,false);
            return;
        }
        // Source has now been fixed. The revealed stock rank may open a tactical move.
        const int x=r.stock.back();
        if(matches_exposed(g,x)) {
            stats.tactical_draw++;
            auto c=choose(g,other,r.unseen,top,p,false,true,recycled);
            const auto m=c.stock[x+2];
            play(r,false,m.slot,m.flip);
        } else if(a.high>=t.stock_target && x<=a.high-t.stock_gap) {
            stats.swap_high++; play(r,false,a.high_slot,false);
        } else if(x<=t.blind_keep) {
            stats.swap_blind++; play(r,false,a.blind_slot,false);
        } else {
            stats.flips++; play(r,false,a.flip_slot,true);
        }
        return;
    }
    auto c=choose(g,other,r.unseen,top,p,r.closer>=0,quiet,recycled);
    auto m=c.stock[(c.take_discard?top:r.stock.back())+2];
    play(r,c.take_discard,m.slot,m.flip);
}
array<int,2> complete(const Side &actor,const Side &rival,int seat,uint64_t seed,
                      ActivityTotals &stats) {
    array<int,2> scores{};
    int starter=-1;
    ActivityTotals unused;
    array<bool,2> split{seat==0?actor.p.split:rival.p.split, seat==1?actor.p.split:rival.p.split};
    for(int rd=0;max(scores[0],scores[1])<100;rd++) {
        if(rd>=max_rounds) throw runtime_error("round limit");
        RoundState r=start_round(mix(seed+rd),starter,split);
        for(int i=0;!r.done;i++) {
            if(i>=max_turns) throw runtime_error("turn limit");
            ensure_stock(r);
            if(r.side==seat) turn(r,actor,stats);
            else turn(r,rival,unused);
        }
        starter=r.closer;
        auto points=round_points(r);
        for(int s=0;s<2;s++) scores[s]+=points[s];
    }
    return scores;
}
struct Measure {
    double sum=0,squares=0;
    void add(double v) {sum+=v; squares+=v*v;}
    double margin(int n) const {
        return 1.96*sqrt(max(0.,squares-sum*sum/n)/(n*(n-1.)));
    }
};
struct Summary {
    ActivityTotals activity;
    Measure wins,vs_patient,vs_buffer;
};
#ifndef SKYJO_POCKET_LIBRARY
int main(int argc,char **argv) {
    if(argc<5) {cerr<<"usage: pocket-policy RIVAL PAIRS FIRST_SEED all|TABLE [TABLE...]\n"; return 2;}
    const string rival_name=argv[1]; Side rival=side_for(rival_name);
    int n=stoi(argv[2]); if(n<2) return 2;
    uint64_t first=stoull(argv[3]);
    vector<string> names{"patient","buffer"};
    if(string(argv[4])=="all") for(const auto &t:tables) names.push_back(t.name);
    else for(int i=4;i<argc;i++) names.emplace_back(argv[i]);
    vector<Side> actors;
    for(const auto &id:names) actors.push_back(side_for(id));
    vector<Summary> rows(names.size());
    for(int i=0;i<n;i++) {
        uint64_t seed=mix(first+i); double patient=0,buffer=0;
        for(size_t k=0;k<actors.size();k++) {
            double block=0;
            for(int seat=0;seat<2;seat++) {
                auto score=complete(actors[k],rival,seat,seed,rows[k].activity);
                if(k==0 && i<8 && !rival.buffer && !rival.table) {
                    Stats st; Policy a=actors[k].p,b=rival.p;
                    if(score!=match(seat?b:a,seat?a:b,seed,st,seat)) throw runtime_error("parity failed");
                }
                block+=score[0]==score[1]?0.25:score[seat]<score[1-seat]?0.5:0.0;
            }
            if(k==0) patient=block;
            if(k==1) buffer=block;
            auto &row=rows[k]; row.wins.add(block); row.vs_patient.add(block-patient);
            if(k>=1) row.vs_buffer.add(block-buffer);
        }
    }
    cout<<setprecision(10);
    for(size_t k=0;k<rows.size();k++) {
        auto &s=rows[k]; auto &a=s.activity;
        cout<<names[k]<<','<<rival_name<<','<<n<<','<<first<<','<<s.wins.sum/n<<','<<s.wins.margin(n)
            <<','<<s.vs_patient.sum/n<<','<<s.vs_patient.margin(n)<<',';
        if(k) cout<<s.vs_buffer.sum/n<<','<<s.vs_buffer.margin(n);
        else cout<<',';
        cout<<','<<a.turns<<','<<a.normal<<','<<a.took<<','<<a.tactical_draw<<','
            <<a.swap_high<<','<<a.swap_blind<<','<<a.flips<<'\n';
    }
}

#endif
