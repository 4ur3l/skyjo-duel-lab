// c++ -O3 -std=c++17 flip-target.cpp -o /tmp/skyjo-flip && /tmp/skyjo-flip
#define SKYJO_REPLAY_LIBRARY
#include "replay.cpp"
using Targets = array<int,6>;
const array<string,6> group_names{"positive-pair-1-5","positive-pair-6-12","shared-positive-pair","zero-pair","negative-pair","single-high-vs-blank"};
struct FlipSpot {
    RoundState board;
    array<int,2> scores;
    int draw, target, alternate, match_id;
};
// Compare pair flips with a cell in a column that cannot currently clear.
// Prefer two different exposed neighbors, then one neighbor, then an empty column.
int plain_cell(const Grid& g) {
    int best=-1, exposure=-1;
    for(int k=0;k<12;k++) {
        if(g[k]!=hidden) continue;
        int start=k-k%3, a=g[start+(k%3+1)%3], b=g[start+(k%3+2)%3];
        if(a==b && a!=hidden) continue;
        int shown=(a!=hidden)+(b!=hidden);
        if(shown>exposure) {exposure=shown; best=k;}
    }
    return best;
}
pair<Targets,int> candidates(const RoundState& r) {
    Targets targets;targets.fill(-1);int blank=-1;
    const auto &g=r.g[0];
    for(int k=0;k<12;k++) {
        if(g[k]!=hidden) continue;
        int c=k-k%3, a=g[c+(k%3+1)%3], b=g[c+(k%3+2)%3];
        if(a==hidden && b==hidden) {if(blank<0) blank=k;continue;}
        if(a==b) {
            int group=a<0?4:a==0?3:has_pair(r.g[1],a)?2:a<=5?0:1;
            if(targets[group]<0) targets[group]=k;
        } else if((a==hidden || b==hidden) && min(a,b)>=8 && targets[5]<0) targets[5]=k;
    }
    return {targets,blank};
}
RoundState conditional_world(const FlipSpot& s,uint64_t seed) {
    auto b=s.board;
    ensure_stock(b);
    Counts &src=b.recycled?b.stock_counts:b.unseen;
    if(b.stock.back()!=s.draw || src[s.draw+2]<=0) throw runtime_error("draw condition");
    b.stock.pop_back(); src[s.draw+2]--;
    b=fresh_world(b,seed);
    b.stock.push_back(s.draw); (b.recycled?b.stock_counts:b.unseen)[s.draw+2]++;
    return b;
}
int main(){
    constexpr int games=16000, quota=480, worlds=128;
    constexpr uint64_t source=706400000, replay=963500000;
    array<vector<FlipSpot>,6> spots;array<int,6> match_count{}, turn_count{};
    mt19937_64 sample(source);int rejects=0;
    for(int game=0;game<games;game++){
        array<int,6> seen{};array<FlipSpot,6> within;int starter=-1;array<int,2> scores{};
        for(int round=0;max(scores[0],scores[1])<100;round++){
            if(round>=max_rounds) throw runtime_error("round limit");
            auto r=start_round(mix(mix(source+game)+round),starter,{profiles[0].split,profiles[1].split});
            for(int turn_i=0;!r.done;turn_i++){
                if(turn_i>=max_turns) throw runtime_error("turn limit");
                ensure_stock(r);
                Policy p=profiles[r.side];if(r.quiet>=12)p.guard=false;
                auto choice=choose(r.g[r.side],r.g[1-r.side],r.unseen,r.pile.back(),p,r.closer>=0,r.quiet>=12,r.recycled?&r.stock_counts:nullptr);
                int x=choice.take_discard?r.pile.back():r.stock.back();
                auto m=choice.stock[x+2];
                if(r.side==0 && r.closer<0 && r.quiet<12 && !choice.take_discard && m.flip){
                    rejects++;auto [targets,blank]=candidates(r);
                    int plain=plain_cell(r.g[0]);
                    for(int j=0;j<6;j++){
                        int alt=j==5?blank:plain;
                        if(targets[j]<0 || alt<0) continue;
                        turn_count[j]++;
                        if(uniform_int_distribution<int>(1,++seen[j])(sample)==1)
                            within[j]={r,scores,x,targets[j],alt,game};
                    }
                }
                play(r,choice.take_discard,m.slot,m.flip);
            }
            starter=r.closer;auto pts=round_points(r);
            for(int side=0;side<2;side++)scores[side]+=pts[side];
        }
        for(int j=0;j<6;j++) if(seen[j]){
            int n=++match_count[j];
            if(n<=quota) spots[j].push_back(std::move(within[j]));
            else {int k=uniform_int_distribution<int>(0,n-1)(sample);if(k<quota)spots[j][k]=std::move(within[j]);}
        }
    }
    cout<<"context,source_matches,source_rejects,eligible_turns,eligible_matches,positions,worlds_per_position,target_win,alternative_win,delta_pp,margin95_pp\n";
    for(int j=0;j<6;j++){
        Difference diff;double w_target=0,w_alt=0;
        for(size_t i=0;i<spots[j].size();i++){
            auto &s=spots[j][i];double d=0;
            for(int rep=0;rep<worlds;rep++){
                uint64_t id=mix(replay+((j*quota+i)*worlds+rep));
                auto a=conditional_world(s,id),b=a;
                // Both branches expose the same random rank. Swapping two still
                // hidden cells in the alternate world preserves its conditional law.
                swap(b.face[0][s.target],b.face[0][s.alternate]);
                play(a,false,s.target,true);play(b,false,s.alternate,true);
                double wa=finish(std::move(a),s.scores,mix(~id)).win;
                double wb=finish(std::move(b),s.scores,mix(~id)).win;
                w_target+=wa;w_alt+=wb;d+=wa-wb;
            }
            diff.add(d/worlds);
        }
        double n=double(diff.n)*worlds;
        if(diff.n<2) return 3;
        cout<<group_names[j]<<","<<games<<","<<rejects<<","<<turn_count[j]<<","<<match_count[j]<<","<<diff.n<<","<<worlds<<","<<w_target/n<<","<<w_alt/n<<","<<diff.mean()*100<<","<<196*diff.se()<<"\n";
    }
}
