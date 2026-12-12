// Compiled inside the original game loop by trace.py. Each hook reads public state.
#include <fstream>
#include <iomanip>
#include <numeric>
#include <sstream>
#include <utility>

namespace {
enum Metric {
    clear_op, shared_clear, bury_op, mirror_op, cheap_break, cheap_hold, best_break,
    buffer_keep, danger_feed, shared_reply, dangerous_reply, bury_reply,
    normal_turn, shared_ahead, shared_behind, shared_equal, clear_uncontested, metric_count
};
const array<string,metric_count> names={
    "clear_visible_offer","clear_shared_offer","bury_needed_rank",
    "build_matching_pair","break_high_pair_with_cheap_offer","retain_high_pairs_with_cheap_offer",
    "break_tied_highest_pair_with_cheap_offer","keep_two_hidden","expose_wanted_rank",
    "redeem_shared_clear","redeem_dangerous_discard","redeem_bury_top","free_normal_turn",
    "shared_own_third_higher","shared_own_third_lower","shared_thirds_equal","clear_uncontested"
};
struct Bin {
    long long numerator=0, denominator=0;
};
struct Ratio {
    long long numerator=0, denominator=0;
    double xx=0, yy=0, xy=0;
    void update(Bin b) {
        double x=b.denominator, y=b.numerator;
        numerator+=b.numerator; denominator+=b.denominator;
        xx+=x*x; yy+=y*y; xy+=x*y;
    }
    double margin(int pairs) const {
        double r=double(numerator)/denominator;
        double residual=max(0.0,yy-2*r*xy+r*r*xx);
        return 1.96*sqrt(residual*pairs/(pairs-1.0))/denominator;
    }
};
template<class Range> string joined(const Range &values) {
    ostringstream out;
    bool first=true;
    for(auto v:values) {
        if(!first) out<<' ';
        out<<v;
        first=false;
    }
    return out.str();
}
int contacts(const Grid &g,int k,int rank) {
    int c=k-k%3;
    return (g[c+(k%3+1)%3]==rank)+(g[c+(k%3+2)%3]==rank);
}

// Unique visible third in a column of two target cards, or hidden if uncertain/ambiguous.
int visible_third(const Grid &g,int rank) {
    int answer=hidden, pairs=0;
    for(int k=0;k<12;k++) if(g[k]!=rank && contacts(g,k,rank)==2) {
        pairs++;
        answer=g[k];
    }
    return pairs==1?answer:hidden;
}

struct Observer {
    array<string,2> player;
    array<array<Bin,metric_count>,2> block{};
    array<array<Ratio,metric_count>,2> aggregate{};
    array<array<int,metric_count>,2> samples{};
    ofstream sample,endgames;
    int endgame_count=0, seat=0, actor=0, round=0, turn=0, top=0;
    int own_total=0, opponent_total=0, stock_size=0;
    uint64_t seed=0;
    bool stopped=false, forced_turn=false, endgame_seen=false;
    long long eligible_endgames=0, eligible_endgame_matches=0;
    array<int,2> cheap_in_match{};
    array<long long,2> matches_with_one{}, matches_with_two{};
    Grid own{}, opponent{};
    Counts unseen{};
    struct Previous {
        bool valid=false, shared=false, danger=false, bury=false;
        int actor=0, offered=0;
        string sample_prefix;
    } previous;

    void record(Metric m,bool result,int side) {
        auto &b=block[side][m];
        b.denominator++;
        b.numerator+=result;
    }
    void before(const Grid &g,const Grid &opp,const Counts &counts,int discard,int score,int their_score,
                bool final,bool forced,int r,int t,int side,int nstock) {
        own=g; opponent=opp; unseen=counts; actor=side; round=r;turn=t;top=discard;
        own_total=score;opponent_total=their_score;stock_size=nstock;
        stopped=forced || final;
        forced_turn=forced;
        if(!final || count(g.begin(),g.end(),hidden)!=1) return;
        int raw=0;
        for(int v:opp) { assert(v!=hidden); if(v!=empty_slot) raw+=v; }
        if(their_score+raw<100) return;
        eligible_endgames++;
        if(endgame_seen) return;
        endgame_seen=true;
        eligible_endgame_matches++;
        if(endgame_count>=1000) return;
        endgames<<player[0]<<'/'<<player[1]<<','<<seed<<','<<seat<<','<<r<<','<<t<<','<<player[side]
            <<','<<score<<','<<their_score<<','<<raw<<','<<joined(g)<<','<<joined(opp)<<','<<top
            <<','<<joined(counts)<<','<<forced<<'\n';
        endgame_count++;
    }
    void after(const Grid &after,bool took,int x,const Move &m,int outgoing) {
        int slot=m.slot,col=slot-slot%3;
        bool cleared=after[col]==empty_slot;
        bool redeem=took && cleared && !m.flip && x==top;
        if(previous.valid) {
            assert(previous.actor!=actor && previous.offered==top && turn>0);
            if(!forced_turn) {
                if(previous.shared) record(shared_reply,redeem,previous.actor);
                if(previous.danger) record(dangerous_reply,redeem,previous.actor);
                if(previous.bury) record(bury_reply,redeem,previous.actor);
            }
            if(!previous.sample_prefix.empty()) {
                sample<<previous.sample_prefix<<','<<player[actor]<<','<<(took?"discard":"stock")
                      <<','<<x<<','<<(m.flip?"flip":"swap")<<','<<slot<<','<<cleared<<','<<redeem<<'\n';
            }
            previous=Previous{};
        }
        if(stopped) return;
        record(normal_turn,true,actor);
        previous={true,false,false,false,actor,outgoing,{}};
        vector<Metric> categories;
        auto eligible=[&](Metric m,bool available,bool action) {
            if(available) {
                record(m,action,actor);
                if(samples[actor][m]<3) categories.push_back(m);
            }
        };
        bool rival=has_pair(opponent,top);
        bool can_clear=has_pair(own,top);
        bool took_clear=took && cleared && !m.flip;
        eligible(clear_op,can_clear,took_clear);
        eligible(shared_clear,can_clear && rival,took_clear);
        eligible(clear_uncontested,can_clear && !rival,took_clear);
        if(can_clear && rival) {
            int mine=visible_third(own,top),theirs=visible_third(opponent,top);
            if(mine!=hidden && theirs!=hidden) {
                Metric difference=shared_equal;
                if(mine>theirs) difference=shared_ahead;
                if(mine<theirs) difference=shared_behind;
                eligible(difference,true,took_clear);
            }
        }
        previous.shared=cleared && has_pair(opponent,outgoing);
        bool bury_available=false,mirror_available=false,high_pair=false,highest_pair=false,kept=true, broke=false;
        int highest=-2;
        for(int v:own) if(v!=hidden && v!=empty_slot) highest=max(highest,v);
        for(int k=0;k<12;k++) {
            int v=own[k];
            if(v==empty_slot) continue;
            int matches=contacts(own,k,top);
            if(top>0 && matches==2 && v!=hidden && has_pair(opponent,v)) bury_available=true;
            if(rival && !can_clear && matches==1 && v!=top) mirror_available=true;
            if(v>=8 && v<=12 && contacts(own,k,v)==1) {
                high_pair=true;
                highest_pair|=(v==highest);
                if(after[k]!=v || contacts(after,k,v)!=1) kept=false;
                if(took && !m.flip && k==slot) broke=true;
            }
        }
        bool did_bury=top>0 && took_clear && has_pair(opponent,own[slot]);
        eligible(bury_op,bury_available,did_bury);
        previous.bury=did_bury;
        bool new_mirror=took && !m.flip && own[slot]!=top && contacts(own,slot,top)==1;
        eligible(mirror_op,mirror_available,new_mirror);
        eligible(cheap_break,top<=2 && high_pair,broke);
        if(top<=2 && high_pair) cheap_in_match[actor]++;
        eligible(cheap_hold,top<=2 && high_pair,kept);
        eligible(best_break,top<=2 && highest_pair,broke && own[slot]==highest);
        int n_hidden=count(own.begin(),own.end(),hidden);
        eligible(buffer_keep,n_hidden==2 && n_hidden+count(own.begin(),own.end(),empty_slot)<12,own[slot]!=hidden);

        bool feed=has_pair(opponent,outgoing);
        previous.danger=feed;
        bool opponent_has_pair=false;
        for(int c=0;c<12;c+=3) for(int k=c;k<c+3;k++) {
            int v=opponent[k];
            if(v>0 && v<=12 && contacts(opponent,k,v)==1) opponent_has_pair=true;
        }
        eligible(danger_feed,opponent_has_pair,feed);
        if(categories.empty()) return;
        // Examples illustrate each opportunity; their selection is not a random sample.
        ostringstream line;
        string labels;
        for(Metric m:categories) { if(!labels.empty()) labels+='|'; labels+=names[m]; samples[actor][m]++; }
        vector<int> clear_slots,bury_slots,mirror_slots,cheap_break_slots;
        for(int k=0;k<12;k++) {
            int v=own[k]; if(v==empty_slot) continue;
            int near=contacts(own,k,top);
            if(top>0 && near==2) {
                clear_slots.push_back(k);
                if(has_pair(opponent,v)) bury_slots.push_back(k);
            }
            if(rival && !can_clear && near==1 && v!=top) mirror_slots.push_back(k);
            if(top<=2 && v>=8 && v<=12 && contacts(own,k,v)==1) cheap_break_slots.push_back(k);
        }
        line<<player[0]<<'/'<<player[1]<<','<<seed<<','<<seat<<','<<round<<','<<turn<<','<<player[actor]
            <<','<<labels<<','<<own_total<<','<<opponent_total<<','<<stock_size<<','<<joined(own)
            <<','<<joined(opponent)<<','<<top<<','<<joined(unseen)<<','<<joined(clear_slots)<<','
            <<joined(bury_slots)<<','<<joined(mirror_slots)<<','<<joined(cheap_break_slots)<<','<<(took?"discard":"stock")<<','<<x
            <<','<<(m.flip?"flip":"swap")<<','<<slot<<','<<outgoing<<','<<cleared;
        previous.sample_prefix=line.str();
    }
    void finish_block() {
        for(int s=0;s<2;s++) for(int m=0;m<metric_count;m++) {
            aggregate[s][m].update(block[s][m]);
            block[s][m]=Bin{};
        }
    }
} observer;

template<class Match> int trace_main(int argc,char **argv,Match run) {
    if(argc!=6) return 2;
    auto &o=observer;
    o.player={argv[1],argv[2]};
    array<Policy,2> p{policy(argv[1]),policy(argv[2])};
    int n=stoi(argv[3]); uint64_t start=stoull(argv[4]);
    string prefix=argv[5];
    o.sample.open(prefix+"-sample.csv");
    o.endgames.open(prefix+"-endgames.csv");
    if(!o.sample || !o.endgames) throw runtime_error("output failed");
    o.sample<<"matchup,seed,seat_a,round,turn,actor,opportunities,own_total,opponent_total,stock_size,own,opponent,top,unseen,clear_slots,bury_slots,mirror_slots,cheap_break_slots,source,incoming,action,slot,outgoing,cleared,reply_actor,reply_source,reply_incoming,reply_action,reply_slot,reply_cleared,reply_redeemed\n";
    o.endgames<<"matchup,seed,seat,round,turn,policy,responder_total,closer_total,closer_raw,own,opponent,top,unseen,prefer_stock\n";
    Stats st;
    long long wins=0,ties=0;
    for(int i=0;i<n;i++) {
        o.seed=start+i;
        for(int seat=0;seat<2;seat++) {
            o.seat=seat;
            o.endgame_seen=false;
            o.cheap_in_match.fill(0);
            auto points=run(p[seat],p[1-seat],mix(o.seed),st,seat);
            assert(!o.previous.valid);
            for(int side=0;side<2;side++) {
                o.matches_with_one[side]+=o.cheap_in_match[side]>=1;
                o.matches_with_two[side]+=o.cheap_in_match[side]>=2;
            }
            wins+=points[seat]<points[1-seat];
            ties+=points[seat]==points[1-seat];
        }
        o.finish_block();
    }
    ofstream rates(prefix+"-rates.csv"),runs(prefix+"-runs.csv");
    rates<<"a,b,actor,metric,opportunities,chosen,rate,paired_95_margin\n";
    rates<<setprecision(9);
    for(int s=0;s<2;s++) for(int m=0;m<metric_count;m++) {
        const Ratio &r=o.aggregate[s][m];
        rates<<o.player[0]<<','<<o.player[1]<<','<<o.player[s]<<','<<names[m]<<','<<r.denominator<<','<<r.numerator<<',';
        if(r.denominator) rates<<double(r.numerator)/r.denominator<<','<<r.margin(n);
        else rates<<',';
        rates<<'\n';
    }
    runs<<"a,b,seed_pairs,first_seed,matches,rounds,turns,forced_stock_turns,recycles,a_wins,ties,endgame_eligible_events,endgame_eligible_matches,endgames_exported,a_high_pair_opportunity_matches,a_repeat_opportunity_matches,b_high_pair_opportunity_matches,b_repeat_opportunity_matches\n"
        <<o.player[0]<<','<<o.player[1]<<','<<n<<','<<start<<','<<2*n<<','<<st.rounds<<','<<st.turns<<','
        <<st.forced_stock<<','<<st.recycles<<','<<wins<<','<<ties<<','<<o.eligible_endgames<<','<<o.eligible_endgame_matches<<','<<o.endgame_count<<','
        <<o.matches_with_one[0]<<','<<o.matches_with_two[0]<<','<<o.matches_with_one[1]<<','<<o.matches_with_two[1]<<'\n';
    return 0;
}
} // namespace
