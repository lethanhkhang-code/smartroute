#include "sr/manual/DraftImport.h"
#include "sr/manual/LoadedLegs.h"
#include "sr/manual/SessionPlaces.h"
#include "sr/manual/Validation.h"

namespace sr::manual {
// Doc tren du lieu tam. Chi Session cua N1 duoc cong bo nhap sau khi thanh cong.
// So diem toi da 20. So khop ID O(n^2), bo nho O(n) cho cac chang va bao cao.
void validateImport(const DraftImport& data, const IPlaces& local) {
    const Draft& draft = data.draft;
    draft.validateShape();
    const std::size_t n = draft.count;
    if (data.planId.find_first_not_of(" \t\r\n") == std::string::npos ||
        !n || data.places.size() != n || data.legs.size() != n+(draft.trip.destination?1:0))
        throw InvalidInput("invalid import size or plan");

    std::string from = kStartId;
    Minute earliest = draft.trip.departure;
    for (std::size_t i = 0; i < n; ++i) {
        const Stop& stop = draft.stops[i];
        const LegInput& leg = data.legs[i];
        if (leg.from != from || leg.to != stop.id || !leg.value.ok())
            throw InvalidInput("missing or reversed import leg");
        if (leg.value.minutes() > kMinutesPerDay - earliest ||
            stop.visit > kMinutesPerDay - earliest - leg.value.minutes())
            throw InvalidInput("import crosses midnight");
        earliest += leg.value.minutes() + stop.visit;
        const Place* imported = nullptr;
        for (const Place& p : data.places) {
            if (p.id() == stop.id) imported = &p;
        }
        if (!imported) throw InvalidInput("missing imported place");
        const Place* old = local.find(stop.id);
        if (local.retired(stop.id) || (old && old->pos() != imported->pos()))
            throw InvalidInput("ID_CONFLICT");
        from = stop.id;
    }

    if (draft.trip.destination) {
        const auto& end=data.legs.back();
        if (end.from!=from || end.to!="END" || !end.value.ok() || end.value.minutes()>kMinutesPerDay-earliest)
            throw InvalidInput("invalid destination import leg");
        earliest+=end.value.minutes();
    }

    // SessionPlaces muon hai nguon con song trong suot phep kiem tra.
    SessionPlaces view(local,data.places);
    LoadedLegs legs;
    legs.load(data.legs);
    Report report = ScheduleValidator{}.check(draft,view,legs);
    // Diem sau dong cua co the lam finish cuoi rong. Tinh ca thoi gian cho da biet.
    Minute remaining = kMinutesPerDay - earliest;
    for (const Row& row : report.rows) {
        if (!row.wait) continue;
        if (*row.wait > remaining) throw InvalidInput("import crosses midnight");
        remaining -= *row.wait;
    }
    // Canh bao va khac biet chinh sach do Session tra ve de nguoi dung xem.
}
} // namespace sr::manual
