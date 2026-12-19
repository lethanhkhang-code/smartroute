#include "sr/SaveService.h"
#include "sr/Route.h"
#include "sr/PlanComparator.h"
#include <cassert>
#include <fstream>
#include <iostream>
using namespace sr;
void testOrder() {
    const PlanKey a{20,30,50,{"A","C"},{"B","L"}};
    for (PolicyKind policy : {PolicyKind::Rating,PolicyKind::Balanced,PolicyKind::Cost}) {
        assert(!PlanComparator::isBetter(a,a,policy));
        for (int field=0;field<5;++field) {
            PlanKey b=a;
            if (field==0) --b.q;
            if (field==1) ++b.totalMin;
            if (field==2) ++b.budgetUsed;
            if (field==3) b.ids[1]="D";
            if (field==4) b.meals[1]="M";
            assert(PlanComparator::isBetter(a,b,policy));
            assert(!PlanComparator::isBetter(b,a,policy));
        }
    }
}

void repeatedUndo() {
    Place first("A","Cafe",{10,106},tagBit(Tag::Cafe),4.5,10,
                PriceInfo{10,20,30,Source::Verified,""},Hours::Current,{{480,700}});
    Place last("B","Food",{10,106},tagBit(Tag::Food),4.5,20,
               PriceInfo{20,30,50,Source::UserEstimate,""},Hours::Regular,{{510,700}});
    MealRequirement meal{"L",Tag::Food,{510,600}};
    Route route(200,100,3,480,BudgetMode::Flexible,15,2);
    assert(route.tryAddStop(first,5));
    for (int i=0;i<100;++i) {
        assert(route.tryAddStop(last,5,&meal));
        assert(route.hasEstimate() && route.hasRegularHours() && route.potentialExcess()==60);
        assert(route.covers(tagBit(Tag::Food),{meal}) && route.minutes()==50);
        route.undoLast();
        assert(route.size()==1 && route.lastId()=="A" && route.minutes()==15);
        assert(route.stops()[0].timing.finish==495 && route.stops()[0].travel==5);
        assert(route.budgetUsed()==40 && route.cost()==40 && route.minCost()==20 && route.maxCost()==60);
        assert(!route.hasEstimate() && !route.hasRegularHours() && route.potentialExcess()==0);
        assert(route.covers(tagBit(Tag::Cafe)) && !route.covers(tagBit(Tag::Food),{meal}));
        assert(route.people()==2 && route.departure()==480 && route.mode()==BudgetMode::Flexible);
    }
    route.undoLast();
    assert(route.lastId()==kStartId && !route.size());
    try { route.undoLast(); assert(false); } catch (const std::logic_error&) {}
}

int main(int argc,char** argv) {
    testOrder();
    repeatedUndo();
    if (argc!=2) return 1;
    const std::string path=argv[1];
    JsonRouteRepository repo(path);
    SaveService service(repo);
    const std::string a(64,'a'),b(64,'b');
    const std::string payload=R"({"a":[{"v":"{}"}]})";
    assert(service.save(a,payload)==SaveStatus::Saved);
    assert(service.save(a,payload)==SaveStatus::AlreadySaved);
    assert(service.save(a,"{}")==SaveStatus::IdConflict);
    std::ofstream(path,std::ios::app)<<"not json\nunfinished";
    assert(repo.count()==1 && repo.corruptLines()==2);
    assert(service.save(b,"{}")==SaveStatus::Saved);
    std::string tail;
    std::ifstream backup(path+".corrupt");
    std::getline(backup,tail);
    assert(tail=="unfinished" && repo.count()==2 && repo.corruptLines()==1);
    assert(repo.loadAll()[0].payload==payload);
    try { service.save(b,"{}\n{}"); assert(false); } catch(const InvalidInput&) {}
    for (const char* bad : {R"({"x":"\ud800"})",R"({"x":"\udc00"})",R"({"x":1e9999})",
                            R"({"x":9223372036854775808})",R"({"x":01})"}) {
        try { service.save(b,bad); assert(false); } catch(const InvalidInput&) {}
    }
    assert(service.save(std::string(64,'c'),R"({"x":"\ud83d\ude00"})")==SaveStatus::Saved);
    assert(JsonRouteRepository(path).count()==3);
    Route route(150,500,4,480,BudgetMode::Strict,15,2);
    MealRequirement meal{"B",Tag::Food,{480,600}};
    {
        Place p("X","Food",{10,106},tagBit(Tag::Food),4.5,20,
                PriceInfo{10,20,30,Source::Verified,""},Hours::Current,{{490,610}});
        assert(route.tryAddStop(p,5,&meal));
    }
    assert(route.minutes()==30 && route.budgetUsed()==60 && route.cost()==40);
    assert(route.covers(tagBit(Tag::Food),{meal}) && route.lastId()=="X");
    route.undoLast();
    assert(!route.covers(tagBit(Tag::Food),{meal}) && route.minutes()==0);
    assert(route.budgetUsed()==0 && route.cost()==0 && route.minCost()==0 && route.maxCost()==0);
    PlanKey x{20,30,50,{"X"},{"A"}},y{10,30,40,{"X"},{"B"}};
    assert(PlanComparator::isBetter(x,y,PolicyKind::Balanced));
    assert(PlanComparator::isBetter(y,x,PolicyKind::Cost));
    y=x;
    y.meals[0]="B";
    assert(PlanComparator::isBetter(x,y,PolicyKind::Rating));
    std::cout<<"PASS history tail, conflict, Route undo, meals and order\n";
}
