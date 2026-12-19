#include "sr/manual/ManualStore.h"
#include "sr/manual/Editor.h"
#include <cassert>
#if defined(_MSC_VER) && defined(_DEBUG)
#include <crtdbg.h>
#endif
#include "N5Snapshot.h"
#include <filesystem>
#include <fstream>
#include <iostream>
using namespace sr;
using namespace sr::manual;
namespace fs = std::filesystem;

Snapshot sample() {
    Snapshot s;
    s.draft.trip = {"Test","2026-12-20","Home","WALK",{10,106},480,1080,15,2,90000};
    s.draft.stops[0] = {"A",30,std::nullopt,"lunch"};
    s.draft.stops[1] = {"B",10,50,""};
    s.draft.count = 2;
    s.sourceRouteId = std::string(64,'a');
    s.savedPlaces.emplace_back("A","A\nB",Coordinates(10,106),tagBit(Tag::Food),4.5,30,
        PriceInfo{10,20,30,Source::Verified,"2026-12-18"},Hours::Current,Windows{{480,700}});
    s.lastReport = {Verdict::Warning,{}, {Issue::LongWait},40,0,565};
    s.lastReport.rows.push_back({"A",490,20,510,540,40,Source::Verified,std::nullopt,{Issue::LongWait}});
    return s;
}

std::string state(const Draft& draft) {
    Snapshot s;
    s.draft = draft;
    return storage::encode(s).dump();
}

void fullHistory() {
    Draft start;
    start.trip=sample().draft.trip;
    ItineraryEditor editor(start);
    std::vector<std::string> states{state(start)};
    Edit edit{};
    edit.action=Action::Add;
    for (const char* id : {"A","B","C"}) {
        edit.index=editor.current().count;
        edit.stop={id,10,20,"meal"};
        editor.apply(edit);
        states.push_back(state(editor.current()));
    }
    edit.action=Action::Move;
    edit.index=0;
    edit.to=2;
    editor.apply(edit);
    assert(editor.current().stops[2].id=="A");
    states.push_back(state(editor.current()));
    edit.action=Action::Replace;
    edit.stop={"D",20,40,""};
    editor.apply(edit);
    states.push_back(state(editor.current()));
    edit.action=Action::Remove;
    edit.index=1;
    editor.apply(edit);
    assert(editor.current().count==2 && editor.current().stops[0].id=="D");
    states.push_back(state(editor.current()));
    for (std::size_t i=states.size()-1;i>0;--i)
        assert(editor.undo() && state(editor.current())==states[i-1]);
    assert(!editor.undo());
    for (std::size_t i=1;i<states.size();++i)
        assert(editor.redo() && state(editor.current())==states[i]);
    assert(!editor.redo() && editor.undo());
    editor=ItineraryEditor(sample().draft);
    assert(!editor.undo() && !editor.redo() && state(editor.current())==state(sample().draft));
}

void edits() {
    fullHistory();
    ItineraryEditor ed(sample().draft);
    assert(!ed.undo() && !ed.redo());
    Edit e{};
    e.action=Action::Move;
    e.to=1;
    ed.apply(e);
    assert(ed.current().stops[0].id=="B");
    assert(ed.undo());
    e.action=Action::Replace;
    e.stop=ed.current().stops[1];
    try { ed.apply(e); assert(false); } catch(const InvalidInput&) {}
    e.stop=ed.current().stops[0];
    ed.apply(e);
    assert(ed.redo() && ed.undo());
    e.action=Action::SetVisit;
    e.stop.visit=5;
    ed.apply(e);
    assert(!ed.redo() && ed.current().stops[0].visit==5);
    e.action=Action::SetPrice;
    e.stop.estimate=25;
    ed.apply(e);
    assert(ed.current().stops[0].estimate==25 && ed.current().stops[0].meal=="lunch");
    e.action=Action::Remove;
    ed.apply(e);
    assert(ed.current().count==1);
    e.action=Action::Add;
    e.index=1;
    ed.apply(e);
    e.action=Action::SetTrip;
    e.trip=ed.current().trip;
    e.trip.people=4;
    ed.apply(e);
    assert(ed.current().trip.people==4 && ed.current().stops[1].id=="A");
    e.action=Action::Replace;
    e.stop.id="C";
    ed.apply(e);
    assert(ed.current().stops[1].id=="C");
    for (int i=2;i<20;++i) {
        e.action=Action::Add;
        e.index=i;
        e.stop.id=std::to_string(i);
        ed.apply(e);
    }
    e.stop.id="extra";
    try { ed.apply(e); assert(false); } catch(const InvalidInput&) {}
    assert(ed.current().count==20 && ed.undo() && ed.current().count==19);
    std::cout<<"PASS M44-M47 edits and capacity\n";
}

int main(int argc,char** argv) {
#if defined(_MSC_VER) && defined(_DEBUG)
    // Ghi loi ra stderr de CTest thu duoc chan doan, khong cho hop thoai Windows.
    _CrtSetReportMode(_CRT_ASSERT,_CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_ASSERT,_CRTDBG_FILE_STDERR);
    _set_error_mode(_OUT_TO_STDERR);
    _set_abort_behavior(0,_WRITE_ABORT_MSG | _CALL_REPORTFAULT);
#endif
    if (argc<2) return 1;
    ManualStore store(argv[1]);
    Snapshot s=sample();
    if (argc==3) {
        if (std::string(argv[2])=="allocate") std::cout<<store.allocateId();
        else {
            s.draftId=argv[2];
            std::cout<<toString(store.save(s,true).status);
        }
        return 0;
    }
    edits();
    assert(!store.load("D999999"));
    s.draftId=store.allocateId();
    assert(s.draftId=="D000001" && store.list().empty());
    assert(store.save(s,false).status==SaveStatus::SaveFailed && !store.load(s.draftId));
    assert(store.save(s,true).revision==1);
    assert(store.save(s,true).status==SaveStatus::AlreadySaved);
    s.draft.trip.title="changed";
    assert(store.save(s,true).status==SaveStatus::IdConflict);
    s.revision=1;
    assert(store.save(s,true).revision==2);
    assert(store.save(s,true).status==SaveStatus::AlreadySaved);
    assert(store.rename(s.draftId,1,"bad",true).status==SaveStatus::IdConflict);
    assert(store.rename(s.draftId,2,"ok",true).revision==3);
    assert(store.rename(s.draftId,3,"ok",true).status==SaveStatus::AlreadySaved);
    std::string id=store.copy(s.draftId,3,true);
    assert((store.list()==std::vector<std::string>{s.draftId,id}));
    s.savedPlaces.clear();
    auto snap=store.load(id);
    assert(snap && snap->revision==1 && snap->savedPlaces.at(0).name()=="A\nB");
    assert(snap->lastReport.rows.at(0).wait==20 && snap->sourceRouteId==s.sourceRouteId);
    assert(store.remove(s.draftId,3,false)==SaveStatus::SaveFailed);
    assert(store.copy(s.draftId,3,false).empty());
    assert(store.rename(s.draftId,3,"ignored",false).status==SaveStatus::SaveFailed);
    try { store.load("../bad"); assert(false); } catch(const InvalidInput&) {}
    assert(store.remove(s.draftId,2,true)==SaveStatus::IdConflict);
    assert(store.remove(s.draftId,3,true)==SaveStatus::Saved);
    assert(!store.load(s.draftId) && store.list().size()==1);
    assert(ManualStore(argv[1]).allocateId()=="D000003");
    fs::path file=fs::path(argv[1])/"drafts"/(id+".json");
    std::ifstream input(file,std::ios::binary);
    std::string before;
    std::getline(input,before);
    input.close();
    fs::create_directory(file.string()+".tmp");
    snap->draft.trip.title="blocked";
    assert(store.save(*snap,true).status==SaveStatus::SaveFailed);
    assert(store.load(id)->draft.trip.title=="ok");
    std::string after;
    std::getline(std::ifstream(file,std::ios::binary),after);
    assert(before==after);
    std::ofstream(file)<<"{\"revision\":99,"<<before.substr(1);
    try { store.load(id); assert(false); } catch(const DataError&) {}
    assert(store.save(*snap,true).status==SaveStatus::SaveFailed);
    std::ofstream(file)<<std::string(200,'[')<<std::string(200,']');
    try { store.load(id); assert(false); } catch(const DataError&) {}
    std::ofstream(file)<<"{bad";
    try { store.load(id); assert(false); } catch(const DataError&) {}
    assert(store.save(*snap,true).status==SaveStatus::SaveFailed);
    assert(fs::file_size(file)==4);
    std::cout<<"PASS M48-M50 M52(snapshot) M93-M95 write failure corruption\n";
}

