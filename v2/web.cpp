// WASI reactor interface. All inputs are public card observations supplied by the page.
// Each history event has nine integer fields, matching arena::Event in order.
#include "arena.hpp"
#ifndef WEB_BASELINE_ONLY
#include "gemini/policy.hpp"
#include "sol/policy.hpp"
#endif
namespace {
array<int,24> boards_in;
Counts counts_in;
array<int,150> discards_in;
vector<int> events_in;
}
extern "C" {
__attribute__((export_name("boards_ptr"))) int* boards_ptr(){return boards_in.data();}
__attribute__((export_name("counts_ptr"))) int* counts_ptr(){return counts_in.data();}
__attribute__((export_name("discards_ptr"))) int* discards_ptr(){return discards_in.data();}
__attribute__((export_name("events_ptr"))) int* events_ptr(int rows){
    if(rows<0||rows>100000)return nullptr;
    events_in.resize(size_t(rows)*9);return events_in.data();
}
__attribute__((export_name("move"))) int web_move(int player,int phase,int own_score,int other_score,
    int round,int turn,int closer,int stock_size,int drawn,int discard_size,int quiet_hint){
    if(discard_size<1||discard_size>150||phase<0||phase>2)return -1;
    array<Grid,2> grids;
    for(int s=0;s<2;s++)copy_n(boards_in.begin()+12*s,12,grids[s].begin());
    vector<int> discards(discards_in.begin(),discards_in.begin()+discard_size);
    vector<arena::Event> history;history.reserve(events_in.size()/9);
    for(size_t i=0;i<events_in.size();i+=9){
        const int* e=events_in.data()+i;
        history.push_back({arena::EventType(e[0]),e[1],e[2],e[3],e[4],e[5],arena::Kind(e[6]),{e[7],e[8]}});
    }
    // Both frozen strategies ask history only for the length of the trailing sequence
    // of exposed exchanges. Encode that statistic for manual entries without a log.
    if(quiet_hint>0 && history.empty()){
        if(quiet_hint>=96)return -1;
        for(int seat=0;seat<2;seat++)history.push_back({arena::EventType::opening,round,seat,0});
        for(int i=0;i<quiet_hint;i++)history.push_back({arena::EventType::move,round,i%2,0});
    }
    arena::View view{grids,counts_in,discards,history,{own_score,other_score},0,round,turn,closer,
                     stock_size,drawn,arena::Phase(phase)};
    arena::Action action;
    if(player==0)action=arena::classic(view,"v1");
#ifndef WEB_BASELINE_ONLY
    else if(player==1)action=gemini_move(view);
    else if(player==2)action=sol_move(view);
#endif
    else return -1;
    return view.legal(action)?int(action.kind)*16+action.slot+1:-1;
}
}
