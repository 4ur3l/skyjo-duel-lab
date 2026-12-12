// Build a deterministic public-state fixture stream with native reference decisions.
#include "arena.hpp"
#include "gemini/policy.hpp"
#include "sol/policy.hpp"
template<class Range> void integers(const Range& range){
    cout<<"[";bool first=true;for(int x:range){if(!first)cout<<",";first=false;cout<<x;}cout<<"]";
}
int encode(arena::Action a){return int(a.kind)*16+a.slot+1;}
void emit_state(const arena::View& v){
    cout<<"{\"phase\":"<<int(v.phase)<<",\"round\":"<<v.round<<",\"turn\":"<<v.turn
        <<",\"closer\":"<<v.closer<<",\"stock_size\":"<<v.stock_size<<",\"drawn\":"<<v.drawn<<",\"scores\":";
    integers(v.scores);cout<<",\"own\":";integers(v.own());cout<<",\"opp\":";integers(v.opp());
    cout<<",\"unseen\":";integers(v.unseen);cout<<",\"pile\":";integers(v.discards);
    cout<<",\"history\":[";bool first=true;
    for(const auto& e:v.history){
        if(!first)cout<<",";first=false;
        integers(array<int,9>{int(e.type),e.round,e.actor,e.slot,e.rank,e.old,int(e.kind),e.points[0],e.points[1]});
    }
    cout<<"],\"expected\":";integers(array<int,3>{encode(arena::classic(v,"v1")),encode(gemini_move(v)),encode(sol_move(v))});
    cout<<"}\n";
}
Counts unseen_for(const array<Grid,2>& boards,const vector<int>& pile,int drawn=-99){
    Counts c=full_counts();
    for(const auto& g:boards)for(int x:g)if(x<hidden)--c[x+2];
    for(int x:pile)--c[x+2];
    if(drawn>=-2&&drawn<=12)--c[drawn+2];
    return c;
}
int main(){
    for(int seed=0;seed<20;seed++){
        size_t seen=0;
        arena::Bot sample=[&](const arena::View& v){
            // The browser orients the entered position with the hero in seat 0.
            if(v.me==0&&++seen%7==0)emit_state(v);
            return v.me==0?sol_move(v):gemini_move(v);
        };
        arena::match(sample,sample,mix(1795400000ULL+seed));
    }
    // Synthetic boundary fixtures: quiet >= 24 (Sol escape), quiet >= 56 (Gemini ramp),
    // and 100-pt match-end final replies (both pile and drawn phases).
    for(int q:{24,56}){
        array<Grid,2> boards{
            q==24?Grid{1,2,3, 4,5,6, 7,8,9, 10,hidden,hidden}
                 :Grid{1,2,3, 4,5,6, 7,8,9, 10,11,hidden},
            Grid{0,1,2, 3,4,5, 6,7,8, 9,hidden,hidden}
        };
        vector<int> pile{12};
        Counts c=unseen_for(boards,pile);
        int h=0;for(const auto& g:boards)h+=count(g.begin(),g.end(),hidden);
        int stock_size=accumulate(c.begin(),c.end(),0)-h;
        vector<arena::Event> hist;
        for(int s=0;s<2;s++){
            hist.push_back({arena::EventType::opening,0,s,0,boards[s][0]});
            hist.push_back({arena::EventType::opening,0,s,1,boards[s][1]});
        }
        for(int i=0;i<q;i++)hist.push_back({arena::EventType::move,0,i%2,0,boards[i%2][0],boards[i%2][0],arena::Kind::exchange});
        arena::View v{boards,c,pile,hist,{40,42},0,0,q+1,-1,stock_size,-99,arena::Phase::pile,q};
        emit_state(v);
    }
    {
        array<Grid,2> boards{
            Grid{0,1,2, 3,4,6, -1,0,2, 1,1,hidden},
            Grid{0,0,1, 2,1,0, -1,2,1, 0,1,1}
        };
        vector<int> pile{4};
        vector<arena::Event> hist{
            {arena::EventType::opening,4,0,0,0},{arena::EventType::opening,4,1,0,0}
        };
        Counts cp=unseen_for(boards,pile);
        int stock_p=accumulate(cp.begin(),cp.end(),0)-1;
        arena::View vp{boards,cp,pile,hist,{84,94},0,4,30,1,stock_p,-99,arena::Phase::pile,0};
        emit_state(vp);
        Counts cd=unseen_for(boards,pile,1);
        arena::View vd{boards,cd,pile,hist,{84,94},0,4,30,1,stock_p-1,1,arena::Phase::drawn,0};
        emit_state(vd);
    }
}
