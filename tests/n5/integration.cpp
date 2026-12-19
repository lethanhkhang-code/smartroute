#include "sr/manual/DraftImport.h"
#include "sr/manual/Editor.h"
#include "sr/manual/IndexedCatalog.h"
#include "sr/manual/LoadedLegs.h"
#include "sr/manual/SessionPlaces.h"
#include "sr/manual/Validation.h"
#include <cassert>
#include <iostream>

using namespace sr;
using namespace sr::manual;

void reject(const DraftImport& bad,const IPlaces& local) {
    try { validateImport(bad,local); assert(false); }
    catch(const InvalidInput&) {}
}

Place makePlace(const std::string& id,double lat) {
    return Place(id,"Cafe",{lat,106},tagBit(Tag::Cafe),4.5,20,
                 PriceInfo{10,20,30,Source::Verified,"2026-12-15"},Hours::Current,{{480,960}});
}

int main() {
    IndexedCatalog local;
    local.load({makePlace("C",10),makePlace("D",10),makePlace("E",10)});
    DraftImport in;
    in.planId="p1";
    in.sourceRouteId=std::string(64,'a');
    in.draft.trip={"Test","2026-12-20","Home","WALK",{10,106},480,960,15,2,1000};
    in.draft.count=2;
    in.draft.stops[0]={"A",20,std::nullopt,""};
    in.draft.stops[1]={"B",20,std::nullopt,""};
    in.places={makePlace("A",10),makePlace("B",10)};
    in.legs={{"START","A",Travel::available(5)},{"A","B",Travel::available(10)}};
    validateImport(in,local);
    SessionPlaces view(local,in.places);
    LoadedLegs legs;
    legs.load(in.legs);
    Report report=ScheduleValidator{}.check(in.draft,view,legs);
    assert(report.verdict==Verdict::Ok && report.finish==535 && report.knownCost==80);
    assert(!local.find("A") && view.find("A") && !legs.get("B","A").ok());
    ItineraryEditor editor(in.draft);
    Edit e{};
    e.action=Action::SetVisit;
    e.stop.visit=25;
    editor.apply(e);
    assert(in.draft.stops[0].visit==20);
    DraftImport bad=in;
    bad.legs.pop_back();
    reject(bad,local);
    bad=in;
    std::swap(bad.legs[1].from,bad.legs[1].to);
    reject(bad,local);
    bad=in;
    bad.places.pop_back();
    reject(bad,local);
    bad=in;
    bad.legs[1].value=Travel::available(1440);
    reject(bad,local);
    // Diem dau cho qua nua dem. Diem cuoi dong cua lam report.finish rong.
    bad=in;
    bad.places[0]=Place("A","Late",{10,106},tagBit(Tag::Cafe),4.5,20,
                        std::nullopt,Hours::Current,{{1430,1500}});
    reject(bad,local);
    assert(local.size()==3 && editor.current().stops[0].visit==25);
    TopQuery query;
    query.filter.box={9,105,11,107};
    query.filter.tag=Tag::Cafe;
    query.k=3;
    auto options=ReplacementFinder{}.listTop(editor.current(),0,query,Order::RatingDesc,view,legs);
    assert(options.size()==3 && editor.undo() && !editor.undo());
    assert(editor.current().stops[0].visit==20);
    local.add(makePlace("A",11));
    reject(in,local);
    local.remove("A");
    reject(in,local);
    assert(!local.find("A") && local.retired("A"));
    Report missing=ScheduleValidator{}.check(in.draft,local,legs);
    assert(missing.verdict==Verdict::Incomplete);
    std::cout<<"PASS M52 M72 M73 M74 M76 M77 M112 (core)\n";
}
