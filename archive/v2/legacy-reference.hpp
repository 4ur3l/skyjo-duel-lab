#pragma once
#include "arena.hpp"

inline arena::Outcome frozen_match(uint64_t seed,int hero){
    array<int,2> scores{};int starter=-1,rounds=0;Use use;ActivityTotals stats;
    const Table recipe={"final",1,2,7,7,7,2,5};
    for(int rd=0;max(scores[0],scores[1])<100;rd++){
        if(rd>=max_rounds)throw runtime_error("round limit");
        auto r=start_round(mix(seed+rd),starter);
        for(int t=0;!r.done;t++){
            if(t>=max_turns)throw runtime_error("turn limit");
            ensure_stock(r);
            if(r.side==hero)play_wide(r,Rule::wide,use,recipe,2);
            else turn(r,side_for("patient"),stats);
        }
        starter=r.closer;auto points=round_points(r);
        for(int s=0;s<2;s++)scores[s]+=points[s];
        rounds=rd+1;
    }
    return {arena::Status::finished,scores,rounds};
}
inline array<int,2> frozen_scores(uint64_t seed,int hero){
    return frozen_match(seed,hero).scores;
}
