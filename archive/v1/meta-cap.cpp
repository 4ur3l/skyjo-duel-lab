// Final comparison of absolute stock-card keep ceilings suggested by independent rank replays.
#define SKYJO_META_LIBRARY
#include "meta-play.cpp"
int main(int argc,char**argv){
    if(argc!=5)return 2;
    const Table t={"tight-7-gap5",1,2,7,7,7,2,5};
    int n=stoi(argv[2]);uint64_t first=stoull(argv[3]);auto opp=side_for(argv[1]);
    vector<int> caps=(string(argv[4])=="search")?vector<int>{12,2,3,4,5,6}:vector<int>{12,stoi(argv[4])};
    const bool test=string(argv[4])!="search";
    vector<Difference> w(caps.size()),d(caps.size()),db(caps.size());vector<Use> use(caps.size());Difference bw;
    for(int i=0;i<n;i++){
        double ref=0,b=0;Use dummy;
        if(test)for(int seat=0;seat<2;seat++)b+=.5*game_value(seat,opp,Rule::buffer,mix(first+i),dummy);
        bw.add(b);
        for(size_t j=0;j<caps.size();j++){
            double v=0;for(int seat=0;seat<2;seat++)v+=.5*game_value(seat,opp,Rule::wide,mix(first+i),use[j],t,caps[j]);
            if(!j)ref=v;
            w[j].add(v);d[j].add(v-ref);db[j].add(v-b);
        }
    }
    for(size_t j=0;j<caps.size();j++){
        cout<<setprecision(9)<<argv[1]<<","<<caps[j]<<","<<n<<","<<first<<","<<w[j].mean()<<","<<196*w[j].se()<<","<<100*d[j].mean()<<","<<196*d[j].se()<<",";
        if(test)cout<<bw.mean()<<","<<100*db[j].mean()<<","<<196*db[j].se();else cout<<",,";
        cout<<","<<use[j].turns<<","<<use[j].source<<","<<use[j].drawn<<"\n";
    }
}
