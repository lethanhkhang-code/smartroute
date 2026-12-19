#include "sr/manual/IndexedCatalog.h"
#include "sr/manual/BoundedHeap.h"
#include "sr/manual/Editor.h"
#include <chrono>
#include <algorithm>
#include <iostream>
#include <random>
#include <stdexcept>

using namespace sr;
using namespace sr::manual;
using Clock = std::chrono::steady_clock;
void check(bool ok){
    if(!ok) throw std::runtime_error("benchmark mismatch");
}
template<class F>
double median(F operation){
    double samples[5];
    for(double& value:samples){
        auto start=Clock::now();
        operation();
        value=std::chrono::duration<double,std::micro>(Clock::now()-start).count();
    }
    std::sort(samples,samples+5);
    return samples[2];
}
bool better(const Place* a,const Place* b){
    if(a->rating()!=b->rating())return a->rating()>b->rating();
    return a->id()<b->id();
}
void run(int n){
    std::mt19937 gen(251218);
    std::vector<Place> data,plain;
    for(int i=0;i<n;i++){
        Coordinates p{10+(gen()%100000)/100000.,106+(gen()%100000)/100000.};
        data.emplace_back("P"+std::to_string(i),"Food",p,TagMask{1},(gen()%51)/10.,30,
                          std::nullopt,Hours::Unknown,Windows{});
    }
    IndexedCatalog catalog;
    auto emit=[n](const char* name,double actual,double control){
        std::cout<<n<<","<<name<<",251218,5,"<<actual<<","<<control<<"\n";
    };
    double t=median([&]{catalog.load(data);});
    emit("bulk",t,median([&]{std::vector<Place> fresh(data);plain.swap(fresh);}));
    check(catalog.consistent());
    std::vector<std::string> ids;
    for(int i=0;i<100;i++)ids.push_back(data[gen()%n].id());
    t=median([&]{for(const auto& id:ids)check(catalog.find(id)!=nullptr);});
    emit("lookup100",t,median([&]{
        for(const auto& id:ids){
            bool found=false;
            for(const Place& p:plain)if(p.id()==id){found=true;break;}
            check(found);
        }
    }));
    Bounds box{10.3,106.2,10.31,106.8};
    PlaceRefs hits;
    t=median([&]{hits=catalog.range(box);});
    emit("range",t,median([&]{
        PlaceRefs ref;
        for(const Place& p:plain)if(box.contains(p.pos()))ref.push_back(&p);
        check(ref.size()==hits.size());
    }));
    for(std::size_t k:{5,10}){
        TopQuery query;
        query.filter.box={10,106,11,107};
        query.k=k;
        t=median([&]{hits=topPlaces(catalog,query,nullptr).items;});
        emit(k==5?"top5":"top10",t,median([&]{
            PlaceRefs ref;
            for(const Place& p:plain)ref.push_back(&p);
            std::sort(ref.begin(),ref.end(),better);
            for(std::size_t i=0;i<k;i++)check(ref[i]->id()==hits[i]->id());
        }));
    }
    int i=0;
    t=median([&]{
        Place p(ids[0],"Food",{11.0,106.1+0.01*i++},1,4.,30,std::nullopt,Hours::Unknown,{});
        check(catalog.update(p.id(),p));
    });
    i=0;
    emit("update_both",t,median([&]{
        Place p(ids[0],"Food",{11.0,106.1+0.01*i++},1,4.,30,std::nullopt,Hours::Unknown,{});
        for(Place& current:plain)if(current.id()==p.id()){current=p;break;}
    }));
    check(catalog.find(ids[0]) && catalog.range({11,106,11,107}).size()==1);
    emit("audit",median([&]{check(catalog.consistent());}),median([&]{
        int count=0;
        for(const Place& p:plain)if(!p.id().empty())++count;
        check(count==n);
    }));
    Draft d{};
    d.trip.title="Demo";
    d.trip.startLabel="Start";
    d.trip.date="2026-12-20";
    d.trip.transport="WALK";
    d.trip.start={10.5,106.7};
    ItineraryEditor editor(d);
    Edit add{};
    add.action=Action::Add;
    add.stop.id=ids[0];
    editor.apply(add);
    Draft saved=editor.current(),current=saved;
    t=median([&]{for(int j=0;j<500;j++)check(editor.undo() && editor.redo());});
    emit("undo_redo500",t,median([&]{
        for(int j=0;j<500;j++){
            current=d;
            current=saved;
            check(current.stops[0].id==ids[0]);
        }
    }));
}
int main(){
    std::cout<<"n,operation,seed,runs,team_median_us,control_median_us\n";
    for(int n:{1000,10000,100000})run(n);
}
