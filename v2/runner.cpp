#include "arena.hpp"
int main(int argc,char**argv){
    if(argc!=5){cerr<<"usage: runner HERO RIVAL PAIRS FIRST_SEED\n";return 2;}
    auto r=arena::run(arena::baseline(argv[1]),arena::baseline(argv[2]),stoi(argv[3]),stoull(argv[4]));
    cout<<"wins,ties,losses,stalls,share,margin95\n"<<r.wins<<","<<r.ties<<","<<r.losses<<","<<r.stalls<<","<<r.pairs.mean()<<","<<1.96*r.pairs.se()<<"\n";
}
