// N6. Kiem lich co dinh va xem truoc tren ban sao.
#include "sr/manual/Validation.h"
#include <limits>
#include <utility>

namespace sr::manual {
namespace {
void record(Report& result, Issue issue) {
    for (Issue seen : result.issues)
        if (seen == issue) return;
    result.issues.push_back(issue);
    switch (issue) {
        case Issue::NoRoute:
        case Issue::Closed:
        case Issue::Late:
        case Issue::OverBudget:
            result.verdict = Verdict::Conflict;
            break;
        case Issue::LongWait:
            if (result.verdict == Verdict::Ok) result.verdict = Verdict::Warning;
            break;
        default:
            if (result.verdict != Verdict::Conflict) result.verdict = Verdict::Incomplete;
    }
}

void checkHours(Row& row, const Place& place, Minute visit, Minute maxWait) {
    if (place.hours() == Hours::Unknown) {
        row.issues.push_back(Issue::UnknownHours);
        return;
    }
    if (!row.arrival) return;
    const Minute arrival = *row.arrival;
    std::optional<Minute> shortage;
    for (const auto& w : place.windows()) {
        const Minute start = arrival < w.open ? w.open : arrival;
        // Tru truoc de tranh tran khi cong. Chap nhan roi dung gio dong.
        if (visit <= w.close - start) {
            row.begin = start;
            row.wait = start - arrival;
            row.finish = start + visit;
            if (*row.wait > maxWait) row.issues.push_back(Issue::LongWait);
            return;
        }
        if (w.open <= arrival && arrival < w.close)
            shortage = visit - (w.close - arrival);
    }
    row.shortBy = shortage;
    row.issues.push_back(Issue::Closed);
}

void addPrice(Report& report, Row& row, const Stop& stop, const Place* place, int people) {
    Money unit;
    if (stop.estimate) {
        unit = *stop.estimate;
        row.priceSource = Source::UserEstimate;
    } else if (place && place->price()) {
        unit = place->price()->expected;
        row.priceSource = place->price()->source;
    } else {
        ++report.unknownCount;
        row.issues.push_back(Issue::UnknownPrice);
        return;
    }
    if (unit > (std::numeric_limits<Money>::max() - report.knownCost) / people)
        throw InvalidInput("group cost overflow");
    row.groupCost = unit * people;
    report.knownCost += *row.groupCost;
}

// Chi sap toi da 10 diem. Tra chang vao mot lan cho moi khoa di chuyen.
struct Choice {
    const Place* place;
    std::optional<Minute> travel;
};
bool before(const Choice& a, const Choice& b, Order order) {
    const Place& x = *a.place;
    const Place& y = *b.place;
    if (order == Order::TravelAsc) {
        if (bool(a.travel) != bool(b.travel)) return bool(a.travel);
        if (a.travel != b.travel) return a.travel < b.travel;
    } else if (order == Order::RatingDesc) {
        if (x.rating() != y.rating()) return x.rating() > y.rating();
    } else {
        if (bool(x.price()) != bool(y.price())) return bool(x.price());
        if (x.price() && x.price()->expected != y.price()->expected)
            return x.price()->expected < y.price()->expected;
    }
    return x.id() < y.id();
}

void validateQuery(const Draft& d, std::size_t index, const PlaceFilter& f, Order order) {
    d.validateShape();
    if (index >= d.count || !f.tag || static_cast<unsigned>(*f.tag) > static_cast<unsigned>(Tag::Checkin))
        throw InvalidInput("replacement index or tag");
    if (order != Order::RatingDesc && order != Order::PriceAsc && order != Order::TravelAsc)
        throw InvalidInput("replacement order");
}

std::vector<Option> previews(const Draft& d, std::size_t index, const PlaceRefs& items,
                             Order order, const IPlaces& places, const ILegs& legs) {
    const std::string from = index ? d.stops[index-1].id : kStartId;
    static_assert(kPageSize >= kTopLimit);
    Choice sorted[kPageSize]{};
    std::size_t n = 0;
    for (const Place* p : items) {
        Choice key{p, std::nullopt};
        if (order == Order::TravelAsc) {
            Travel t = legs.get(from, p->id());
            if (t.ok()) key.travel = t.minutes();
        }
        // Chen vao doan da sap. Thu tu hien thi khong doi tap duoc chon.
        std::size_t j = n++;
        while (j && before(key, sorted[j-1], order)) {
            sorted[j] = sorted[j-1];
            --j;
        }
        sorted[j] = key;
    }
    Draft copy = d;
    std::vector<Option> out;
    out.reserve(n);
    for (std::size_t i = 0; i < n; ++i) {
        const auto& id = sorted[i].place->id();
        copy.stops[index] = Stop{id, d.stops[index].visit, std::nullopt, ""};
        out.push_back({id, ScheduleValidator{}.check(copy, places, legs)});
    }
    return out;
}
} // namespace

Report ScheduleValidator::check(const Draft& d, const IPlaces& places, const ILegs& legs) const {
    d.validateShape();
    Report result;
    if (!d.count && !d.trip.destination) return result;
    result.verdict = Verdict::Ok;
    result.rows.reserve(d.count);
    std::optional<Minute> previous = d.trip.departure;
    std::string from = kStartId;
    bool late = false;
    for (std::size_t i = 0; i < d.count; ++i) {
        const Stop& stop = d.stops[i];
        Row row;
        row.id = stop.id;
        const Place* place = places.find(stop.id);
        if (!place) row.issues.push_back(Issue::MissingPlace);
        const Travel t = legs.get(from, stop.id);
        if (t.status() == Status::SnapFailed) throw InvalidInput("snap failed in H1");
        if (!t.ok()) {
            row.issues.push_back(t.status() == Status::NoRoute ? Issue::NoRoute : Issue::MissingTravel);
        } else if (previous) {
            if (t.minutes() > std::numeric_limits<Minute>::max() - *previous)
                throw InvalidInput("arrival overflow");
            row.arrival = *previous + t.minutes();
        }
        if (place) checkHours(row, *place, stop.visit, d.trip.maxWait);
        addPrice(result, row, stop, place, d.trip.people);
        for (Issue issue : row.issues) record(result, issue);
        // Khi mat moc gio van kiem tra ID, chang va gia con lai.
        previous = row.finish;
        if (previous && *previous > d.trip.deadline) late = true;
        from = stop.id;
        result.rows.push_back(std::move(row));
    }
    if (d.trip.destination) {
        result.hasDestination=true;
        const Travel end=legs.get(from,"END");
        if (!end.ok()) {
            record(result,end.status()==Status::NoRoute?Issue::NoRoute:Issue::MissingTravel);
            previous.reset();
        } else if (previous) {
            if (end.minutes()>std::numeric_limits<Minute>::max()-*previous) throw InvalidInput("destination arrival overflow");
            previous=*previous+end.minutes();
        }
        result.destinationArrival=previous;
        if (previous && *previous>d.trip.deadline) late=true;
    }
    result.finish = previous;
    if (late) record(result, Issue::Late);
    if (d.trip.budget && result.knownCost > *d.trip.budget) record(result, Issue::OverBudget);
    return result;
}

std::vector<Option> ReplacementFinder::list(const Draft& d, std::size_t index,
    const PlaceFilter& filter, Order order, const IPlaces& places, const ILegs& legs) const {
    validateQuery(d, index, filter, order);
    PlaceFilter f = filter;
    f.excludeSelected = true;
    const auto page = selectPlaces(places, f, &d);
    return previews(d, index, page.items, order, places, legs);
}

std::vector<Option> ReplacementFinder::listTop(const Draft& d, std::size_t index,
    const TopQuery& query, Order order, const IPlaces& places, const ILegs& legs) const {
    validateQuery(d, index, query.filter, order);
    TopQuery q = query;
    q.filter.excludeSelected = true;
    const auto top = topPlaces(places, q, &d);
    return previews(d, index, top.items, order, places, legs);
}
} // namespace sr::manual
