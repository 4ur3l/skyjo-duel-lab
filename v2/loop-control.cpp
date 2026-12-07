// Diagnostic only. Give V1 a simple voluntary loop escape, leaving patient unrestricted.
#include "arena.hpp"
struct Escape {
    int quiet=0;
    bool draw_forced=false;
    arena::Action operator()(const arena::View& v){
        if(v.phase==arena::Phase::opening)return arena::classic(v,"v1");
        if(v.phase==arena::Phase::pile){
            // Count successive exposed exchanges by reconstructing hidden-mask changes in this round.
            array<array<bool,12>,2> exposed{};quiet=0;
            for(auto it=v.history.rbegin();it!=v.history.rend();++it){
                if(it->type!=arena::EventType::deal)continue;
                for(auto e=it.base();e!=v.history.end();++e){
                    if(e->type==arena::EventType::opening)exposed[e->actor][e->slot]=true;
                    if(e->type==arena::EventType::move){
                        quiet=exposed[e->actor][e->slot]?quiet+1:0;
                        exposed[e->actor][e->slot]=true;
                    }
                }
                break;
            }
            draw_forced=quiet>=12;
            if(draw_forced)return {arena::Kind::draw};
        }
        if(v.phase==arena::Phase::drawn&&draw_forced){
            Policy p=policy("patient");p.guard=false;
            Counts c=v.unseen;++c[v.drawn+2];
            Move m=choose(v.own(),v.opp(),c,v.top(),p,v.closer>=0,true).stock[v.drawn+2];
            return {m.flip?arena::Kind::reject:arena::Kind::exchange,m.slot};
        }
        return arena::classic(v,"v1");
    }
};
int main(){
    cout<<"hero,rival,seed,seat,outcome,own_total,other_total,rounds\n";
    auto rival=arena::baseline("patient");
    for(int k=0;k<7500;k++)for(int seat=0;seat<2;seat++){
        uint64_t seed=2407000000ULL+k;Escape escape;
        arena::Bot hero=[&](const arena::View& v){return escape(v);};
        auto r=seat?arena::match(rival,hero,mix(seed)):arena::match(hero,rival,mix(seed));
        auto mine=r.scores[seat],theirs=r.scores[1-seat];
        const char* result=r.status==arena::Status::stalled_match?"stalled_match":r.status==arena::Status::stalled_round?"stalled_round":mine<theirs?"win":mine==theirs?"tie":"loss";
        cout<<"v1-voluntary,patient,"<<seed<<','<<seat<<','<<result<<','<<mine<<','<<theirs<<','<<r.rounds<<'\n';
    }
}
