// Reuse the historical public-information move evaluator and exact deck.
// Build: c++ -O3 -std=c++17 tactics.cpp -o /tmp/skyjo-tactics
// Usage: /tmp/skyjo-tactics RIVAL SEED_BLOCKS FIRST_SEED
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wreturn-type"
#define main historical_simulator_cli
#include "simulator.cpp"
#undef main
#pragma GCC diagnostic pop
#include <iomanip>
#include <numeric>

enum class Style { Patient, Buffer, BoardPressure, HistoryPressure, Keeper, ResponsiveKeeper, BufferHunter };

string name(Style s) {
    switch(s) {
        case Style::Patient: return "patient";
        case Style::Buffer: return "buffer";
        case Style::BoardPressure: return "board-pressure";
        case Style::HistoryPressure: return "history-pressure";
        case Style::Keeper: return "keeper";
        case Style::ResponsiveKeeper: return "responsive-keeper";
        case Style::BufferHunter: return "buffer-hunter";
    }
    throw runtime_error("unknown style");
}

struct Observation {
    int offers=0, kept=0;       // High-pair holder passed up a cheap public exchange.
    int buffer_offers=0, buffer_holds=0;
    int chances=0, advances=0; // Other player advanced with a high pair across the table.
};
struct Activity {
    long long rounds=0, turns=0, offers=0, kept=0, pressure_chances=0;
    long long qualified=0, activated=0, response_turns=0;
    long long changed=0, avoided_reveal=0, extra_reveal=0, own_buffer_offers=0, own_buffer_holds=0;
};
int pair_rank(const Grid &g,int col) {
    for(int k=0;k<3;k++) {
        int v=g[col+k];
        if(v>=9 && v<=12 && v==g[col+(k+1)%3]) return v;
    }
    return -1;
}
int hidden_count(const Grid &g) { return count(g.begin(),g.end(),hidden); }
double mean_unseen(const Counts &c) {
    int total=0,n=0;
    for(int i=0;i<15;i++) { n+=c[i]; total+=(i-2)*c[i]; }
    return double(total)/n;
}
double estimate(const Grid &g,double mean) {
    double sum=0;
    for(int v:g) if(v!=empty_slot) sum+=(v==hidden?mean:v);
    return sum;
}
bool expensive_pair(const Grid &g) {
    for(int col=0;col<12;col+=3) if(pair_rank(g,col)>=9) return true;
    return false;
}
// For a cheap, guaranteed swap, the two members of the pair must be the only
// exposed cards of highest value, and the cheap discard must not make a triple.
int diagnostic_column(const Grid &g,int top) {
    if(top>3) return -1;
    int highest=-3, copies=0, target=-1;
    for(int col=0;col<12;col+=3) {
        int cheap=0;
        for(int j=col;j<col+3;j++) {
            int v=g[j]; if(v>=hidden) continue;
            if(v==top) cheap++;
            if(v>highest) { highest=v; copies=1; }
            else if(v==highest) copies++;
        }
        if(cheap==2) return -1;
    }
    if(highest<9 || copies!=2) return -1;
    for(int col=0;col<12;col+=3) if(pair_rank(g,col)==highest) target=col;
    return target;
}

struct TurnContext {
    int own_hidden, other_hidden, diagnostic_col;
    bool race_chance, safe_to_race, buffer, ordinary, hunt_buffer;
};
TurnContext assess(const Grid &g,const Grid &other,const Counts &c,int top,bool ordinary) {
    int h=hidden_count(g), oh=hidden_count(other);
    bool race=ordinary && h<=3 && expensive_pair(other);
    bool maybe_buffer=ordinary && h==2 && oh>=2;
    bool maybe_hunt=ordinary && h<=3 && oh==2;
    TurnContext t{h,oh,ordinary?diagnostic_column(g,top):-1,race,false,false,ordinary,false};
    if(race || maybe_buffer || maybe_hunt) {
        double mean=mean_unseen(c);
        double own=estimate(g,mean), opponent=estimate(other,mean);
        t.safe_to_race=race && own+6<=opponent;
        t.hunt_buffer=maybe_hunt && own+6<=opponent;
        t.buffer=maybe_buffer && own>0 && own+8>=opponent;
    }
    return t;
}

Policy tactic(Style style,const TurnContext &t,const Observation &opponent,
              bool own_pair,Activity &act) {
    Policy p=policy("patient");
    bool keeper=style==Style::Keeper || style==Style::ResponsiveKeeper;
    if(keeper) p.pair_weight=0.85;
    if(!t.ordinary) return p;

    bool is_keeper=opponent.kept>=2 && 3*opponent.kept>=2*opponent.offers;
    bool advances=opponent.chances>=3 && 4*opponent.advances>=3*opponent.chances;
    if(t.safe_to_race) {
        act.pressure_chances++;
        if(is_keeper) act.qualified++;
    }
    bool on=false;
    if(style==Style::Buffer && t.buffer) {
        p.tempo=-4; on=true;
    }
    if(t.safe_to_race && (style==Style::BoardPressure ||
                         (style==Style::HistoryPressure && is_keeper))) {
        p.tempo=4; on=true;
    }
    if(style==Style::ResponsiveKeeper && own_pair && t.other_hidden<=3 && advances) {
        // A player observed repeatedly advancing into exposed high pairs can
        // strand our pair. Relax the incentive to retain it while they are near closing.
        p.pair_weight=0.10;
        act.response_turns++;
    }
    if(style==Style::BufferHunter && t.hunt_buffer && opponent.buffer_holds>=2 &&
       3*opponent.buffer_holds>=2*opponent.buffer_offers) {
        p.tempo=4;
        act.response_turns++;
    }
    if(on) act.activated++;
    return p;
}

int pop_card(vector<int> &cards) {
    int result=cards.back(); cards.pop_back(); return result;
}
void reveal_slot(Board &b,int slot,Counts &unseen) {
    assert(b.shown[slot]==hidden);
    int v=b.dealt[slot]; b.shown[slot]=v;
    assert(unseen[v+2]>0); unseen[v+2]--;
}
bool clear_column(Grid &g,int col,vector<int> &pile) {
    if(g[col]>=hidden || g[col]!=g[col+1] || g[col]!=g[col+2]) return false;
    for(int j=col;j<col+3;j++) { pile.push_back(g[j]); g[j]=empty_slot; }
    return true;
}
struct Result { array<int,2> score{}; };
Result play(Style a,Style b,int seat,uint64_t seed,Activity &stats_a,Activity &stats_b) {
    array<Style,2> style; style[seat]=a; style[1-seat]=b;
    array<Activity*,2> activities; activities[seat]=&stats_a; activities[1-seat]=&stats_b;
    Observation history[2]; // Per match and per physical seat, carried across rounds.
    Result result;
    int closer=-1;
    for(int round=0;max(result.score[0],result.score[1])<100;round++) {
        if(round>=1000) throw runtime_error("round limit");
        for(auto *activity:activities) activity->rounds++;
        mt19937_64 rng(mix(seed+round));
        Counts unseen=full_counts();
        Counts stock_counts{};
        bool recycled=false;
        vector<int> stock,pile;
        for(int i=0;i<15;i++) for(int j=0;j<unseen[i];j++) stock.push_back(i-2);
        shuffle(stock.begin(),stock.end(),rng);
        Board boards[2];
        for(auto &board:boards) for(int &v:board.dealt) v=pop_card(stock);
        int sums[2]{};
        for(int s=0;s<2;s++) {
            reveal_slot(boards[s],0,unseen); reveal_slot(boards[s],1,unseen);
            sums[s]=boards[s].shown[0]+boards[s].shown[1];
        }
        pile.push_back(pop_card(stock)); unseen[pile.back()+2]--;
        int side=closer<0?(sums[0]==sums[1]?int(rng()%2):int(sums[1]>sums[0])):closer;
        closer=-1; int quiet=0;
        for(int turn=0;;turn++,side=1-side) {
            if(turn>=2000) throw runtime_error("turn limit");
            auto &act=*activities[side]; act.turns++;
            if(stock.empty()) {
                if(pile.size()<2) throw runtime_error("empty recycle pile");
                int top=pop_card(pile); stock.swap(pile); pile.push_back(top);
                stock_counts.fill(0);
                for(int v:stock) stock_counts[v+2]++;
                recycled=true;
                shuffle(stock.begin(),stock.end(),rng);
            }
            auto &g=boards[side].shown;
            auto &other=boards[1-side].shown;
            bool ordinary=closer<0 && quiet<12;
            auto context=assess(g,other,unseen,pile.back(),ordinary);
            bool own_pair=style[side]==Style::ResponsiveKeeper && expensive_pair(g);
            auto activations_before=act.activated;
            auto p=tactic(style[side],context,history[1-side],own_pair,act);
            if(quiet>=12) p.guard=false;
            int public_offer=pile.back();
            auto choice=choose(g,other,unseen,public_offer,p,closer>=0,quiet>=12,recycled?&stock_counts:nullptr);
            // This comparison is recorded only after the actual policy chose its source.
            // The stock top is used by the observer to resolve the counterfactual;
            // neither player's decision depends on the observer.
            if(act.activated!=activations_before) {
                auto usual=choose(g,other,unseen,public_offer,policy("patient"),false,false,recycled?&stock_counts:nullptr);
                const auto selected=choice.stock[(choice.take_discard?public_offer:stock.back())+2];
                const auto alternate=usual.stock[(usual.take_discard?public_offer:stock.back())+2];
                if(choice.take_discard!=usual.take_discard || selected.slot!=alternate.slot ||
                   selected.flip!=alternate.flip) act.changed++;
                bool actually_reveals=g[selected.slot]==hidden;
                bool usually_reveals=g[alternate.slot]==hidden;
                if(usually_reveals && !actually_reveals) act.avoided_reveal++;
                if(!usually_reveals && actually_reveals) act.extra_reveal++;
            }
            int x=choice.take_discard?pop_card(pile):pop_card(stock);
            if(!choice.take_discard) {
                Counts &src=recycled?stock_counts:unseen;
                assert(src[x+2]>0); src[x+2]--;
            }
            auto m=choice.stock[x+2];
            assert(m.slot>=0 && g[m.slot]!=empty_slot);
            bool advances=g[m.slot]==hidden;
            if(context.buffer && public_offer<=2) {
                history[side].buffer_offers++; act.own_buffer_offers++;
                if(!advances) { history[side].buffer_holds++; act.own_buffer_holds++; }
            }
            int watched_rank=context.diagnostic_col<0?-1:pair_rank(g,context.diagnostic_col);
            if(advances) reveal_slot(boards[side],m.slot,unseen);
            if(m.flip) pile.push_back(x); else { pile.push_back(g[m.slot]); g[m.slot]=x; }
            int col=m.slot-m.slot%3;
            bool cleared=clear_column(g,col,pile);
            quiet=advances?0:quiet+1;
            if(watched_rank>=0 && !(cleared && col==context.diagnostic_col)) {
                auto &h=history[side]; h.offers++; act.offers++;
                if(pair_rank(g,context.diagnostic_col)==watched_rank) { h.kept++; act.kept++; }
            }
            if(context.race_chance) {
                history[side].chances++; if(advances) history[side].advances++;
            }
            bool closed=(closer<0 && advances && context.own_hidden==1);
            if(closer>=0) break;
            if(closed) closer=side;
        }
        int points[2]{};
        for(int s=0;s<2;s++) {
            auto &g=boards[s].shown;
            for(int i=0;i<12;i++) if(g[i]==hidden) reveal_slot(boards[s],i,unseen);
            for(int col=0;col<12;col+=3) clear_column(g,col,pile);
            for(int v:g) if(v!=empty_slot) points[s]+=v;
        }
        if(points[closer]>0 && points[closer]>=points[1-closer]) points[closer]*=2;
        for(int s=0;s<2;s++) result.score[s]+=points[s];
    }
    return result;
}

struct Moments {
    double sum=0, squares=0;
    void add(double x) { sum+=x; squares+=x*x; }
    double margin(int n) const {return 1.96*sqrt(max(0.0,squares-sum*sum/n)/(n*(n-1.0)));}
};
double win_value(const Result &r,int seat) {
    if(r.score[seat]==r.score[1-seat]) return 0.5;
    return r.score[seat]<r.score[1-seat];
}
int main(int argc,char **argv) {
    if(argc!=4) return 2;
    string requested=argv[1];
    Style rival;
    if(requested=="keeper") rival=Style::Keeper;
    else if(requested=="responsive-keeper") rival=Style::ResponsiveKeeper;
    else if(requested=="patient") rival=Style::Patient;
    else if(requested=="buffer-hunter") rival=Style::BufferHunter;
    else return 2;
    int n=stoi(argv[2]); if(n<2) return 2;
    uint64_t seed=stoull(argv[3]);
    array<Style,4> variants{Style::Patient,Style::Buffer,Style::BoardPressure,Style::HistoryPressure};
    array<Activity,4> actors{},opponents{};
    array<Moments,4> shares{},gains{},vs_board{};
    for(int i=0;i<n;i++) {
        array<double,4> block{};
        for(int k=0;k<4;k++) for(int seat=0;seat<2;seat++) {
            auto deal=mix(seed+i);
            auto r=play(variants[k],rival,seat,deal,actors[k],opponents[k]);
            if(k==0 && i<100) {
                Policy ref=policy("patient");
                if(rival==Style::Keeper) ref.pair_weight=0.85;
                if(rival==Style::Patient || rival==Style::Keeper) {
                    Policy pa=policy("patient"); Stats st;
                    auto orig=match(seat?ref:pa,seat?pa:ref,deal,st,seat);
                    if(r.score!=orig) throw runtime_error("original-engine parity failed");
                }
            }
            block[k]+=0.5*win_value(r,seat);
        }
        for(int k=0;k<4;k++) {
            shares[k].add(block[k]); gains[k].add(block[k]-block[0]);
            vs_board[k].add(block[k]-block[2]);
        }
    }
    cout<<setprecision(10);
    for(int k=0;k<4;k++) {
        auto &a=actors[k], &b=opponents[k];
        cout<<name(variants[k])<<","<<requested<<","<<seed<<","<<n<<","<<shares[k].sum/n
            <<","<<shares[k].margin(n)<<","<<gains[k].sum/n<<","<<gains[k].margin(n)
            <<","<<vs_board[k].sum/n<<","<<vs_board[k].margin(n)<<","<<a.rounds<<","<<a.turns
            <<","<<a.pressure_chances<<","<<a.qualified<<","<<a.activated
            <<","<<b.offers<<","<<b.kept<<","<<b.response_turns
            <<","<<a.changed<<","<<a.avoided_reveal<<","<<a.extra_reveal
            <<","<<a.own_buffer_offers<<","<<a.own_buffer_holds<<"\n";
    }
}
