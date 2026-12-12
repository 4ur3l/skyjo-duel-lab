// Secondary mechanism check. Use the winning rules for selected phases and V1 elsewhere.
#include "arena.hpp"
#include "gemini/policy.hpp"
#include "sol/policy.hpp"
int main(int argc,char**argv){
    if(argc!=5){cerr<<"usage: ablation FINALIST PAIRS FIRST_SEED MODE\n";return 2;}
    string name=argv[1],mode=argv[4];int n=stoi(argv[2]);uint64_t first=stoull(argv[3]);
    if(name!="gemini"&&name!="sol"){cerr<<"unknown finalist: "<<name<<"\n";return 2;}
    if(mode!="none"&&mode!="opening"&&mode!="middle"&&mode!="late"&&mode!="all"){
        cerr<<"unknown mode: "<<mode<<" (expected none|opening|middle|late|all)\n";return 2;
    }
    const auto candidate=name=="gemini"?gemini_move:sol_move;
    arena::Bot hybrid=[&](const arena::View& v){
        bool late=v.closer>=0 || count(v.own().begin(),v.own().end(),hidden)<=2 ||
                                 count(v.opp().begin(),v.opp().end(),hidden)<=2;
        bool pick=mode=="all" || (mode=="opening"&&v.phase==arena::Phase::opening) ||
                  (mode=="middle"&&v.phase!=arena::Phase::opening&&!late) ||
                  (mode=="late"&&v.phase!=arena::Phase::opening&&late);
        return pick?candidate(v):arena::classic(v,"v1");
    };
    auto rival=arena::baseline("patient");
    cout<<"hero,rival,seed,seat,outcome,own_total,other_total,rounds\n";
    for(int k=0;k<n;k++)for(int s=0;s<2;s++){
        auto r=s?arena::match(rival,hybrid,mix(first+k)):arena::match(hybrid,rival,mix(first+k));
        auto mine=r.scores[s],theirs=r.scores[1-s];
        const char* result=r.status==arena::Status::stalled_round?"stalled_round":
            r.status==arena::Status::stalled_match?"stalled_match":mine<theirs?"win":mine==theirs?"tie":"loss";
        cout<<mode<<",patient,"<<first+k<<','<<s<<','<<result<<','<<mine<<','<<theirs<<','<<r.rounds<<'\n';
    }
}
