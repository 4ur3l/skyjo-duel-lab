// Exact final replies from trace-endgames.csv. Build: c++ -O3 -std=c++17 endgame.cpp -o /tmp/skyjo-endgame
#define main skyjo_original_main
#include "simulator.cpp"
#undef main
#include <fstream>
#include <iomanip>
#include <map>
#include <sstream>

namespace {
vector<string> fields(const string &line) {
    // The trace contains scalar labels and space-separated integer arrays, with no quoted commas.
    vector<string> parts;
    stringstream stream(line);
    string part;
    while(getline(stream,part,',')) parts.push_back(part);
    return parts;
}
template<size_t N> array<int,N> numbers(const string &s) {
    istringstream stream(s);
    array<int,N> a{};
    for (int &x:a) if(!(stream>>x)) throw runtime_error("Missing grid or rank value: "+s);
    return a;
}
struct Position {
    Grid own, other;
    Counts counts;
    int own_total, closer_total, closer_raw, top, blind;
    bool forced_stock;
    Policy player;
};
struct Value {
    double wins=0, raw=0;
    void add(const Value &other,double weight) {wins+=weight*other.wins;raw+=weight*other.raw;}
};
struct Best { int slot=-1; Value value{-1,0}; };
void consider(Best &best,int slot,Value value) {
    // Break match-equity ties by lower expected round points, for example selection only.
    if(value.wins>best.value.wins+1e-12 ||
       (abs(value.wins-best.value.wins)<1e-12 && value.raw<best.value.raw)) best={slot,value};
}
int raw_score(const Grid &g) {
    int sum=0;
    for(int c=0;c<12;c+=3) {
        if(g[c]==empty_slot || (g[c]==g[c+1] && g[c+1]==g[c+2])) continue;
        sum+=g[c]+g[c+1]+g[c+2];
    }
    return sum;
}
double win_credit(int raw,const Position &s) {
    int closer=s.closer_raw;
    if(closer>0 && raw<=closer) closer*=2;
    int a=s.own_total+raw, b=s.closer_total+closer;
    return a<b?1.0:(a==b?0.5:0.0);
}
// slot 12 is reject-stock-and-flip. At this final turn the flip is forced to the sole hidden cell.
Value action(const Position &s,int incoming,int slot,bool from_stock) {
    int n=0; Value result;
    Grid full=s.own;
    for(int rank=-2;rank<=12;rank++) {
        int ways=s.counts[rank+2]-(from_stock && incoming==rank);
        if(ways<=0) continue;
        full[s.blind]=rank;
        if(slot!=12) full[slot]=incoming;
        int raw=raw_score(full);
        result.add({win_credit(raw,s),double(raw)},ways);
        n+=ways;
    }
    if(n==0) throw runtime_error("Empty conditional pool");
    return {result.wins/n,result.raw/n};
}
struct Decision { Value best,baseline,stock,discard; int slot; bool base_takes,best_takes; };
Decision evaluate(const Position &s) {
    int n=0; for(int k:s.counts) n+=k;
    Best take;
    for(int j=0;j<12;j++) if(s.own[j]!=empty_slot) consider(take,j,action(s,s.top,j,false));
    auto original=choose(s.own,s.other,s.counts,s.top,s.player,true,s.forced_stock);
    Value draw,base;
    if(original.take_discard) base=action(s,s.top,original.stock[s.top+2].slot,false);
    for(int x=-2;x<=12;x++) {
        double prob=double(s.counts[x+2])/n;
        if(prob==0) continue;
        Best keep;
        for(int j=0;j<=12;j++) if(j==12 || s.own[j]!=empty_slot)
            consider(keep,j,action(s,x,j,true));
        draw.add(keep.value,prob);
        if(!original.take_discard) {
            Move m=original.stock[x+2];
            base.add(action(s,x,m.flip?12:m.slot,true),prob);
        }
    }
    Best overall;
    consider(overall,-1,draw);
    if(!s.forced_stock) consider(overall,take.slot,take.value);
    if(overall.value.wins+1e-10<base.wins) throw runtime_error("Original beats optimum");
    return {overall.value,base,draw,take.value,take.slot,original.take_discard,overall.slot>=0};
}
}
int main(int argc,char **argv) {
    if(argc!=3) return 2;
    ifstream input(argv[1]); ofstream out(argv[2]);
    if(!input || !out) throw runtime_error("Cannot open input or output");
    string line; getline(input,line); auto names=fields(line);
    map<string,size_t> columns;
    for(size_t i=0;i<names.size();i++) {if(!names[i].empty() && names[i].back()=='\r')names[i].pop_back();columns[names[i]]=i;}
    out<<"matchup,seed,seat,round,turn,policy,own_total,closer_total,closer_raw,top,own,base_take,best_take,best_take_slot,stock_equity,discard_equity,baseline_equity,optimal_equity,gain,baseline_raw,optimal_raw\n"<<setprecision(10);
    while(getline(input,line)) {
        auto row=fields(line);
        auto get=[&](const string &name){return row.at(columns.at(name));};
        Position s;
        s.own=numbers<12>(get("own"));s.other=numbers<12>(get("opponent"));
        s.counts=numbers<15>(get("unseen"));
        s.own_total=stoi(get("responder_total"));s.closer_total=stoi(get("closer_total"));
        s.closer_raw=stoi(get("closer_raw"));s.top=stoi(get("top"));
        s.forced_stock=(get("prefer_stock")=="true" || atoi(get("prefer_stock").c_str())!=0);
        s.player=policy(get("policy"));
        s.blind=find(s.own.begin(),s.own.end(),hidden)-s.own.begin();
        if(count(s.own.begin(),s.own.end(),hidden)!=1 || count(s.other.begin(),s.other.end(),hidden)!=0 ||
           s.closer_total+s.closer_raw<100 || raw_score(s.other)!=s.closer_raw) throw runtime_error("Invalid terminal snapshot");
        Decision d=evaluate(s);
        for(string key:{"matchup","seed","seat","round","turn","policy","responder_total","closer_total","closer_raw","top","own"}) out<<get(key)<<",";
        out<<d.base_takes<<","<<d.best_takes<<","<<d.slot<<","<<d.stock.wins<<","<<d.discard.wins<<","<<d.baseline.wins<<","<<d.best.wins<<","<<d.best.wins-d.baseline.wins<<","<<d.baseline.raw<<","<<d.best.raw<<"\n";
    }
}
