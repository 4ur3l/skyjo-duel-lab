// Build and run from the Skyjo directory. See rank-replay.md for the estimand.
#define SKYJO_REPLAY_LIBRARY
#include "replay.cpp"

constexpr int bands=5, ranks=15, modes=2, contexts=2;
const array<string,bands> band_names{"at-most-4","5-6","7-8","9-10","11-12"};
struct Position { RoundState r; array<int,2> scores; int game, rd, turn, high; };
using Positions=array<vector<Position>,bands>;

bool unpaired(const Grid& grid) {
    for(int col=0;col<12;col+=3)
        for(int i=0;i<3;i++) for(int j=i+1;j<3;j++)
            if(grid[col+i]<=12 && grid[col+i]==grid[col+j]) return false;
    return true;
}
int high_card(const Grid& grid) {
    int high=-3;
    for(int x:grid) if(x<=12) high=max(high,x);
    return high;
}
Positions source(uint64_t seed,int quota) {
    Positions out;
    for(int game=0;any_of(out.begin(),out.end(),[&](const auto& v){return int(v.size())<quota;});game++) {
        if(game>200000) throw runtime_error("source quota unreachable");
        array<bool,bands> seen{};
        array<int,2> scores{}; int starter=-1;
        for(int rd=0;max(scores[0],scores[1])<100;rd++) {
            if(rd>=max_rounds) throw runtime_error("round limit");
            auto r=start_round(mix(mix(seed+game)+rd),starter,{profiles[0].split,profiles[1].split});
            for(int turn=0;!r.done;turn++) {
                if(turn>=max_turns) throw runtime_error("turn limit");
                ensure_stock(r);
                int s=r.side; Policy p=profiles[s]; if(r.quiet>=12)p.guard=false;
                auto c=choose(r.g[s],r.g[1-s],r.unseen,r.pile.back(),p,r.closer>=0,r.quiet>=12,r.recycled?&r.stock_counts:nullptr);
                int x=c.take_discard?r.pile.back():r.stock.back();
                auto m=c.stock[x+2];
                bool displaced=s==1 && !m.flip && r.g[s][m.slot]==hidden;
                play(r,c.take_discard,m.slot,m.flip);
                if(!displaced || r.done || r.closer>=0 || r.g[s][m.slot]==empty_slot) continue;
                int h0=count(r.g[0].begin(),r.g[0].end(),hidden);
                int h1=count(r.g[1].begin(),r.g[1].end(),hidden);
                if(h0<4 || h0>8 || h1<4 || h1>8 || !unpaired(r.g[0]) || !unpaired(r.g[1]))continue;
                int high=high_card(r.g[0]);
                if(high< -2) continue;
                int b=(high>4)+(high>6)+(high>8)+(high>10);
                if(int(out[b].size())>=quota || seen[b])continue;
                auto before_top=r.unseen; before_top[r.pile.back()+2]++;
                if(*min_element(before_top.begin(),before_top.end())<2)continue;
                seen[b]=true;
                out[b].push_back({r,scores,game,rd,turn+1,high});
            }
            starter=r.closer;auto pts=round_points(r);
            for(int s=0;s<2;s++)scores[s]+=pts[s];
        }
    }
    return out;
}

// Fix the public incoming rank, then uniformly permute the remaining multiset.
// For a stock observation keep the card on top until play accounts for it.
RoundState conditioned(const RoundState& pub,int x,bool stock,uint64_t seed) {
    auto r=pub;
    if(stock) ensure_stock(r);
    Counts &src=(stock && r.recycled)?r.stock_counts:r.unseen;
    if(stock) r.stock.pop_back();
    else {r.unseen[r.pile.back()+2]++; r.pile.back()=x;}
    if(--src[x+2]<0)throw runtime_error("impossible rank");
    r=fresh_world(r,seed);
    if(stock){r.stock.push_back(x);(r.recycled?r.stock_counts:r.unseen)[x+2]++;}
    return r;
}
bool forms_pair(const Grid& g,int k,int x) {
    int col=k-k%3;
    return x>0 && g[k]!=x && (g[col+(k%3+1)%3]==x || g[col+(k%3+2)%3]==x);
}
int target(const Grid& g,int eligible,int x) {
    int slot=-1, best=-1;
    for(int k=0;k<12;k++) if(g[k]==eligible) {
        int col=k-k%3;
        int hidden_neighbors=(g[col+(k%3+1)%3]==hidden)+(g[col+(k%3+2)%3]==hidden);
        int priority=3*int(forms_pair(g,k,x))+(eligible==hidden?hidden_neighbors:0);
        if(priority>best){slot=k;best=priority;}
    }
    if(slot<0)throw runtime_error("missing target");
    return slot;
}
struct End {array<int,2> pts;int closer=-1;};
End finish_round(RoundState r) {
    while(!r.done)act(r);
    return {round_points(r),r.closer};
}
// Adjacent actions and rank interventions share future decks by round index.
// Cache the identical deterministic continuation for each potential starter.
struct Future {
    uint64_t seed;
    vector<array<End,2>> rounds;
    End get(int rd,int starter) {
        if(int(rounds.size())<=rd)rounds.resize(rd+1);
        End &v=rounds[rd][starter];
        if(v.closer<0)v=finish_round(start_round(mix(seed+rd),starter));
        return v;
    }
};
struct Outcome { double share, gap; };
Outcome evaluate(RoundState r,array<int,2> scores,Future& f) {
    auto end=finish_round(std::move(r));
    int gap=end.pts[1]-end.pts[0];
    for(int rd=0;;rd++) {
        if(rd>=max_rounds) throw runtime_error("round limit");
        for(int s=0;s<2;s++)scores[s]+=end.pts[s];
        if(max(scores[0],scores[1])>=100)break;
        end=f.get(rd,end.closer);
    }
    return {double(scores[0]<scores[1])+0.5*(scores[0]==scores[1]),double(gap)};
}
using Actions=array<Outcome,3>;
struct Aggregate {
    array<Difference,3> win,gap,win_delta,gap_delta;
    void add(const Actions& a) {
        for(int i=0;i<3;i++){
            win[i].add(a[i].share); gap[i].add(a[i].gap);
            int j=(i+1)%3;
            win_delta[i].add(a[i].share-a[j].share);gap_delta[i].add(a[i].gap-a[j].gap);
        }
    }
};
void verify() {
    auto sample=source(85274031,2);
    for(const auto& row:sample) for(const auto& p:row) {
        for(int x=-2;x<=12;x++) for(bool from_stock:{false,true}) {
            uint64_t seed=mix(x+10+p.game*100ULL+from_stock*100000ULL);
            auto r=conditioned(p.r,x,from_stock,seed);
            auto scrambled=p.r;
            fill(scrambled.stock.begin(),scrambled.stock.end(),-999);
            for(int s=0;s<2;s++)for(int k=0;k<12;k++)
                if(scrambled.g[s][k]==hidden)scrambled.face[s][k]=-999;
            auto check=conditioned(scrambled,x,from_stock,seed);
            if(r.stock!=check.stock || r.face!=check.face || r.pile!=check.pile)
                throw runtime_error("source private information leaked");
            if((from_stock?r.stock.back():r.pile.back())!=x)
                throw runtime_error("conditioned observation missing");
            Counts all{},remaining{};
            for(int v:r.pile)all[v+2]++;
            for(int v:r.stock){remaining[v+2]++;all[v+2]++;}
            for(int s=0;s<2;s++)for(int k=0;k<12;k++){
                int v=r.g[s][k]; if(v==empty_slot)continue;
                if(v==hidden){v=r.face[s][k];remaining[v+2]++;}
                all[v+2]++;
            }
            if(all!=full_counts() || remaining!=r.unseen)
                throw runtime_error("conditioned world has inconsistent counts");
            Future future{mix(~seed),{}};
            for(int a=0;a<3;a++){
                auto br=r;
                if(a==2 && !from_stock)act(br,true);
                else play(br,!from_stock,target(br.g[0],a==0?p.high:hidden,a==2?-3:x),a==2);
                auto u=evaluate(br,p.scores,future);
                auto v=finish(br,p.scores,future.seed);
                if(u.share!=v.win || u.gap!=v.gap)
                    throw runtime_error("continuation disagrees with replay.cpp");
            }
        }
    }
    cout<<"300 conditioned worlds conserved the deck and ignored source secrets; "
          "900 action continuations matched replay.cpp.\n";
}
void describe(uint64_t seed,int quota) {
    auto boards=source(seed,quota);
    cout<<"seed,high_band,boards,mean_own_hidden,mean_opp_hidden,mean_own_score,mean_opp_score,mean_round_1_based";
    for(int x=-2;x<=12;x++)cout<<",max_"<<x;
    cout<<"\n"<<setprecision(6);
    for(int b=0;b<bands;b++){
        array<int,ranks> counts{};array<double,5> sums{};
        for(const auto& p:boards[b]){
            counts[p.high+2]++;
            for(int s=0;s<2;s++){
                sums[s]+=count(p.r.g[s].begin(),p.r.g[s].end(),hidden);
                sums[2+s]+=p.scores[s];
            }
            sums[4]+=p.rd+1;
        }
        cout<<seed<<','<<band_names[b]<<','<<quota;
        for(double v:sums)cout<<','<<v/quota;
        for(int n:counts)cout<<','<<n;
        cout<<'\n';
    }
}
int main(int argc,char**argv) {
    if(argc==4 && string(argv[1])=="--describe"){describe(stoull(argv[2]),stoi(argv[3]));return 0;}
    if(argc==2 && string(argv[1])=="--check"){verify();return 0;}
    bool ranges=argc==6 && string(argv[5])=="--ranges";
    if(argc!=5 && !ranges){cerr<<"rank-replay seed boards_per_band worlds_per_board output.csv [--ranges]\n";return 2;}
    const array<int,4> first{-2,2,5,7},last{1,4,6,12};
    int cases=ranges?int(first.size()):ranks;
    uint64_t seed=stoull(argv[1]);int quota=stoi(argv[2]),worlds=stoi(argv[3]);
    if(quota<2 || worlds<1)return 2;
    auto boards=source(seed,quota);
    ofstream out(argv[4]); if(!out)throw runtime_error("cannot write output");
    out<<"seed,mode,high_band,context,rank,boards,worlds_per_board,win_high,win_blind,win_draw_or_flip,gap_high,gap_blind,gap_draw_or_flip";
    for(string unit:{"win","gap"})for(string contrast:{"high_minus_blind","blind_minus_draw_or_flip","draw_or_flip_minus_high"})
        out<<','<<unit<<'_'<<contrast<<','<<unit<<"_se_"<<contrast;
    out<<"\n"<<setprecision(8);
    for(int b=0;b<bands;b++){
        Aggregate stats[modes][ranks][contexts]{};
        for(const auto &p:boards[b]){
            Actions sums[modes][ranks]{}; bool makes_pair[ranks]{};
            const Grid &g=p.r.g[0];int flip=target(g,hidden,-3);
            for(int w=0;w<worlds;w++){
                uint64_t key=mix(seed^mix(123456789ULL+p.game)^mix(p.rd*10000+p.turn)^mix(987654321ULL+w));
                Future future{mix(~key),{}};
                mt19937_64 rank_rng(mix(key^467832193ULL));
                for(int i=0;i<cases;i++){
                  int x=ranges?uniform_int_distribution<int>(first[i],last[i])(rank_rng):i-2;
                  for(int mode=0;mode<modes;mode++) {
                    bool stock=mode==1;
                    // All studied ranks must be possible on every retained board.
                    auto base=conditioned(p.r,x,stock,mix(key^mix(mode*15+i)));
                    int high=target(g,p.high,x), blind=target(g,hidden,x);
                    makes_pair[i]=forms_pair(g,high,x)||forms_pair(g,blind,x);
                    for(int a=0;a<3;a++){
                        auto branch=base;
                        if(a==2 && !stock)act(branch,true);
                        else play(branch,!stock,a==0?high:(a==1?blind:flip),a==2);
                        auto result=evaluate(std::move(branch),p.scores,future);
                        sums[mode][i][a].share+=result.share/worlds;
                        sums[mode][i][a].gap+=result.gap/worlds;
                    }
                  }
                }
            }
            for(int mode=0;mode<modes;mode++)for(int i=0;i<cases;i++){
                stats[mode][i][0].add(sums[mode][i]);
                if(!ranges && !makes_pair[i])stats[mode][i][1].add(sums[mode][i]);
            }
        }
        for(int mode=0;mode<modes;mode++)for(int i=0;i<cases;i++)for(int c=0;c<contexts;c++){
            auto &s=stats[mode][i][c];int n=s.win[0].n;if(n<2)continue;
            string label=ranges?to_string(first[i])+".."+to_string(last[i]):to_string(i-2);
            out<<seed<<','<<(mode?"stock":"visible")<<','<<band_names[b]<<','<<(c?"no-new-positive-pair":"all")<<','<<label<<','<<n<<','<<worlds;
            for(const auto &v:{s.win,s.gap})for(auto d:v)out<<','<<d.mean();
            for(const auto &v:{s.win_delta,s.gap_delta})for(auto d:v)out<<','<<d.mean()<<','<<d.se();
            out<<'\n';
        }
        out.flush();
    }
}
