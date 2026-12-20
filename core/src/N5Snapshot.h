#pragma once
#include "sr/manual/ManualStore.h"
#include "nlohmann/json.hpp"

// Dinh dang noi bo cua kho H1, khong phai JSON lenh cua Session.
// Tach rieng ma doc/ghi de ManualStore chi quan ly khoa, ID va revision.
namespace sr::manual::storage {
using Json = nlohmann::json;

template<class T>
Json pack(const std::optional<T>& value) {
    if (!value) return nullptr;
    return *value;
}

template<class T>
std::optional<T> optionalValue(const Json& value) {
    if (value.is_null()) return std::nullopt;
    return value.get<T>();
}

inline Json encodePlace(const Place& p) {
    Json price = nullptr;
    if (p.price()) {
        const PriceInfo& v = *p.price();
        price = {v.low, v.expected, v.high, toString(v.source), v.checkedOn};
    }
    Json windows = Json::array();
    for (TimeWindow w : p.windows()) windows.push_back({w.open, w.close});
    return {{"id",p.id()}, {"name",p.name()}, {"lat",p.pos().lat()}, {"lng",p.pos().lng()},
            {"tags",p.tags()}, {"rating",pack(p.rating())}, {"visit",p.visit()},
            {"price",price}, {"hours",toString(p.hours())}, {"windows",windows}};
}

inline Place decodePlace(const Json& p) {
    const Json& v = p.at("price");
    std::optional<PriceInfo> price;
    if (!v.is_null()) {
        price = PriceInfo{v.at(0),v.at(1),v.at(2),parseSource(v.at(3)),v.at(4)};
    }
    Windows windows;
    for (const Json& w : p.at("windows")) windows.push_back({w.at(0),w.at(1)});
    return Place(p.at("id"), p.at("name"), Coordinates(p.at("lat"), p.at("lng")),
                 p.at("tags"), optionalValue<double>(p.at("rating")), p.at("visit"),
                 price, parseHours(p.at("hours")), windows);
}

inline Json encodeReport(const Report& r) {
    Json rows = Json::array();
    for (const Row& x : r.rows) {
        rows.push_back({{"id",x.id},{"arrival",pack(x.arrival)},{"begin",pack(x.begin)},
                        {"wait",pack(x.wait)},{"finish",pack(x.finish)},{"cost",pack(x.groupCost)},
                        {"source",pack(x.priceSource)},{"short",pack(x.shortBy)},{"issues",x.issues}});
    }
    Json result={{"verdict",r.verdict},{"issues",r.issues},{"cost",r.knownCost},
            {"unknown",r.unknownCount},{"finish",pack(r.finish)},{"rows",rows}};
    if (r.hasDestination) result["destination_arrival"]=pack(r.destinationArrival);
    return result;
}

inline std::vector<Issue> issues(const Json& value) {
    std::vector<Issue> out = value.get<std::vector<Issue>>();
    for (Issue issue : out)
        if (issue < Issue::MissingPlace || issue > Issue::OverBudget) throw DataError("issue");
    return out;
}

inline Report decodeReport(const Json& j) {
    Report r;
    r.verdict = j.at("verdict").get<Verdict>();
    if (r.verdict < Verdict::Ok || r.verdict > Verdict::Conflict) throw DataError("verdict");
    r.issues = issues(j.at("issues"));
    r.knownCost = j.at("cost");
    r.unknownCount = j.at("unknown");
    r.finish = optionalValue<Minute>(j.at("finish"));
    r.hasDestination=j.contains("destination_arrival");
    if (r.hasDestination) r.destinationArrival=optionalValue<Minute>(j.at("destination_arrival"));
    if (r.knownCost < 0 || r.unknownCount > kCapacity || j.at("rows").size() > kCapacity)
        throw DataError("report bounds");
    for (const Json& v : j.at("rows")) {
        Row x;
        x.id = v.at("id");
        x.arrival = optionalValue<Minute>(v.at("arrival"));
        x.begin = optionalValue<Minute>(v.at("begin"));
        x.wait = optionalValue<Minute>(v.at("wait"));
        x.finish = optionalValue<Minute>(v.at("finish"));
        x.groupCost = optionalValue<Money>(v.at("cost"));
        x.priceSource = optionalValue<Source>(v.at("source"));
        if (x.priceSource && (*x.priceSource < Source::Verified || *x.priceSource > Source::UserEstimate))
            throw DataError("price source");
        x.shortBy = optionalValue<Minute>(v.at("short"));
        x.issues = issues(v.at("issues"));
        r.rows.push_back(x);
    }
    return r;
}

inline Json encode(const Snapshot& s) {
    s.draft.validateShape();
    const Trip& t = s.draft.trip;
    Json trip = {{"title",t.title},{"date",t.date},{"label",t.startLabel},{"mode",t.transport},
                 {"lat",t.start.lat()},{"lng",t.start.lng()},{"departure",t.departure},
                 {"deadline",t.deadline},{"wait",t.maxWait},{"people",t.people},{"budget",pack(t.budget)}};
    if (!t.note.empty()) trip["note"]=t.note;
    if (t.destination) trip["destination"]={{"label",t.destinationLabel},{"lat",t.destination->lat()},{"lng",t.destination->lng()}};
    Json stops = Json::array();
    for (std::size_t i = 0; i < s.draft.count; ++i) {
        const Stop& stop = s.draft.stops[i];
        Json row={stop.id,stop.visit,pack(stop.estimate),stop.meal};
        if (!stop.note.empty()) row.push_back(stop.note);
        stops.push_back(row);
    }
    Json places = Json::array();
    for (const Place& p : s.savedPlaces) places.push_back(encodePlace(p));
    Json result={{"v",1},{"id",s.draftId},{"revision",s.revision},{"source",s.sourceRouteId},
            {"trip",trip},{"stops",stops},{"places",places},{"report",encodeReport(s.lastReport)}};
    if (!s.origin.empty()) result["origin"]=s.origin;
    return result;
}

// Chan tep long sau ngay khi doc, truoc buoc duyet toan cay.
inline bool limitDepth(int depth, Json::parse_event_t, Json&) {
    if (depth > 12) throw DataError("snapshot depth");
    return true;
}

// Khong ep so thuc qua lon sang kieu int khi tep hong.
inline void checkNumbers(const Json& node) {
    if (node.is_number_float()) {
        const double value = node.get<double>();
        if (value < -180 || value > 180) throw DataError("snapshot decimal");
    }
    if (node.is_structured()) {
        for (const Json& child : node) checkNumbers(child);
    }
}

inline Snapshot decode(const Json& j) {
    checkNumbers(j);
    Snapshot s;
    s.draftId = j.at("id");
    s.revision = j.at("revision");
    s.sourceRouteId = j.at("source");
    s.origin=j.value("origin","");
    const Json& t = j.at("trip");
    s.draft.trip = Trip{t.at("title"),t.at("date"),t.at("label"),t.at("mode"),
        Coordinates(t.at("lat"),t.at("lng")),t.at("departure"),t.at("deadline"),
        t.at("wait"),t.at("people"),optionalValue<Money>(t.at("budget")),t.value("note","")};
    if (t.contains("destination")) {
        const auto& end=t.at("destination");
        s.draft.trip.destination=Coordinates(end.at("lat"),end.at("lng"));
        s.draft.trip.destinationLabel=end.at("label");
    }
    if (j.at("stops").size() > kCapacity) throw DataError("too many stops");
    for (const Json& v : j.at("stops")) {
        s.draft.stops[s.draft.count] = Stop{v.at(0),v.at(1),optionalValue<Money>(v.at(2)),v.at(3),v.size()>4?v.at(4).get<std::string>():""};
        ++s.draft.count;
    }
    for (const Json& p : j.at("places")) s.savedPlaces.push_back(decodePlace(p));
    s.lastReport = decodeReport(j.at("report"));
    // Bat truong thua, sai kieu va so vuot mien khi chuyen sang kieu hep.
    if (!s.revision || encode(s).dump() != j.dump()) throw DataError("invalid snapshot");
    return s;
}
} // namespace sr::manual::storage
