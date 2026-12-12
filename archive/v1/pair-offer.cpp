// Compare buying the second copy of a positive rank with drawing stock.
#define SKYJO_REPLAY_LIBRARY
#include "replay.cpp"
struct PairOffer {RoundState r;array<int,2> scores;int chosen,game;};
struct Candidate {int slot=-1,group=-1;};
Candidate find_offer(const RoundState &r){
    int v=r.pile.back();
    const Grid &g=r.g[0],&other=r.g[1];
    if(v<4 || r.side!=0 || r.closer>=0 || r.quiet>=12 ||
       count(g.begin(),g.end(),hidden)<3 || count(other.begin(),other.end(),hidden)<2 ||
       has_pair(g,v) || has_pair(other,v)) return {};
    double mean=mean_hidden(r.unseen),best=-1e6;int target=-1;
    for(int k=0;k<12;k++){
        if(g[k]==empty_slot || g[k]==v)continue;
        int c=k-k%3,a=g[c+(k%3+1)%3],b=g[c+(k%3+2)%3];
        if(a!=v && b!=v)continue;
        // Keep an existing positive pair intact and avoid a certain feed.
        if(g[k]!=hidden && (has_pair(other,g[k]) || (g[k]>0 && (a==g[k] || b==g[k]))))continue;
        double displaced=estimate(g[k],mean);
        if(displaced>best){best=displaced;target=k;}
    }
    if(target<0)return {};
    double cost=v-best;
    int tier=cost<=-3?0:(cost<=0?1:(cost<3?2:3));
    return {target,(v<=7?0:4)+tier};
}
int main(){
    constexpr int games=12000,quota=300,worlds=128;
    constexpr uint64_t source=815040000, replay=917160000;
    mt19937_64 sampler(source);
    array<vector<PairOffer>,8> spots;array<int,8> matches{},turns{};
    for(int game=0;game<games;game++){
        array<int,8> within_count{};array<PairOffer,8> within;
        array<int,2> scores{}; int starter=-1;
        for(int round=0;max(scores[0],scores[1])<100;round++){
            if(round>=max_rounds) throw runtime_error("round limit");
            auto r=start_round(mix(mix(source+game)+round),starter,{profiles[0].split,profiles[1].split});
            for(int turn_i=0;!r.done;turn_i++){
                if(turn_i>=max_turns) throw runtime_error("turn limit");
                ensure_stock(r);
                auto o=find_offer(r);
                if(o.slot>=0){
                    int j=o.group;turns[j]++;
                    if(uniform_int_distribution<int>(1,++within_count[j])(sampler)==1)within[j]={r,scores,o.slot,game};
                }
                act(r);
            }
            starter=r.closer;auto p=round_points(r);for(int s=0;s<2;s++)scores[s]+=p[s];
        }
        for(int j=0;j<8;j++)if(within_count[j]){
            int n=++matches[j];if(n<=quota)spots[j].push_back(std::move(within[j]));
            else {int k=uniform_int_distribution<int>(0,n-1)(sampler);if(k<quota)spots[j][k]=std::move(within[j]);}
        }
    }
    cout<<"rank_band,cost_band,eligible_turns,eligible_matches,positions,worlds_per_position,pair_win,stock_win,pair_minus_draw_pp,margin95_pp\n";
    array<string,4> bands{"save_3_or_more","save_under_3_or_even","cost_under_3","cost_3_or_more"};
    for(int j=0;j<8;j++){
        double wa=0,wb=0;Difference effect;
        for(size_t i=0;i<spots[j].size();i++){
            const auto &s=spots[j][i];double d=0;
            for(int rep=0;rep<worlds;rep++){
                auto id=mix(replay+(j*quota+i)*worlds+rep);
                auto a=fresh_world(s.r,id),b=a;play(a,true,s.chosen,false);act(b,true);
                auto u=finish(std::move(a),s.scores,mix(~id)).win;
                auto v=finish(std::move(b),s.scores,mix(~id)).win;
                wa+=u;wb+=v;d+=u-v;
            }
            effect.add(d/worlds);
        }
        if(!effect.n)continue;
        double n=effect.n*worlds;
        cout<<(j<4?"4-7":"8-12")<<","<<bands[j%4]<<","<<turns[j]<<","<<matches[j]<<","<<effect.n<<","<<worlds<<","<<wa/n<<","<<wb/n<<","<<effect.mean()*100<<","<<196*effect.se()<<"\n";
    }
}
