// Can the lookup hold up against another player using a selective lookup?
// Seed-swapped league, followed by a fixed fresh field.
#define SKYJO_META_LIBRARY
#include "meta-play.cpp"
struct Recipe {string name; Table table;int ceiling;};
vector<Recipe> field(){
    vector<Recipe> v;
    for(int low:{0,1,2})for(int cap:{0,1,2,3}){
        // Keep stock_target - stock_gap >= blind_keep so H=7, x=3 replaces 7 instead of a hidden card.
        Table t={"lookup",low,low+1,7,7,7,cap,min(5,7-cap)};
        v.push_back({to_string(low)+"-"+to_string(low+1)+"-keep"+to_string(cap),t,cap});
    }
    return v;
}
double play_league(const Recipe& hero,const Recipe* rival,const Side& fallback,int seat,uint64_t seed,Use& use) {
    array<int,2> scores{};int starter=-1;ActivityTotals ignored;Use rival_use;
    array<bool,2> split{seat==0?false:(rival?false:fallback.p.split), seat==1?false:(rival?false:fallback.p.split)};
    for(int round=0;max(scores[0],scores[1])<100;round++){
        if(round>=max_rounds)throw runtime_error("round limit");
        auto r=start_round(mix(seed+round),starter,split);
        for(int turn_i=0;!r.done;turn_i++) {
            if(turn_i>=max_turns)throw runtime_error("turn limit");
            ensure_stock(r);
            if(r.side==seat)play_wide(r,Rule::wide,use,hero.table,hero.ceiling);
            else if(rival)play_wide(r,Rule::wide,rival_use,rival->table,rival->ceiling);
            else turn(r,fallback,ignored);
        }
        starter=r.closer;auto pts=round_points(r);for(int s=0;s<2;s++)scores[s]+=pts[s];
    }
    return scores[0]==scores[1]?.5:double(scores[seat]<scores[1-seat]);
}
int main(int argc,char**argv){
    if(argc!=6)return 2;
    const auto recipes=field();const string mode=argv[1],rname=argv[2],chosen=argv[5];
    int n=stoi(argv[3]);uint64_t first=stoull(argv[4]);
    const Recipe *rival=nullptr,*incumbent=nullptr;
    for(const auto &c:recipes){if(c.name==rname)rival=&c;if(c.name=="1-2-keep2")incumbent=&c;}
    auto fallback=side_for(rival?"patient":rname);
    for(const auto &c:recipes){
        if(mode!="search" && c.name!=chosen)continue;
        Difference wins,vs_inc,vs_buf; Use u,dummy;
        for(int k=0;k<n;k++){
            double w=0,b=0,inc=0;
            for(int s=0;s<2;s++){
                auto seed=mix(first+k);
                double one=.5*play_league(c,rival,fallback,s,seed,u);
                w+=one;
                if(mode=="test"){
                    inc+=(&c==incumbent)?one:.5*play_league(*incumbent,rival,fallback,s,seed,dummy);
                    // Buffer comparator against the same rival, including an adaptive rival lookup,
                    // implemented by swapping the known policy into the opposite seat.
                    if(rival)b+=.5*(1-play_league(*rival,nullptr,side_for("buffer"),1-s,seed,dummy));
                    else b+=.5*game_value(s,fallback,Rule::buffer,seed,dummy);
                }
            }
            wins.add(w);vs_inc.add(w-inc);vs_buf.add(w-b);
        }
        cout<<setprecision(9)<<rname<<","<<c.name<<","<<n<<","<<first<<","<<wins.mean()<<","<<196*wins.se()<<",";
        if(mode=="test")cout<<100*vs_inc.mean()<<","<<196*vs_inc.se()<<","<<100*vs_buf.mean()<<","<<196*vs_buf.se();else cout<<",,,";
        cout<<","<<u.turns<<","<<u.source<<","<<u.drawn<<"\n";
    }
}
