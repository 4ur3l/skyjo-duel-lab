// Build with both frozen agent headers present.
#include "legacy-reference.hpp"
#ifndef BASELINES_ONLY
#include "gemini/policy.hpp"
#include "sol/policy.hpp"
#endif

arena::Bot contestant(const string& name){
#ifndef BASELINES_ONLY
    if(name=="gemini")return gemini_move;
    if(name=="sol")return sol_move;
#endif
    return arena::baseline(name);
}
int main(int argc,char**argv){
    if(argc!=5&&argc!=6){cerr<<"usage: validate HERO RIVAL PAIRS FIRST_SEED [QUIET_TURN_LIMIT]\n";return 2;}
    string hero=argv[1],rival=argv[2];int n=stoi(argv[3]);uint64_t seed=stoull(argv[4]);
    if(hero=="v1-legacy"&&rival!="patient")throw invalid_argument("legacy bridge supports patient");
    auto a=contestant(hero=="v1-legacy"?"v1":hero),b=contestant(rival);
    arena::Limits limits;if(argc==6)limits.quiet_turns=stoi(argv[5]);
    cout<<"hero,rival,seed,seat,outcome,own_total,other_total,rounds\n";
    for(int k=0;k<n;k++)for(int s=0;s<2;s++){
        arena::Outcome result;
        if(hero=="v1-legacy")result={arena::Status::finished,frozen_scores(mix(seed+k),s),-1};
        else result=s?arena::match(b,a,mix(seed+k),nullptr,limits):arena::match(a,b,mix(seed+k),nullptr,limits);
        const int mine=result.scores[s],theirs=result.scores[1-s];
        const char* outcome=result.status==arena::Status::stalled_match?"stalled_match":
            result.status==arena::Status::stalled_round?"stalled_round":mine<theirs?"win":mine==theirs?"tie":"loss";
        cout<<hero<<','<<rival<<','<<seed+k<<','<<s<<','<<outcome<<','<<mine<<','<<theirs<<','<<result.rounds<<'\n';
    }
}
