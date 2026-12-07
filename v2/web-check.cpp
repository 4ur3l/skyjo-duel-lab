// Build a deterministic public-state fixture stream with native reference decisions.
#include "arena.hpp"
#include "gemini/policy.hpp"
#include "sol/policy.hpp"
template<class Range> void integers(const Range& range){
    cout<<"[";bool first=true;for(int x:range){if(!first)cout<<",";first=false;cout<<x;}cout<<"]";
}
int encode(arena::Action a){return int(a.kind)*16+a.slot+1;}
int main(){
    for(int seed=0;seed<20;seed++){
        size_t seen=0;
        arena::Bot sample=[&](const arena::View& v){
            // The browser orients the entered position with the hero in seat 0.
            if(v.me==0&&++seen%7==0){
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
            return v.me==0?sol_move(v):gemini_move(v);
        };
        arena::match(sample,sample,mix(1795400000ULL+seed));
    }
}
