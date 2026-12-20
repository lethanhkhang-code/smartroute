#include "sr/manual/Session.h"
#include "sr/manual/CatalogAdmin.h"
#include "N5Snapshot.h"

namespace sr::manual {
namespace {
using J = nlohmann::json;
using storage::optionalValue;

// Kiem kieu truoc khi nlohmann chuyen so thuc, bool hoac so qua lon sang int.
void requireUInt(const J& n, std::uint64_t limit=INT32_MAX) {
    if (!n.is_number_integer() || n<0 || n.get<std::uint64_t>()>limit) throw InvalidInput("integer range");
}

void validateFields(const J& obj) {
    if (!obj.is_object()) throw InvalidInput("object");
    for (const char* k:{"departure","deadline","party_size","max_wait_minutes","visit_minutes",
                        "minutes","page","k","index","to_index","start","end"})
        if (obj.contains(k)) requireUInt(obj.at(k));
    if (obj.contains("revision")) requireUInt(obj.at("revision"),UINT64_MAX);
    for (const char* k:{"budget","estimate","min","max","expected"})
        if (obj.contains(k) && !obj.at(k).is_null()) requireUInt(obj.at(k),INT64_MAX);
    for (const char* k:{"lat","lng","start_lat","start_lng"})
        if (obj.contains(k) && !obj.at(k).is_number()) throw InvalidInput("coordinate");
    if (obj.contains("rating") && !obj["rating"].is_null() && !obj["rating"].is_number())
        throw InvalidInput("rating");
    for (const char* k:{"confirmed","discard","exclude_selected"})
        if (obj.contains(k) && !obj.at(k).is_boolean()) throw InvalidInput("boolean");
    for (const char* k:{"places","legs","stops","tags","pairs","bounds","meal_windows","candidates"})
        if (obj.contains(k) && !obj.at(k).is_array()) throw InvalidInput("array");
    if (obj.contains("bounds")) {
        if (obj["bounds"].size()!=4) throw InvalidInput("bounds");
        for (const J& v:obj["bounds"]) if(!v.is_number()) throw InvalidInput("bounds");
    }
    if (obj.contains("windows") && !obj["windows"].is_array() &&
        !(obj["windows"].is_null() && obj.value("hours_source","")=="UNKNOWN"))
        throw InvalidInput("windows");
    if (obj.contains("windows")) for (const J& w:obj["windows"]) {
        if (!w.is_array() || w.size()!=2) throw InvalidInput("window");
        requireUInt(w[0]);
        requireUInt(w[1]);
    }
    if (obj.contains("pairs")) for (const J& pair:obj["pairs"])
        if (!pair.is_array() || pair.size()!=2 || !pair[0].is_string() || !pair[1].is_string())
            throw InvalidInput("pair");
}

void checkInput(const J& q) {
    validateFields(q);
    for (const char* k:{"trip","stop","place"}) if(q.contains(k)) validateFields(q.at(k));
    for (const char* k:{"places","stops","legs","meal_windows","candidates"})
        if(q.contains(k)) for(const J& row:q.at(k)) validateFields(row);
}

void updateTravel(const Trip& before, const Trip& after, LoadedLegs& legs) {
    if (before.transport!=after.transport || before.date!=after.date || before.departure!=after.departure)
        legs.clear();
    else if (before.start!=after.start) legs.invalidate(kStartId);
    if (bool(before.destination)!=bool(after.destination) ||
        (before.destination && after.destination && *before.destination!=*after.destination)) legs.invalidate("END");
}

Place parsePlace(const J& p) {
    TagMask tags = 0;
    for (const auto& tag : p.at("tags")) tags |= tagBit(parseTag(tag));
    Windows windows;
    if (p.contains("windows")) for (const auto& w : p.at("windows"))
        windows.push_back({w.at(0),w.at(1)});
    std::optional<PriceInfo> price;
    if (p.contains("price") && !p.at("price").is_null()) {
        const auto& x = p.at("price");
        validateFields(x);
        price = PriceInfo{x.at("min"),x.at("expected"),x.at("max"),
                          parseSource(x.at("source")),x.value("checked_on","")};
    }
    return Place(p.at("id"),p.at("name"),Coordinates(p.at("lat"),p.at("lng")),tags,
        optionalValue<double>(p.value("rating",J(nullptr))),p.at("visit_minutes"),
        price,parseHours(p.at("hours_source")),windows);
}

J placeJson(const Place& p) {
    J j = storage::encodePlace(p);
    j["tags"] = J::array();
    for (unsigned i=0;i<8;++i)
        if (p.has(static_cast<Tag>(i))) j["tags"].push_back(toString(static_cast<Tag>(i)));
    j["hours_source"] = j.at("hours");
    j["visit_minutes"] = p.visit();
    j.erase("visit");
    j.erase("hours");
    if (p.price()) {
        const auto& v = *p.price();
        j["price"] = {{"min",v.low},{"expected",v.expected},{"max",v.high},
                      {"source",toString(v.source)},{"checked_on",v.checkedOn}};
    }
    return j;
}

Trip trip(const J& t) {
    Trip result{t.at("title"),t.at("date"),t.at("start_label"),t.at("transport"),
        Coordinates(t.at("start_lat"),t.at("start_lng")),t.at("departure"),t.at("deadline"),
        t.value("max_wait_minutes",15),t.value("party_size",1),
        optionalValue<Money>(t.value("budget",J(nullptr))),t.value("note","")};
    if (t.contains("destination") && !t.at("destination").is_null()) {
        const auto& end=t.at("destination");
        if (!end.at("lat").is_number() || !end.at("lng").is_number()) throw InvalidInput("destination coordinate");
        result.destination=Coordinates(end.at("lat"),end.at("lng"));
        result.destinationLabel=end.at("label").get<std::string>();
    }
    return result;
}

Stop stop(const J& s) {
    return {s.at("id"),s.at("visit_minutes"),optionalValue<Money>(s.value("estimate",J(nullptr))),s.value("meal",""),s.value("note","")};
}

std::vector<LegInput> parseLegs(const J& input) {
    std::vector<LegInput> rows;
    for (const auto& r : input) {
        const std::string status = r.at("status");
        Travel t = Travel::missing();
        if (status=="OK") t=Travel::available(r.at("minutes"));
        else if (status=="NO_ROUTE") t=Travel::noRoute();
        else if (status=="SNAP_FAILED") t=Travel::snapFailed();
        else if (status!="MISSING") throw InvalidInput("leg status");
        rows.push_back({r.at("from"),r.at("to"),t});
    }
    return rows;
}

J reportJson(const Report& r) {
    static const char* verdict[]={"OK","WARNING","INCOMPLETE","CONFLICT"};
    static const char* issues[]={"MISSING_PLACE","MISSING_TRAVEL","NO_ROUTE","UNKNOWN_HOURS",
        "CLOSED","LONG_WAIT","LATE","UNKNOWN_PRICE","OVER_BUDGET"};
    J j=storage::encodeReport(r);
    j["verdict"]=verdict[static_cast<int>(r.verdict)];
    j["known_cost"]=r.knownCost;
    j["unknown_count"]=r.unknownCount;
    for (auto& item : j["issues"]) item=issues[item.get<int>()];
    for (auto& row : j["rows"]) {
        for (auto& item : row["issues"]) item=issues[item.get<int>()];
        row["group_cost"]=row["cost"];
        row["short_by"]=row["short"];
        row["price_source"]=nullptr;
        if (!row["source"].is_null()) row["price_source"]=toString(row["source"].get<Source>());
    }
    return j;
}

J draftJson(const Draft& d, const IPlaces& view) {
    const Trip& t=d.trip;
    J trip={{"title",t.title},{"date",t.date},{"start_label",t.startLabel},
        {"start_lat",t.start.lat()},{"start_lng",t.start.lng()},{"transport",t.transport},
        {"departure",t.departure},{"deadline",t.deadline},{"party_size",t.people},
        {"budget",storage::pack(t.budget)},{"max_wait_minutes",t.maxWait}};
    if (!t.note.empty()) trip["note"]=t.note;
    if (t.destination) trip["destination"]={{"label",t.destinationLabel},{"lat",t.destination->lat()},{"lng",t.destination->lng()}};
    J stops=J::array();
    for (std::size_t i=0;i<d.count;++i) {
        const Stop& s=d.stops[i];
        J row={{"id",s.id},{"visit_minutes",s.visit},{"estimate",storage::pack(s.estimate)},{"meal",s.meal}};
        if (!s.note.empty()) row["note"]=s.note;
        const Place* p=view.find(s.id);
        if(p) row["place"]=placeJson(*p);
        stops.push_back(row);
    }
    return {{"trip",trip},{"stops",stops}};
}

std::size_t indexOf(const J& n) {
    if (!n.is_number_integer() || n < 0 || n > 2147483647) throw InvalidInput("index");
    return n.get<std::size_t>();
}
}

// CatalogStore doc gio mo cua theo ngay. Chi doi chi muc sau khi doc thanh cong.
void Session::selectDay(const std::string& date) {
    if (persistent_ && date!=catalogDate_) {
        CatalogAdmin admin(catalog_,files_,catalogDate_);
        admin.load(date);
    }
}

std::string Session::handle(const std::string& line) {
    try {
        J q=J::parse(line);
        checkInput(q);
        const std::string op=q.at("op");
        if (!q.is_object()) throw InvalidInput("object expected");
        const bool confirmed=q.value("confirmed",false);
        J out={{"status","OK"}};
        CatalogAdmin admin(catalog_,files_,catalogDate_);
        SessionPlaces view(simulated_?demo_:catalog_,imported_);
        const Draft* draft=editor_ ? &editor_->current() : nullptr;
        if (op=="session.state") out["active"]=draft!=nullptr;
        else if (op=="catalog.demo") {
            std::vector<Place> mock;
            for (const J& p:q.at("places")) mock.push_back(parsePlace(p));
            demo_.load(mock);
        }
        else if (op=="catalog.session") {
            if (editor_) throw InvalidInput("close draft first");
            std::vector<Place> items;
            for (const J& p:q.at("places")) items.push_back(parsePlace(p));
            catalog_.load(items);
            catalogDate_=q.at("date");
            persistent_=false;
            legs_.clear();
            out["size"]=catalog_.size();
        }
        else if (op=="health") out["version"]="2.5";
        else if (op=="catalog.import" || op=="catalog.load") {
            if (editor_) throw InvalidInput("close draft first");
            if (op=="catalog.import") {
                std::vector<Place> items;
                for (const auto& p:q.at("places")) items.push_back(parsePlace(p));
                admin.importInitial(q.at("date"),items,confirmed);
            } else admin.load(q.at("date"));
            persistent_=true;
            out["size"]=catalog_.size();
            legs_.clear();
        } else if (op=="place.get") {
            auto p=view.find(q.at("id"));
            if (!p) return R"({"status":"ERROR","code":"NOT_FOUND"})";
            out["place"]=placeJson(*p);
        } else if (op=="place.add" || op=="place.update" || op=="place.remove") {
            if (simulated_) throw InvalidInput("read-only demo catalog");
            const std::string id=op=="place.add" ? q.at("place").at("id") : q.at("id");
            if (op=="place.add") admin.add(parsePlace(q.at("place")));
            else {
                const Place* old=catalog_.find(id);
                if (!old) return R"({"status":"ERROR","code":"NOT_FOUND"})";
                bool invalidate=true;
                if (op=="place.update") {
                    Place next=parsePlace(q.at("place"));
                    invalidate=old->pos()!=next.pos();
                    out["changed"]=admin.update(id,next);
                } else out["changed"]=admin.remove(id,confirmed);
                if (invalidate) {
                    legs_.invalidate(id);
                    entered_.invalidate(id);
                }
            }
            out["id"]=id;
            out["size"]=catalog_.size();
        } else if (op=="place.range" || op=="place.top" || op=="alternatives") {
            bool useTop=op=="place.top" || (op=="alternatives" && q.value("mode","PAGE")=="TOP");
            if (useTop && (!q.contains("rank") || !q.contains("k"))) throw InvalidInput("rank and k");
            if (!useTop && (q.contains("rank") || q.contains("k"))) throw InvalidInput("PAGE");
            const auto& b=q.at("bounds");
            PlaceFilter filter;
            filter.box={b.at(0),b.at(1),b.at(2),b.at(3)};
            if (q.contains("tag")) filter.tag=parseTag(q.at("tag"));
            filter.text=q.value("text","");
            if (q.contains("page") && (op=="place.top" || (op=="alternatives" && q.value("mode","PAGE")=="TOP")))
                throw InvalidInput("TOP does not accept page");
            filter.page=indexOf(q.value("page",J(1)));
            filter.excludeSelected=q.value("exclude_selected",false);
            const std::string rank=q.value("rank","RATING_DESC");
            if (rank!="PRICE_ASC" && rank!="RATING_DESC") throw InvalidInput("rank");
            TopQuery top{filter,rank=="PRICE_ASC"?TopOrder::PriceAsc:TopOrder::RatingDesc,indexOf(q.value("k",J(10)))};
            out["ids"]=J::array();
            if (op=="alternatives") {
                if (!draft || !filter.tag) throw InvalidInput("draft and tag required");
                const std::string order=q.at("order"),mode=q.value("mode","PAGE");
                if (mode!="TOP" && mode!="PAGE") throw InvalidInput("mode");
                if (order!="PRICE_ASC" && order!="RATING_DESC" && order!="TRAVEL_ASC") throw InvalidInput("order");
                Order o=order=="TRAVEL_ASC"?Order::TravelAsc:order=="PRICE_ASC"?Order::PriceAsc:Order::RatingDesc;
                auto i=indexOf(q.at("index"));
                auto options=mode=="TOP"?replacements_.listTop(*draft,i,top,o,view,legs_):
                                          replacements_.list(*draft,i,filter,o,view,legs_);
                out["options"]=J::array();
                for (const auto& alt:options) {
                    out["ids"].push_back(alt.id);
                    const J preview=reportJson(alt.preview);
                    out["previews"].push_back(preview);
                    out["options"].push_back({{"id",alt.id},{"place",placeJson(*view.find(alt.id))},{"preview",preview}});
                }
            } else {
                auto emit=[&](const auto& result){
                    out["total"]=result.total;
                    for (auto p:result.items) {
                        out["ids"].push_back(p->id());
                        out["places"].push_back(placeJson(*p));
                    }
                };
                if (op=="place.top") emit(topPlaces(view,top,draft));
                else emit(selectPlaces(view,filter,draft));
            }
        } else if (op=="draft.create" || op=="draft.import" || op=="draft.open") {
            if (dirty_ && !q.value("discard",false)) throw InvalidInput("unsaved draft");
            Snapshot next;
            LoadedLegs edges;
            if (op=="draft.open") {
                auto loaded=store_.load(q.at("draft_id"));
                if (!loaded) return R"({"status":"ERROR","code":"NOT_FOUND"})";
                next=*loaded;
            } else {
                if (q.contains("origin")) next.origin=q.at("origin").dump();
                next.draft.trip=trip(q.at("trip"));
                for (const auto& s:q.at("stops")) {
                    if (next.draft.count==kCapacity) throw InvalidInput("too many stops");
                    next.draft.stops[next.draft.count++]=stop(s);
                }
                if (op=="draft.create" && q.contains("places")) {
                    for (const auto& p:q.at("places")) {
                        if (next.savedPlaces.size()>=kCapacity) throw InvalidInput("place count");
                        Place item=parsePlace(p);
                        for (const Place& old:next.savedPlaces)
                            if (old.id()==item.id()) throw InvalidInput("duplicate place");
                        if (catalog_.find(item.id()) || catalog_.retired(item.id())) throw InvalidInput("ID_CONFLICT");
                        next.savedPlaces.push_back(std::move(item));
                    }
                }
                if (op=="draft.import") {
                    if (!confirmed) throw InvalidInput("confirmation required");
                    for (const auto& p:q.at("places")) next.savedPlaces.push_back(parsePlace(p));
                    auto rows=parseLegs(q.at("legs"));

                    next.sourceRouteId=q.value("source_route_id","");
                    validateImport({q.at("plan_id"),next.sourceRouteId,next.draft,next.savedPlaces,rows},catalog_);
                    edges.load(rows);
                    // Bo ung vien H2 chi ton tai trong phien. Khong nhan ID trung.
                    if (q.contains("candidates")) {
                        for (const J& row:q.at("candidates")) {
                            if (next.savedPlaces.size()>=kCapacity) throw InvalidInput("candidate count");
                            Place p=parsePlace(row);
                            for (const Place& old:next.savedPlaces)
                                if (p.id()==old.id()) throw InvalidInput("ID_CONFLICT");
                            if (!catalog_.find(p.id()) && !catalog_.retired(p.id()))
                                next.savedPlaces.push_back(p);
                        }
                    }
                }
            }
            next.draft.validateShape();
            const bool demo=!next.origin.empty() && J::parse(next.origin).value("demo",false);
            if (!demo) selectDay(next.draft.trip.date);
            SessionPlaces candidate(demo?demo_:catalog_,next.savedPlaces);
            LoadedLegs restored;
            if (op=="draft.open" && !next.origin.empty()) {
                J meta=J::parse(next.origin);
                // Chi dung lai chang thu cong khi toa do hai dau van khop.
                for (const J& row:meta["manual_legs"]) {
                    const Place* from=candidate.find(row.at("from"));
                    const Place* to=candidate.find(row.at("to"));
                    const bool isEnd=row.at("to")=="END" && bool(next.draft.trip.destination);
                    if ((!to && !isEnd) || (!from && row.at("from")!=kStartId)) continue;
                    Coordinates start=from ? from->pos() : next.draft.trip.start;
                    Coordinates end=isEnd ? *next.draft.trip.destination : to->pos();
                    if (start!=Coordinates(row.at("a"),row.at("b")) ||
                        end!=Coordinates(row.at("c"),row.at("d"))) continue;
                    validateFields(row);
                    restored.upsert(parseLegs(J::array({row})));
                }
                edges=restored;
            }
            validator_.check(next.draft,candidate,edges);
            ItineraryEditor prepared(next.draft);
            if (next.draftId.empty()) next.draftId=store_.allocateId();
            entered_=std::move(restored);
            editor_=std::move(prepared);
            simulated_=demo;
            origin_=std::move(next.origin);
            legs_=std::move(edges);
            imported_=std::move(next.savedPlaces);
            activeId_=next.draftId;
            sourceRouteId_=next.sourceRouteId;
            revision_=next.revision;
            dirty_=op!="draft.open";
            out["revision"]=revision_;
        } else if (op=="draft.list") {
            const auto ids=store_.list();
            out["ids"]=ids;
            out["items"]=J::array();
            const std::size_t first=0;
            for (std::size_t i=first;i<ids.size();++i) {
                auto snap=store_.load(ids[i]);
                if (!snap) continue;
                const auto& saved=snap->draft;
                J names=J::array();
                bool demo=!snap->origin.empty() && J::parse(snap->origin).value("demo",false);
                SessionPlaces restored(demo?demo_:catalog_,snap->savedPlaces);
                for (std::size_t j=0;j<saved.count;++j) {
                    const auto& id=saved.stops[j].id;
                    const auto* p=restored.find(id);
                    names.push_back(p ? p->name() : id);
                }
                out["items"].push_back({{"id",ids[i]},{"date",saved.trip.date},
                    {"title",saved.trip.title},{"stops",names},{"revision",snap->revision},
                    {"cost",snap->lastReport.knownCost}});
            }
        }
        else if (op=="draft.close") {
            if (dirty_ && !q.value("discard",false)) throw InvalidInput("unsaved draft");
            editor_.reset();
            imported_.clear();
            activeId_.clear();
            sourceRouteId_.clear();
            origin_.clear();
            simulated_=false;
            revision_=0;
            dirty_=false;
            legs_.clear();
        } else if (op=="draft.copy" || op=="draft.rename" || op=="draft.delete" || op=="draft.remove") {
            if (!confirmed) throw InvalidInput("confirmation required");
            const std::string id=q.at("draft_id");
            const std::uint64_t rev=q.at("revision");
            out["draft_id"]=id;
            if (op=="draft.copy") {
                out["draft_id"]=store_.copy(id,rev,confirmed);
                out["revision"]=1;
            }
            else if (id==activeId_) throw InvalidInput("close draft first");
            else if (op=="draft.rename") {
                const auto result=store_.rename(id,rev,q.at("title"),confirmed);
                out["status"]=toString(result.status);
                out["revision"]=result.revision;
            } else out["status"]=toString(store_.remove(id,rev,confirmed));
        }
        else if (op=="legs.clear") {
            legs_.clear();
            entered_.clear();
        }
        else if (op=="legs.load") {
            legs_.load(parseLegs(q.at("legs")));
            entered_.clear();
        }
        else if (op=="legs.upsert") {
            const bool manual=q.value("manual",false);
            auto rows=parseLegs(q.at("legs"));
            legs_.upsert(rows);
            if (manual) {
                entered_.upsert(rows);
                dirty_=true;
            }
        }
        else if (op=="legs.missing") {
            out["pairs"]=J::array();
            for (const auto& pair:q.at("pairs"))
                if (legs_.get(pair.at(0),pair.at(1)).status()==Status::Missing)
                    out["pairs"].push_back(pair);
        } else if (!draft) throw InvalidInput("no draft");
        else if (op=="check") out.update(reportJson(validator_.check(*draft,view,legs_)));
        else if (op=="edit") {
            const std::string action=q.at("action");
            Edit e{};
            if (action!="SET_TRIP" && !q.contains("index")) throw InvalidInput("index");
            if (q.contains("stop") && (action=="SET_VISIT" || action=="SET_PRICE")) {
                std::string field=action=="SET_VISIT"?"visit_minutes":"estimate";
                q[field]=q.at("stop").at(field);
            }
            e.index=indexOf(q.value("index",J(0)));
            if (action=="MOVE") {e.action=Action::Move; e.to=indexOf(q.at("to"));}
            else if (action=="REMOVE") e.action=Action::Remove;
            else if (action=="ADD" || action=="REPLACE") {
                e.action=action=="ADD"?Action::Add:Action::Replace;
                e.stop=stop(q.at("stop"));
                if (!view.find(e.stop.id)) throw InvalidInput("unknown place");
            } else if (action=="SET_VISIT") {e.action=Action::SetVisit; e.stop.visit=q.at("visit_minutes");}
            else if (action=="SET_NOTE") {e.action=Action::SetNote; e.stop.note=q.at("note");}
            else if (action=="SET_PRICE") {e.action=Action::SetPrice; e.stop.estimate=optionalValue<Money>(q.at("estimate"));}
            else if (action=="SET_TRIP") {e.action=Action::SetTrip; e.trip=trip(q.at("trip"));}
            else throw InvalidInput("action");
            const Draft before=*draft;
            // Thu tren mot nhap nho, khong sao chep hai stack. Bat tran tien truoc khi ghi lich su.
            ItineraryEditor trial(before);
            trial.apply(e);
            const bool changed=trial.canUndo();
            if (changed) {
                validator_.check(trial.current(),view,legs_);
                if (!simulated_) selectDay(trial.current().trip.date);
                editor_->apply(e);
                updateTravel(before.trip,draft->trip,entered_);
                updateTravel(before.trip,draft->trip,legs_);
                dirty_=true;
            }
            out["changed"]=changed;
        } else if (op=="undo" || op=="redo") {
            const Trip before=draft->trip;
            if (!simulated_) selectDay(editor_->historyTarget(op=="undo").trip.date);
            bool changed=op=="undo"?editor_->undo():editor_->redo();
            updateTravel(before,draft->trip,legs_);
            updateTravel(before,draft->trip,entered_);
            dirty_=dirty_ || changed;
            out["changed"]=changed;
        } else if (op=="draft.save") {
            if (!confirmed) throw InvalidInput("confirmation required");
            if (q.contains("draft_id") && q.at("draft_id")!=activeId_) throw InvalidInput("ID_CONFLICT");
            if (activeId_.empty()) throw DataError("missing active id");
            Snapshot snap{activeId_,q.at("revision"),sourceRouteId_,*draft,{},validator_.check(*draft,view,legs_)};
            // Chi luu ban chup cua diem nhap dang co trong lich.
            for (const Place& p:imported_) {
                for (std::size_t i=0;i<draft->count;++i)
                    if (draft->stops[i].id==p.id()) snap.savedPlaces.push_back(p);
            }
            J meta=origin_.empty() ? J::object() : J::parse(origin_);
            meta.erase("manual_legs");
            std::string previous=kStartId;
            Coordinates pos=draft->trip.start;
            for (std::size_t i=0;i<draft->count;++i) {
                const std::string& id=draft->stops[i].id;
                const Place* point=view.find(id);
                // Chang mo phong duoc luu de mo lai dung phut cua ma tran H2.
                Travel t=simulated_ ? legs_.get(previous,id) : entered_.get(previous,id);
                if (point && t.ok() && (previous==kStartId || view.find(previous))) {
                    meta["manual_legs"].push_back({{"from",previous},{"to",id},{"status","OK"},
                        {"minutes",t.minutes()},{"a",pos.lat()},{"b",pos.lng()},
                        {"c",point->pos().lat()},{"d",point->pos().lng()}});
                }
                if (point) pos=point->pos();
                previous=id;
            }
            if (draft->trip.destination) {
                const Travel t=simulated_?legs_.get(previous,"END"):entered_.get(previous,"END");
                if (t.ok() && (previous==kStartId || view.find(previous))) {
                    const auto& end=*draft->trip.destination;
                    meta["manual_legs"].push_back({{"from",previous},{"to","END"},{"status","OK"},
                        {"minutes",t.minutes()},{"a",pos.lat()},{"b",pos.lng()},{"c",end.lat()},{"d",end.lng()}});
                }
            }
            if (!meta.empty()) snap.origin=meta.dump();
            if (snap.revision!=revision_ && (revision_==0 || snap.revision!=revision_-1))
                throw InvalidInput("ID_CONFLICT");
            auto result=store_.save(snap,true);
            out["status"]=toString(result.status);
            if (result.status==SaveStatus::Saved || result.status==SaveStatus::AlreadySaved) {
                revision_=result.revision;
                dirty_=false;
            }
            out["draft_id"]=activeId_;
            out["revision"]=revision_;
        } else throw InvalidInput("unsupported operation");
        if (out["status"]=="ID_CONFLICT" || out["status"]=="SAVE_FAILED")
            return J{{"status","ERROR"},{"code",out["status"]}}.dump();
        if (op=="session.state" || op=="draft.open" || op=="draft.import" || op=="draft.create" ||
            op=="edit" || op=="undo" || op=="redo" || op=="draft.save") {
            out["dirty"]=dirty_;
            if (editor_) {
                const Draft& now=editor_->current();
                out["draft_id"]=activeId_;
                out["revision"]=revision_;
                SessionPlaces active(simulated_?demo_:catalog_,imported_);
                out["draft"]=draftJson(now,active);
                out["source_route_id"]=sourceRouteId_;
                if (!origin_.empty()) out["origin"]=J::parse(origin_);
                out["report"]=reportJson(validator_.check(now,active,legs_));
                out["can_undo"]=editor_->canUndo();
                out["can_redo"]=editor_->canRedo();
            }
        }
        return out.dump();
    } catch (const DataError&) {
        return R"({"status":"ERROR","code":"DATA_ERROR"})";
    } catch (const InvalidInput& e) {
        if (std::string(e.what())=="ID_CONFLICT") return R"({"status":"ERROR","code":"ID_CONFLICT"})";
        return R"({"status":"ERROR","code":"INVALID_INPUT"})";
    } catch (const J::exception&) {
        return R"({"status":"ERROR","code":"INVALID_INPUT"})";
    } catch (const std::exception&) {
        return R"({"status":"ERROR","code":"INTERNAL"})";
    }
}
}
