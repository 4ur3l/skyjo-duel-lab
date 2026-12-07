// Classic two-player Skyjo. Build: c++ -std=c++17 -O3 simulator.cpp -o /tmp/skyjo
// Usage: /tmp/skyjo POLICY_A POLICY_B PAIRS SEED
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>
using namespace std;
constexpr int hidden = 20, empty_slot = 21;
using Grid = array<int,12>;
using Counts = array<int,15>;
Counts full_counts() { Counts c; c.fill(10); c[0]=5; c[2]=15; return c; }

struct Policy {
    double tempo = 2.0, pair_weight = 0.27;
    bool guard = true, denial = true, split = false, adaptive = false;
    bool mirror = false, counter = false;
};
Policy policy(const string &name) {
    Policy p;
    if (name=="tactical") return p;
    if (name=="patient") p.tempo=0;
    else if (name=="mirror" || name=="counter" || name=="mirror-counter") {
        p.tempo=0;
        p.mirror=(name!="counter");
        p.counter=(name!="mirror");
    }
    else if (name=="patient-no-guard") { p.tempo=0; p.guard=false; }
    else if (name=="patient-no-pairs") { p.tempo=0; p.pair_weight=0; }
    else if (name=="patient-no-denial") { p.tempo=0; p.denial=false; }
    else if (name=="hold-back") p.tempo=-2;
    else if (name=="brisk") p.tempo=5;
    else if (name=="pair-builder") p.pair_weight=0.55;
    else if (name=="adaptive") p.adaptive=true;
    else if (name=="adaptive-pairs") { p.adaptive=true; p.pair_weight=0.55; }
    else if (name=="no-guard") p.guard=false;
    else if (name=="no-pairs") p.pair_weight=0;
    else if (name=="no-denial") p.denial=false;
    else if (name=="split") p.split=true;
    else if (name=="fast") { p.tempo=14; p.guard=false; p.pair_weight=0; p.denial=false; }
    else if (name=="greedy") { p.tempo=0; p.guard=false; p.pair_weight=0; p.denial=false; }
    else throw runtime_error("unknown policy: "+name);
    return p;
}
struct Board {
    Grid shown, dealt;
    Board() { shown.fill(hidden); }
};
// A grid can hold several pairs of one rank. Exposed triples immediately clear.
bool has_pair(const Grid &g, int rank) {
    if (rank<=0 || rank>12) return false;
    for (int col=0; col<12; col+=3) {
        int matches=(g[col]==rank)+(g[col+1]==rank)+(g[col+2]==rank);
        if (matches==2) return true;
    }
    return false;
}
struct Move { int slot=-1; bool flip=false; double value=-1e9; };
void offer(Move &best, int slot, bool flip, double value) {
    if (value>best.value) best={slot,flip,value};
}
struct Choices {
    array<Move,15> stock;
    bool take_discard;
};
// The decision function receives only public grids, top discard and unseen counts.
Choices choose(const Grid &own, const Grid &opp, const Counts &counts,
               int top, Policy p, bool final_reply, bool prefer_stock) {
    int n=0, sum=0, unknown=count(own.begin(),own.end(),hidden);
    for (int i=0;i<15;i++) { n+=counts[i]; sum+=(i-2)*counts[i]; }
    if (n==0) throw runtime_error("stock unavailable");
    double mean=double(sum)/n;
    auto total=[&](const Grid &g) {
        double s=0;
        for (int x:g) if(x!=empty_slot) s+=(x==hidden?mean:x);
        return s;
    };
    double own_total=total(own), opp_total=total(opp);
    double tempo=final_reply?0:p.tempo;
    if(p.adaptive && !final_reply) tempo=clamp(1.0+0.22*(opp_total-own_total),-2.0,7.0);
    double pair_weight=final_reply?0:p.pair_weight;
    // A public discard that completes the other player's positive pair gives
    // them an immediate option. Discount for the value of their other moves.
    array<double,15> feed{};
    array<double,15> opponent_clear_gain{};
    array<bool,15> opponent_pair{};
    if (p.denial && !final_reply) {
        for (int col=0;col<12;col+=3) for (int j=0;j<3;j++) {
            int a=opp[col+(j+1)%3], b=opp[col+(j+2)%3], old=opp[col+j];
            if(a==b && a!=hidden && a!=empty_slot) {
                double gain=(old==hidden?mean:old)+2*a;
                feed[a+2]=max(feed[a+2],0.7*(gain-4.0));
                opponent_pair[a+2]=true;
                opponent_clear_gain[a+2]=max(opponent_clear_gain[a+2],gain);
            }
        }
    }
    double blind_feed=0;
    for(int i=0;i<15;i++) blind_feed+=counts[i]*feed[i]/n;
    auto close_adjust=[&](bool closes,double after,double reply_gain=5.0) {
        if (!p.guard || !closes || final_reply) return 0.0;
        // The opponent gets a reply. Use a rough 5-point improvement and
        // favor closing when ahead. Limit the penalty for delaying indefinitely.
        double margin=opp_total-reply_gain-after;
        return clamp(0.7*margin,-12.0,8.0)
             - clamp(after,0.0,12.0)*clamp((6-margin)/12.0,0.0,1.0);
    };
    Choices result;
    Move discard;
    for(int k=0;k<12;k++) {
        int old=own[k];
        if(old==empty_slot) continue;
        bool blind=old==hidden, closes=blind && unknown==1;
        int col=k-k%3, a=own[col+(k%3+1)%3], b=own[col+(k%3+2)%3];
        auto pair_value=[&](int v) {
            if(v==hidden || v==empty_slot || v<=0) return 0.0;
            double weight=pair_weight;
            if(p.mirror && !final_reply && opponent_pair[v+2]) weight+=0.50;
            return (v==a || v==b) ? weight*(2*v+mean)*counts[v+2]/10.0 : 0.0;
        };
        double old_pair=pair_value(old);
        auto gain=[&](int x, bool from_stock) {
            double base=blind && from_stock && n>1 ? double(sum-x)/(n-1) : (blind?mean:old);
            bool clear=(a==x && b==x);
            double raw=base-x+(clear?3*x:0);
            // In a cleared column the matching value is the new top discard.
            double cost=clear?feed[x+2]:(blind?blind_feed:feed[old+2]);
            double reply_gain=5.0;
            if(p.counter && clear && x>0 && opponent_pair[x+2]) {
                // A rival can use our top discard to clear on the very next turn.
                // Price their full improvement above the usual four-point alternative.
                cost=max(0.0,opponent_clear_gain[x+2]-4.0);
                reply_gain=max(reply_gain,opponent_clear_gain[x+2]);
            }
            double future=closes?0:pair_weight;
            double pair_change=(!clear && future>0?pair_value(x):0)-old_pair;
            return raw + (blind?tempo:0) + pair_change-cost
                 + close_adjust(closes,own_total-raw,reply_gain);
        };
        offer(discard,k,false,gain(top,false));
        for(int i=0;i<15;i++) {
            if(!counts[i]) continue;
            int x=i-2;
            offer(result.stock[i],k,false,gain(x,true));
            if(!blind) continue;
            // Conditional on the stock card, the hidden cell is a draw from
            // the other n-1 unseen cards. A matching turn-up clears the column.
            double clear_prob=0, raw=0, cost=feed[i];
            if(a==b && a!=hidden && n>1) {
                clear_prob=double(counts[a+2]-(x==a))/(n-1);
                raw=clear_prob*3*a;
                double clear_cost=feed[a+2];
                if(p.counter && a>0 && opponent_pair[a+2])
                    clear_cost=max(0.0,opponent_clear_gain[a+2]-4.0);
                cost+=(clear_cost-cost)*clear_prob;
            }
            double pair_bonus=0;
            if(!closes && a!=b && n>1) {
                if(a!=hidden) pair_bonus+=pair_value(a)*(counts[a+2]-(x==a))/(n-1);
                if(b!=hidden) pair_bonus+=pair_value(b)*(counts[b+2]-(x==b))/(n-1);
            }
            double closing=close_adjust(closes,own_total-raw);
            if(p.counter && closes && clear_prob>0 && a>0 && opponent_pair[a+2]) {
                // Condition on whether the flip completes the shared column.
                double other_mean=double(sum-x)/(n-1);
                double known_sum=own_total-mean;
                double on_clear=close_adjust(true,known_sum-2*a,max(5.0,opponent_clear_gain[a+2]));
                closing=clear_prob*on_clear;
                if(clear_prob<1) {
                    double miss_mean=(other_mean-clear_prob*a)/(1-clear_prob);
                    closing+=(1-clear_prob)*close_adjust(true,known_sum+miss_mean);
                }
            }
            offer(result.stock[i],k,true,tempo+raw+pair_bonus-cost+closing);
        }
    }
    double stock_value=0;
    for (int i=0;i<15;i++) stock_value+=counts[i]*result.stock[i].value/n;
    result.take_discard=!prefer_stock && discard.value>stock_value+1e-9;
    if(result.take_discard) result.stock[top+2]=discard;
    return result;
}
uint64_t mix(uint64_t x) {
    x+=0x9e3779b97f4a7c15ULL;
    x=(x^(x>>30))*0xbf58476d1ce4e5b9ULL;
    x=(x^(x>>27))*0x94d049bb133111ebULL;
    return x^(x>>31);
}
struct MirrorStats {
    long long pairs_formed=0, clears_offered=0, offers_used=0;
};
struct Stats {
    long long rounds=0, turns=0, recycles=0, forced_stock=0;
    bool track_mirrors=false;
    array<MirrorStats,2> mirrors{};
};
array<int,2> match(Policy a, Policy b, uint64_t seed, Stats &stats, int seat_a) {
    array<Policy,2> player{a,b};
    array<int,2> scores{};
    int closer=-1;
    for(int round=0;max(scores[0],scores[1])<100;round++) {
        if(round>1000) throw runtime_error("round limit");
        mt19937_64 rng(mix(seed+round));
        Counts unseen=full_counts();
        vector<int> stock, pile;
        for(int i=0;i<15;i++) for(int j=0;j<unseen[i];j++) stock.push_back(i-2);
        shuffle(stock.begin(),stock.end(),rng);
        auto pop=[](vector<int>& deck) {int x=deck.back();deck.pop_back();return x;};
        Board board[2];
        for(Board &g:board) for(int &v:g.dealt) v=pop(stock);
        auto reveal=[&](int side,int k) {
            int v=board[side].dealt[k];
            assert(board[side].shown[k]==hidden);
            board[side].shown[k]=v;
            assert(unseen[v+2]>0);
            unseen[v+2]--;
        };
        int sums[2]{};
        for(int s=0;s<2;s++) {
            int k=player[s].split?3:1;
            reveal(s,0); reveal(s,k);
            sums[s]=board[s].shown[0]+board[s].shown[k];
        }
        pile.push_back(pop(stock)); unseen[pile.back()+2]--;
        int side=closer<0?(sums[0]==sums[1]?int(rng()%2):int(sums[1]>sums[0])):closer;
        closer=-1;
        auto clear=[&](Grid &g,int col) {
            if(g[col]!=empty_slot && g[col]!=hidden && g[col]==g[col+1] && g[col]==g[col+2]) {
                for(int j=col;j<col+3;j++) {pile.push_back(g[j]);g[j]=empty_slot;}
            }
        };
        int quiet=0;
        int last_offer=empty_slot;
        for(int t=0;;t++,side=1-side) {
            if(t>=2000) throw runtime_error("turn limit");
            stats.turns++;
            if(stock.empty()) {
                int top=pop(pile);stock.swap(pile);pile.push_back(top);
                for(int x:stock) unseen[x+2]++;
                shuffle(stock.begin(),stock.end(),rng); stats.recycles++;
            }
            Grid &g=board[side].shown;
            // A shared policy convention breaks repeated public-card exchanges.
            Policy current=player[side];
            bool prefer_stock=quiet>=12;
            if(prefer_stock) { current.guard=false; stats.forced_stock++; }
            Choices choices=choose(g,board[1-side].shown,unseen,pile.back(),current,closer>=0,prefer_stock);
            int x=choices.take_discard?pop(pile):pop(stock);
            if(!choices.take_discard) { assert(unseen[x+2]>0); unseen[x+2]--; }
            Move m=choices.stock[x+2];
            assert(m.slot>=0 && g[m.slot]!=empty_slot);
            int prior=g[m.slot];
            quiet=(prior==hidden)?0:quiet+1;
            if(g[m.slot]==hidden) reveal(side,m.slot);
            if(m.flip) pile.push_back(x);
            else {pile.push_back(g[m.slot]);g[m.slot]=x;}
            int col=m.slot-m.slot%3;
            if(stats.track_mirrors) {
                int value=g[m.slot];
                const Grid &other=board[1-side].shown;
                bool cleared=(g[col]==value && g[col+1]==value && g[col+2]==value);
                auto &actor=stats.mirrors[side!=seat_a];
                if(choices.take_discard && cleared && value==last_offer)
                    stats.mirrors[side==seat_a].offers_used++;
                last_offer=empty_slot;
                if(has_pair(other,value)) {
                    if(cleared && closer<0) { actor.clears_offered++; last_offer=value; }
                    // If exactly one other card in this column has the new value,
                    // we formed a pair unless the exchanged face-up card was identical.
                    int neighbors=(g[col+(m.slot%3+1)%3]==value)+(g[col+(m.slot%3+2)%3]==value);
                    if(neighbors==1 && prior!=value) actor.pairs_formed++;
                }
            }
            clear(g,col);
            if(closer>=0) break;
            if(count(g.begin(),g.end(),hidden)==0) closer=side;
        }
        int points[2]{};
        for(int s=0;s<2;s++) {
            Grid &g=board[s].shown;
            for(int j=0;j<12;j++) if(g[j]==hidden) reveal(s,j);
            for(int col=0;col<12;col+=3) clear(g,col);
            for(int v:g) if(v!=empty_slot) points[s]+=v;
        }
        if(points[closer]>0 && points[closer]>=points[1-closer]) points[closer]*=2;
        for(int s=0;s<2;s++) scores[s]+=points[s];
        stats.rounds++;
    }
    return scores;
}
int main(int argc,char **argv) {
    if(argc!=5 && (argc!=6 || string(argv[5])!="--mirror-stats")) return 2;
    Policy a=policy(argv[1]),b=policy(argv[2]);
    int pairs=stoi(argv[3]); if(pairs<2) return 2;
    uint64_t seed=stoull(argv[4]);
    double sum=0,squares=0;
    int won=0,tied=0; Stats stats;
    stats.track_mirrors=(argc==6);
    for(int i=0;i<pairs;i++) {
        double block=0;
        for(int seat=0;seat<2;seat++) {
            auto s=match(seat?b:a,seat?a:b,mix(seed+i),stats,seat);
            if(s[seat]<s[1-seat]) {won++;block++;}
            if(s[0]==s[1]) {tied++;block+=0.5;}
        }
        block/=2; sum+=block; squares+=block*block;
    }
    double rate=sum/pairs, se=sqrt(max(0.0,squares-pairs*rate*rate)/(pairs*(pairs-1.0)));
    cout<<argv[1]<<","<<argv[2]<<","<<pairs<<","<<seed<<","<<won<<","<<tied<<","
        <<rate<<","<<1.96*se<<","<<stats.rounds<<","<<stats.turns<<","<<stats.recycles<<","<<stats.forced_stock;
    if(stats.track_mirrors) for(const auto &m:stats.mirrors)
        cout<<","<<m.pairs_formed<<","<<m.clears_offered<<","<<m.offers_used;
    cout<<"\n";
    return 0;
}
