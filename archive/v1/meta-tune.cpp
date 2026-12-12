// Predeclared candidate recipes; IDs name only the differences from the incumbent.
#define SKYJO_META_LIBRARY
#include "meta-play.cpp"
const vector<Table> variants{
    wide_default,
    {"visible-1-2",1,2,7,7,7,3,3},{"visible-0-2",0,2,7,7,7,3,3},
    {"visible-1-3",1,3,7,7,7,3,3},{"visible-2",2,2,7,7,7,3,3},
    {"visible-3-4",3,4,7,7,7,3,3},
    {"blind-2",2,3,7,7,7,2,3},{"blind-4",2,3,7,7,7,4,3},
    // Note: meta-play.cpp guards H>=stock_target && x<=blind_keep so gap-5 never inverts H=7, x=3 onto hidden.
    {"gap-2",2,3,7,7,7,3,2},{"gap-4",2,3,7,7,7,3,4},{"gap-5",2,3,7,7,7,3,5},
    {"target-6",2,3,7,6,6,3,3},{"target-8",2,3,7,8,8,3,3},{"target-9",2,3,7,9,9,3,3},
    {"tight-7",1,2,7,7,7,2,4},{"tight-8",1,2,7,8,8,2,4},{"tight-9",1,2,7,9,9,2,4},
    {"tight-8-gap5",1,2,7,8,8,2,5},{"tight-7-gap5",1,2,7,7,7,2,5},
    {"tight-8-low",0,2,7,8,8,1,4},{"tight-9-low",0,2,7,9,9,1,5},
    {"tight-8-3",1,3,7,8,8,3,4},{"tight-9-3",1,3,7,9,9,3,4},
    {"tight-10",1,2,7,10,10,2,4},{"very-tight",0,1,7,10,10,1,6}
};
int main(int argc,char**argv) {
    if(argc!=5)return 2;
    int blocks=stoi(argv[2]);uint64_t seed=stoull(argv[3]);Side rival=side_for(argv[1]);
    vector<Table> active{wide_default};
    for(const auto &t:variants)if(string(t.name)!="wide"&&(string(argv[4])=="all"||string(argv[4])==t.name))active.push_back(t);
    vector<Difference> wins(active.size()),effects(active.size());vector<Use>uses(active.size());
    Difference control_wins,selected_vs_buffer;
    for(int i=0;i<blocks;i++){
        double reference=0,buffer=0; Use dummy;
        if(string(argv[4])!="all")for(int seat=0;seat<2;seat++)buffer+=.5*game_value(seat,rival,Rule::buffer,mix(seed+i),dummy);
        for(size_t j=0;j<active.size();j++){
            double result=0;
            for(int seat=0;seat<2;seat++)result+=.5*game_value(seat,rival,Rule::wide,mix(seed+i),uses[j],active[j]);
            if(j==0)reference=result;
            wins[j].add(result);effects[j].add(result-reference);
            if(j+1==active.size()&&string(argv[4])!="all")selected_vs_buffer.add(result-buffer);
        }
        control_wins.add(buffer);
    }
    for(size_t i=0;i<active.size();i++) {
        const auto &t=active[i];const auto &u=uses[i];
        cout<<setprecision(8)<<argv[1]<<","<<t.name<<","<<blocks<<","<<seed<<","<<t.visible_floor<<","<<t.visible_cap<<","<<t.visible_gap<<","<<t.visible_target<<","<<t.stock_target<<","<<t.blind_keep<<","<<t.stock_gap<<","<<wins[i].mean()<<","<<196*wins[i].se()<<","<<100*effects[i].mean()<<","<<196*effects[i].se()<<","<<u.turns<<","<<u.source<<","<<u.drawn<<",";
        if(string(argv[4])!="all"&&i+1==active.size())cout<<control_wins.mean()<<","<<100*selected_vs_buffer.mean()<<","<<196*selected_vs_buffer.se();else cout<<",,";
        cout<<"\n";
    }
}
