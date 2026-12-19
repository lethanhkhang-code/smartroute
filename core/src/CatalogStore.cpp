// N4. Chi doc/ghi JSONL. Dung nlohmann/json 3.11.3 (MIT, h1/third_party).
#include "sr/manual/CatalogStore.h"
#include "sr/PlaceChecks.h"
#include "sr/HashMap.h"
#include "sr/FileLock.h"
#include "nlohmann/json.hpp"
#include <fstream>
#include <filesystem>
namespace sr::manual {
namespace {
using Json = nlohmann::json;
namespace fs = std::filesystem;
using Records = HashMap<std::string,Json>;

Money integer(const Json& v) {
    if (!v.is_number_integer() ||
        (v.is_number_unsigned() && v.get<std::uint64_t>() >
         static_cast<std::uint64_t>(std::numeric_limits<Money>::max())))
        throw InvalidInput("expected int64");
    return v.get<Money>();
}
Minute minute(const Json& v) {
    Money x=integer(v);
    if (x<0 || x>kMinutesPerDay) throw InvalidInput("H1 minute");
    return static_cast<Minute>(x);
}
double number(const Json& v) {
    if (!v.is_number()) throw InvalidInput("expected number");
    return v.get<double>();
}
Json encode(const Place& p) {
    Json tags=Json::array();
    for (int i=0;i<8;++i) {
        Tag tag=static_cast<Tag>(i);
        if (p.has(tag)) tags.push_back(toString(tag));
    }
    Json price=nullptr;
    if (p.price()) {
        const auto& v=*p.price();
        price={{"min",v.low},{"expected",v.expected},{"max",v.high},
               {"source",toString(v.source)},{"checked_on",v.checkedOn}};
    }
    if (p.visit()>1440) throw InvalidInput("H1 visit");
    return {{"id",p.id()},{"name",p.name()},{"lat",p.pos().lat()},{"lng",p.pos().lng()},
            {"tags",tags},{"rating",p.rating()?Json(*p.rating()):Json(nullptr)},
            {"visit_minutes",p.visit()},{"price",price}};
}
Json dayOf(const Place& p) {
    Json windows=nullptr;
    if (p.hours()!=Hours::Unknown) {
        windows=Json::array();
        for (auto w:p.windows()) {
            if (w.close>1440) throw InvalidInput("H1 window");
            windows.push_back({w.open,w.close});
        }
    }
    return {{"hours_source",toString(p.hours())},{"windows",windows}};
}
void decodeDay(const Json& day, Hours& hours, Windows& windows) {
    hours=parseHours(day.at("hours_source").get<std::string>());
    const auto& w=day.at("windows");
    if (hours==Hours::Unknown && w.is_null()) return;
    if (hours==Hours::Unknown || !w.is_array()) throw InvalidInput("windows");
    Minute last=0;
    for (const auto& pair:w) {
        if (!pair.is_array() || pair.size()!=2) throw InvalidInput("window");
        Minute open=minute(pair[0]), close=minute(pair[1]);
        if (open<last || close<=open) throw InvalidInput("window order");
        windows.push_back({open,close});
        last=close;
    }
}
Place decode(const Json& row, const std::string& date) {
    TagMask tags=0;
    if (!row.at("tags").is_array()) throw InvalidInput("tags");
    for (const auto& v:row.at("tags")) {
        auto bit=tagBit(parseTag(v.get<std::string>()));
        if (tags & bit) throw InvalidInput("duplicate tag");
        tags |= bit;
    }
    std::optional<double> rating;
    if (!row.at("rating").is_null()) rating=number(row.at("rating"));
    std::optional<PriceInfo> price;
    const auto& v=row.at("price");
    if (!v.is_null()) {
        price=PriceInfo{integer(v.at("min")),integer(v.at("expected")),integer(v.at("max")),
                        parseSource(v.at("source").get<std::string>()),v.at("checked_on").get<std::string>()};
    }
    Hours hours=Hours::Unknown;
    Windows windows;
    const auto& days=row.at("hours_by_date");
    if (!days.is_object()) throw InvalidInput("hours_by_date");
    for (auto it=days.begin();it!=days.end();++it) {
        checkDate(it.key());
        Hours h;
        Windows w;
        decodeDay(it.value(),h,w);
        if (it.key()==date) { hours=h; windows=std::move(w); }
    }
    return Place(row.at("id").get<std::string>(),row.at("name").get<std::string>(),
                 {number(row.at("lat")),number(row.at("lng"))},tags,rating,
                 minute(row.at("visit_minutes")),price,hours,std::move(windows));
}
void readFile(const fs::path& file, const std::string& date, Records& rows, CatalogData* out) {
    if (!fs::exists(file)) return;
    std::ifstream input(file,std::ios::binary);
    if (!input || !fs::is_regular_file(file)) throw DataError("cannot read places.jsonl");
    std::string line;
    int lineNo=0;
    while (std::getline(input,line)) {
        ++lineNo;
        try {
            Json row=Json::parse(line);
            auto id=row.at("id").get<std::string>();
            checkPlaceId(id);
            if (!rows.insert(id,row)) throw InvalidInput("duplicate id");
            if (row.value("deleted",false)) {
                if (row.size()!=2) throw InvalidInput("invalid retired row");
                if (out) out->retired.push_back(id);
            } else {
                auto p=decode(row,date);
                if (out) out->places.push_back(std::move(p));
            }
        } catch (const std::exception& e) {
            throw DataError("places.jsonl line "+std::to_string(lineNo)+": "+e.what());
        }
    }
    if (input.bad() || !input.eof()) throw DataError("read failed");
}
fs::path directory(const std::string& dir) {
    if (dir.empty()) throw DataError("empty catalog directory");
    auto path=fs::u8path(dir);
    fs::create_directories(path);
    return path;
}
}
CatalogData CatalogStore::load(const std::string& date) const try {
    checkDate(date);
    const auto root=directory(dir_);
    FileLock guard((root/"places.lock").u8string());
    CatalogData out{date,{},{}};
    Records rows;
    readFile(root/"places.jsonl",date,rows,&out);
    return out;
} catch (const fs::filesystem_error& e) { throw DataError(e.what()); }

void CatalogStore::save(const CatalogData& data) try {
    checkDate(data.date);
    const auto root=directory(dir_);
    FileLock guard((root/"places.lock").u8string());
    const auto file=root/"places.jsonl", tmp=root/"places.jsonl.tmp";
    Records rows;
    readFile(file,data.date,rows,nullptr);
    HashMap<std::string,bool> seen;
    for (const auto& id:data.retired) {
        checkPlaceId(id);
        if (!seen.insert(id,true)) throw InvalidInput("duplicate retired id");
        rows.insertOrAssign(id,Json{{"id",id},{"deleted",true}});
    }
    for (const auto& p:data.places) {
        if (!seen.insert(p.id(),true)) throw InvalidInput("duplicate id");
        auto* old=rows.find(p.id());
        if (old && old->value("deleted",false)) throw InvalidInput("retired id");
        Json row=encode(p);
        row["hours_by_date"]=old ? old->at("hours_by_date") : Json::object();
        row["hours_by_date"][data.date]=dayOf(p);
        rows.insertOrAssign(p.id(),row);
    }
    // Ghi vao cung thu muc. Khong xoa tep dich de thu lai neu rename loi.
    if (fs::exists(tmp) && !fs::is_regular_file(tmp)) throw DataError("invalid temp file");
    if (fs::is_symlink(tmp) || (fs::exists(tmp) && fs::hard_link_count(tmp)>1))
        throw DataError("unsafe temp file");
    try {
        std::ofstream output(tmp,std::ios::binary|std::ios::trunc);
        if (!output) throw DataError("open temp failed");
        rows.forEach([&](const std::string&,const Json& row) { output << row.dump() << '\n'; });
        output.close();
        if (!output) throw DataError("write failed");
        fs::rename(tmp,file);
    } catch (...) {
        std::error_code ignored;
        fs::remove(tmp,ignored);
        throw;
    }
} catch (const fs::filesystem_error& e) { throw DataError(e.what()); }
  catch (const Json::exception& e) { throw DataError(e.what()); }
}
