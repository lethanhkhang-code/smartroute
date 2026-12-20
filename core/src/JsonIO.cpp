// [Owner: N1] SmartRoute V2.3 - JsonIO.cpp
// Phan tich va xuat JSON theo CONTRACT.md muc 4 (su dung nlohmann/json 3.11.3).
#include "sr/JsonIO.h"

#include <cctype>
#include <cstdio>
#include <istream>
#include <ostream>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "sr/PriceCatalog.h"

namespace sr {

namespace {

using json = nlohmann::json;

bool isLeap(int y) noexcept {
    return (y % 4 == 0 && y % 100 != 0) || (y % 400 == 0);
}

int monthDays(int y, int m) noexcept {
    static const int kDays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    return (m == 2 && isLeap(y)) ? 29 : kDays[m - 1];
}

// Kiem tra dinh dang ISO-8601 co mui gio: YYYY-MM-DDTHH:MM:SS(Z|+HH:MM|-HH:MM)
struct ParsedIso {
    int year = 0;
    int month = 0;
    int day = 0;
    int hour = 0;
    int minute = 0;
    std::string tz;
};

ParsedIso parseIsoTimestamp(const std::string& s) {
    if (s.size() < 20 || s[4] != '-' || s[7] != '-' || s[10] != 'T' || s[13] != ':' || s[16] != ':') {
        throw InvalidInput("iso8601: invalid timestamp format");
    }
    for (std::size_t idx : {0, 1, 2, 3, 5, 6, 8, 9, 11, 12, 14, 15, 17, 18}) {
        if (!std::isdigit(static_cast<unsigned char>(s[idx]))) {
            throw InvalidInput("iso8601: non-digit field");
        }
    }
    ParsedIso out;
    out.year = std::stoi(s.substr(0, 4));
    out.month = std::stoi(s.substr(5, 2));
    out.day = std::stoi(s.substr(8, 2));
    out.hour = std::stoi(s.substr(11, 2));
    out.minute = std::stoi(s.substr(14, 2));
    const int sec = std::stoi(s.substr(17, 2));
    if (out.month < 1 || out.month > 12 || out.day < 1 || out.day > monthDays(out.year, out.month) ||
        out.hour < 0 || out.hour > 23 || out.minute < 0 || out.minute > 59 || sec < 0 || sec > 59) {
        throw InvalidInput("iso8601: date/time out of range");
    }
    out.tz = s.substr(19);
    if (out.tz != "Z") {
        if (out.tz.size() != 6 || (out.tz[0] != '+' && out.tz[0] != '-') || out.tz[3] != ':' ||
            !std::isdigit(static_cast<unsigned char>(out.tz[1])) ||
            !std::isdigit(static_cast<unsigned char>(out.tz[2])) ||
            !std::isdigit(static_cast<unsigned char>(out.tz[4])) ||
            !std::isdigit(static_cast<unsigned char>(out.tz[5]))) {
            throw InvalidInput("iso8601: invalid timezone");
        }
    }
    return out;
}

const json& requireField(const json& obj, const std::string& key, const std::string& path) {
    if (!obj.is_object() || !obj.contains(key)) {
        throw InvalidInput(path + "." + key + ": missing required field");
    }
    return obj.at(key);
}

std::string requireString(const json& obj, const std::string& key, const std::string& path) {
    const json& v = requireField(obj, key, path);
    if (!v.is_string()) {
        throw InvalidInput(path + "." + key + ": expected string");
    }
    return v.get<std::string>();
}

long long requireInt64(const json& obj, const std::string& key, const std::string& path) {
    const json& v = requireField(obj, key, path);
    if (!v.is_number_integer()) {
        throw InvalidInput(path + "." + key + ": expected integer");
    }
    if (v.is_number_unsigned() && v.get<std::uint64_t>()>INT64_MAX) throw InvalidInput("integer overflow");
    const long long x=v.get<long long>();
    if (key!="budget" && key!="min" && key!="expected" && key!="max" &&
        (x<0 || x>INT32_MAX)) throw InvalidInput("integer range");
    return x;
}

double requireDouble(const json& obj, const std::string& key, const std::string& path) {
    const json& v = requireField(obj, key, path);
    if (!v.is_number()) {
        throw InvalidInput(path + "." + key + ": expected number");
    }
    return v.get<double>();
}

TagMask parseTagArray(const json& arr, const std::string& path) {
    if (!arr.is_array()) {
        throw InvalidInput(path + ": expected array");
    }
    TagMask mask = 0;
    for (std::size_t i = 0; i < arr.size(); ++i) {
        if (!arr[i].is_string()) {
            throw InvalidInput(path + "[" + std::to_string(i) + "]: expected string");
        }
        mask |= tagBit(parseTag(arr[i].get<std::string>()));
    }
    return mask;
}

std::string escape(const std::string& s) {
    std::string o;
    for (unsigned char c : s) {
        if (c == '"' || c == '\\') {
            o += '\\';
            o += static_cast<char>(c);
        } else if (c == '\n') {
            o += "\\n";
        } else if (c < 0x20) {
            o += ' ';
        } else {
            o += static_cast<char>(c);
        }
    }
    return o;
}

}  // namespace

Minute minuteOfDay(const std::string& iso8601) {
    const ParsedIso p = parseIsoTimestamp(iso8601);
    return p.hour * 60 + p.minute;
}

std::string isoAtMinute(const std::string& baseIso, Minute m) {
    if (m < 0) {
        throw InvalidInput("isoAtMinute: negative minute");
    }
    ParsedIso p = parseIsoTimestamp(baseIso);
    int dayOffset = m / 1440;
    const int rem = m % 1440;
    const int hh = rem / 60;
    const int mm = rem % 60;

    while (dayOffset > 0) {
        ++p.day;
        if (p.day > monthDays(p.year, p.month)) {
            p.day = 1;
            ++p.month;
            if (p.month > 12) {
                p.month = 1;
                ++p.year;
            }
        }
        --dayOffset;
    }

    char buf[32];
    std::snprintf(buf, sizeof(buf), "%04d-%02d-%02dT%02d:%02d:00", p.year, p.month, p.day, hh, mm);
    return std::string(buf) + p.tz;
}

CoreInput parseCoreInput(std::istream& in, ProviderKind provider) {
    json root;
    try {
        in >> root;
    } catch (const std::exception& ex) {
        throw InvalidInput(std::string("root: invalid JSON: ") + ex.what());
    }
    if (!root.is_object()) {
        throw InvalidInput("root: expected JSON object");
    }

    // 1. Phan tich request
    const json& rj = requireField(root, "request", "root");
    if (!rj.is_object()) {
        throw InvalidInput("request: expected object");
    }

    RequestFields rf;
    rf.startLabel = rj.contains("start_label") && rj["start_label"].is_string()
                        ? rj["start_label"].get<std::string>()
                        : "START";
    rf.start = Coordinates(requireDouble(rj, "start_lat", "request"),
                           requireDouble(rj, "start_lng", "request"));
    rf.departureAt = requireString(rj, "departure_at", "request");
    rf.departure = minuteOfDay(rf.departureAt);
    rf.timeMinutes = static_cast<Minute>(requireInt64(rj, "time_minutes", "request"));

    const int partySize = rj.contains("party_size")
                              ? static_cast<int>(requireInt64(rj, "party_size", "request"))
                              : 1;
    rf.partySize = partySize;

    const Money rawBudget = requireInt64(rj, "budget", "request");
    const BudgetScope scope = rj.contains("budget_scope")
                                  ? parseBudgetScope(requireString(rj, "budget_scope", "request"))
                                  : BudgetScope::WholeGroup;
    rf.budget = normalizeBudget(rawBudget, partySize, scope);

    rf.budgetMode = rj.contains("budget_mode")
                        ? parseBudgetMode(requireString(rj, "budget_mode", "request"))
                        : BudgetMode::Flexible;
    rf.minStops = rj.contains("min_stops") ? static_cast<int>(requireInt64(rj, "min_stops", "request")) : 1;
    rf.maxStops = rj.contains("max_stops") ? static_cast<int>(requireInt64(rj, "max_stops", "request")) : kMaxStops;

    if (rj.contains("min_rating") && !rj["min_rating"].is_null()) {
        rf.minRating = requireDouble(rj, "min_rating", "request");
    }
    rf.maxDistanceKm = requireDouble(rj, "max_distance_km", "request");
    rf.policy = rj.contains("policy") ? parsePolicy(requireString(rj, "policy", "request")) : PolicyKind::Balanced;
    rf.required = rj.contains("required_interests") ? parseTagArray(rj["required_interests"], "request.required_interests") : 0;
    rf.preferred = rj.contains("preferred_interests") ? parseTagArray(rj["preferred_interests"], "request.preferred_interests") : 0;
    rf.maxWait = rj.contains("max_wait_minutes")
                     ? static_cast<Minute>(requireInt64(rj, "max_wait_minutes", "request"))
                     : kDefaultMaxWait;

    if (rj.contains("meal_windows")) {
        const json& mw = rj["meal_windows"];
        if (!mw.is_array()) {
            throw InvalidInput("request.meal_windows: expected array");
        }
        for (std::size_t i = 0; i < mw.size(); ++i) {
            const std::string mp = "request.meal_windows[" + std::to_string(i) + "]";
            MealRequirement mr;
            mr.meal = requireString(mw[i], "meal", mp);
            mr.tag = parseTag(requireString(mw[i], "tag", mp));
            mr.window.open = static_cast<Minute>(requireInt64(mw[i], "start", mp));
            mr.window.close = static_cast<Minute>(requireInt64(mw[i], "end", mp));
            rf.meals.push_back(std::move(mr));
        }
    }

    if (rj.contains("required_place_groups"))
        rf.requiredPlaceGroups=rj.at("required_place_groups").get<std::vector<std::vector<std::string>>>();
    if (rj.contains("optimize_distance")) {
        if (!rj.at("optimize_distance").is_boolean()) throw InvalidInput("optimize_distance: boolean");
        rf.optimizeDistance=rj.at("optimize_distance").get<bool>();
    }
    if (rj.contains("distance_edges")) {
        if (!rj.at("distance_edges").is_array() || rj.at("distance_edges").size()>(kMaxPoints+1)*(kMaxPoints+1))
            throw InvalidInput("distance_edges: array");
        for (const auto& edge:rj.at("distance_edges")) {
            const std::string from=requireString(edge,"from","distance_edges");
            const std::string to=requireString(edge,"to","distance_edges");
            if (!rf.distanceEdges.emplace(std::make_pair(from,to),requireDouble(edge,"meters","distance_edges")).second)
                throw InvalidInput("duplicate distance edge");
        }
    }

    if (rj.contains("destination") && !rj.at("destination").is_null()) {
        const auto& end=rj.at("destination");
        rf.destination=Coordinates(requireDouble(end,"lat","destination"),requireDouble(end,"lng","destination"));
        rf.destinationLabel=requireString(end,"label","destination");
    }

    CoreInput ci;
    ci.request = std::make_unique<Request>(rf);
    ci.matrix = MatrixProvider(provider == ProviderKind::Fake ? "fake" : "matrix");

    // 2. Phan tich places
    const json& pj = requireField(root, "places", "root");
    if (!pj.is_array()) {
        throw InvalidInput("places: expected array");
    }
    for (std::size_t i = 0; i < pj.size(); ++i) {
        const std::string pp = "places[" + std::to_string(i) + "]";
        const json& item = pj[i];
        std::string id = requireString(item, "id", pp);
        std::string name = requireString(item, "name", pp);
        Coordinates pos(requireDouble(item, "lat", pp), requireDouble(item, "lng", pp));
        TagMask tags = parseTagArray(requireField(item, "tags", pp), pp + ".tags");

        std::optional<double> rating;
        if (item.contains("rating") && !item["rating"].is_null()) {
            rating = requireDouble(item, "rating", pp);
        }
        const Minute visit = static_cast<Minute>(requireInt64(item, "visit_minutes", pp));

        std::optional<PriceInfo> price;
        if (item.contains("price") && !item["price"].is_null()) {
            const json& pr = item["price"];
            if (!pr.is_object()) {
                throw InvalidInput(pp + ".price: expected object or null");
            }
            PriceInfo pi;
            pi.low = requireInt64(pr, "min", pp + ".price");
            pi.expected = requireInt64(pr, "expected", pp + ".price");
            pi.high = requireInt64(pr, "max", pp + ".price");
            pi.source = parseSource(requireString(pr, "source", pp + ".price"));
            if (pr.contains("checked_on") && pr["checked_on"].is_string()) {
                pi.checkedOn = pr["checked_on"].get<std::string>();
            }
            price = pi;
        }

        const Hours hours = item.contains("hours_source") && !item["hours_source"].is_null()
                                ? parseHours(requireString(item, "hours_source", pp))
                                : Hours::Unknown;
        Windows windows;
        if (item.contains("windows") && !item["windows"].is_null()) {
            const json& wj = item["windows"];
            if (!wj.is_array()) {
                throw InvalidInput(pp + ".windows: expected array or null");
            }
            for (std::size_t k = 0; k < wj.size(); ++k) {
                if (!wj[k].is_array() || wj[k].size() != 2 ||
                    !wj[k][0].is_number_integer() || !wj[k][1].is_number_integer()) {
                    throw InvalidInput(pp + ".windows[" + std::to_string(k) + "]: expected [open, close]");
                }
                for (const auto& value:wj[k])
                    if (!value.is_number_integer() || value<0 || value.get<std::uint64_t>()>INT32_MAX)
                        throw InvalidInput("window range");
                windows.push_back(TimeWindow{wj[k][0].get<Minute>(), wj[k][1].get<Minute>()});
            }
        }

        ci.places.add(std::make_unique<Place>(
            std::move(id), std::move(name), pos, tags, rating, visit, price, hours, std::move(windows)));
    }

    // 3. Phan tich travel_minutes (neu co va khong phai Graph)
    if (provider != ProviderKind::Graph && root.contains("travel_minutes") && !root["travel_minutes"].is_null()) {
        const json& tj = root["travel_minutes"];
        if (!tj.is_array()) {
            throw InvalidInput("travel_minutes: expected array");
        }
        for (std::size_t i = 0; i < tj.size(); ++i) {
            const std::string tp = "travel_minutes[" + std::to_string(i) + "]";
            const std::string from = requireString(tj[i], "from", tp);
            const std::string to = requireString(tj[i], "to", tp);
            const Status st = parseTravelStatus(requireString(tj[i], "status", tp));
            if (st == Status::Available) {
                const Minute mins = static_cast<Minute>(requireInt64(tj[i], "minutes", tp));
                ci.matrix.put(from, to, Travel::available(mins));
            } else if (st == Status::NoRoute) {
                ci.matrix.put(from, to, Travel::noRoute());
            } else if (st == Status::SnapFailed) {
                ci.matrix.put(from, to, Travel::snapFailed());
            } else {
                ci.matrix.put(from, to, Travel::missing());
            }
        }
    }

    return ci;
}

SaveInput parseSaveInput(std::istream& in) {
    json root;
    try {
        in >> root;
    } catch (const std::exception& ex) {
        throw InvalidInput(std::string("save: invalid JSON: ") + ex.what());
    }
    if (!root.is_object()) {
        throw InvalidInput("save: expected JSON object");
    }
    SaveInput out;
    out.routeId = requireString(root, "route_id", "save");
    out.payload = requireString(root, "payload_canonical", "save");
    return out;
}

void writePlanResult(std::ostream& out, const PlanOutcome& o, const Request& r, const ITravelTimeProvider& times) {
    json j;
    json filtered = json::array();
    for (const auto& [id, reason] : o.filtered) {
        filtered.push_back({{"id", id}, {"reason", reason}});
    }
    json stats = {
        {"nodes", o.stats.nodes},
        {"searches", o.stats.searches},
        {"elapsed_ms", o.stats.elapsedMs}
    };

    if (o.kind == PlanOutcome::Kind::Ok && o.route.has_value()) {
        const Route& rt = *o.route;
        j["status"] = "OK";
        j["provider"] = times.name();
        j["policy"] = toString(r.policy());
        j["budget_mode"] = toString(r.budgetMode());
        j["party_size"] = r.partySize();
        j["score_units"] = kScoreUnits;
        j["score"] = o.key.q;
        if (r.fields().optimizeDistance) {
            j["total_distance_meters"]=o.key.distanceMeters;
            j["optimization_objective"]="DISTANCE";
        }
        j["exhaustive"] = o.stats.exhaustive;
        j["departure_at"] = r.fields().departureAt;
        j["total_min"] = o.key.totalMin;
        j["total_cost"] = rt.cost();
        j["min_cost"] = rt.minCost();
        j["max_cost"] = rt.maxCost();
        j["budget_used"] = rt.budgetUsed();
        j["potential_excess"] = rt.potentialExcess();

        json stops = json::array();
        std::string prevId = kStartId;
        for (const RouteStop& st : rt.stops()) {
            json sj;
            sj["id"] = st.place.id();
            sj["name"] = st.place.name();
            sj["lat"] = st.place.pos().lat();
            sj["lng"] = st.place.pos().lng();
            sj["visit_minutes"] = st.place.visit();
            sj["hours_source"] = toString(st.place.hours());
            if (st.place.price().has_value()) {
                const PriceInfo& pi = *st.place.price();
                sj["price"] = {
                    {"min", pi.low},
                    {"expected", pi.expected},
                    {"max", pi.high},
                    {"source", toString(pi.source)},
                    {"checked_on", pi.checkedOn}
                };
            } else {
                sj["price"] = nullptr;
            }
            if (st.meal.empty()) {
                sj["meal"] = nullptr;
            } else {
                sj["meal"] = st.meal;
            }
            sj["travel_minutes"] = st.travel;
            if (r.fields().optimizeDistance) {
                const auto distance=r.fields().distanceEdges.find({prevId,st.place.id()});
                if (distance!=r.fields().distanceEdges.end()) sj["travel_distance_meters"]=distance->second;
            }
            sj["arrival"] = st.timing.arrival;
            sj["wait_minutes"] = st.timing.wait;
            sj["start"] = st.timing.start;
            sj["finish"] = st.timing.finish;
            sj["arrival_at"] = isoAtMinute(r.fields().departureAt, st.timing.arrival);
            sj["finish_at"] = isoAtMinute(r.fields().departureAt, st.timing.finish);

            json pathArr = json::array();
            const LegGeometry geom = times.geometry(prevId, st.place.id());
            for (const Coordinates& c : geom.points) {
                pathArr.push_back({c.lat(), c.lng()});
            }
            sj["path"] = std::move(pathArr);
            prevId = st.place.id();
            stops.push_back(std::move(sj));
        }
        if (r.fields().destination) {
            const auto& end=*r.fields().destination;
            const Minute travel=times.get(prevId,"END").minutes();
            j["destination"]={{"id","END"},{"name",r.fields().destinationLabel},{"label",r.fields().destinationLabel},
                {"lat",end.lat()},{"lng",end.lng()},{"travel_minutes",travel},
                {"arrival",r.departure()+o.key.totalMin},{"arrival_at",isoAtMinute(r.fields().departureAt,r.departure()+o.key.totalMin)}};
        }
        j["stops"] = std::move(stops);
        j["warnings"] = json::array();
        j["filtered"] = std::move(filtered);
        j["stats"] = std::move(stats);
    } else {
        j["status"] = "FALLBACK";
        j["reason"] = toString(o.reason);
        j["message"] = o.message;
        j["suggestion"] = o.suggestion;
        if (o.suggestedDeparture.has_value()) {
            j["suggested_departure"] = *o.suggestedDeparture;
            j["suggested_departure_at"] = isoAtMinute(r.fields().departureAt, *o.suggestedDeparture);
        }
        if (o.extraBudgetNeeded.has_value()) {
            j["extra_budget_needed"] = *o.extraBudgetNeeded;
        }
        if (o.extraMinutesNeeded.has_value()) {
            j["extra_minutes_needed"] = *o.extraMinutesNeeded;
        }
        j["evidence_ids"] = o.evidenceIds;
        j["filtered"] = std::move(filtered);
        j["stats"] = std::move(stats);
    }

    out << j.dump() << '\n';
}

void writeError(std::ostream& out, ErrorCode code, const std::string& message) {
    out << "{\"status\":\"ERROR\",\"code\":\"" << toString(code)
        << "\",\"message\":\"" << escape(message) << "\"}\n";
}

void writeHistoryResult(std::ostream& out, const std::vector<SavedRoute>& rows) {
    out << "{\"status\":\"OK\",\"items\":[";
    bool comma = false;
    for (const auto& row : rows) {
        if (comma) {
            out << ',';
        }
        out << "{\"v\":1,\"route_id\":\"" << escape(row.routeId)
            << "\",\"saved_at\":\"" << escape(row.savedAt)
            << "\",\"payload\":" << row.payload << '}';
        comma = true;
    }
    out << "]}\n";
}

void writeSaveResult(std::ostream& out, SaveStatus s, const std::string& routeId) {
    out << "{\"status\":\"" << toString(s) << "\",\"route_id\":\"" << escape(routeId) << "\"}\n";
}

}  // namespace sr
