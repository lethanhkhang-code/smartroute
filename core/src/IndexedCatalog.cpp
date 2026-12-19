// N4. Chi so slot thuoc kho goc, khong phai thu tu sau khi sap xep.
#include "sr/manual/IndexedCatalog.h"
#include "sr/PlaceChecks.h"
namespace sr::manual {
namespace {
PointKey keyOf(const Place& p, std::size_t slot) {
    return {p.pos().lat(), p.pos().lng(), p.id(), slot};
}
}
IndexedCatalog::IndexedCatalog(const IndexedCatalog& other)
    : state_(std::make_unique<State>(*other.state_)) {}

IndexedCatalog& IndexedCatalog::operator=(const IndexedCatalog& other) {
    if (this != &other) state_ = std::make_unique<State>(*other.state_);
    return *this;
}

void IndexedCatalog::restore(const std::vector<Place>& places,
                             const std::vector<std::string>& retiredIds) {
    auto next = std::make_unique<State>();
    for (const auto& id : retiredIds) {
        checkPlaceId(id);
        if (!next->retired.insert(id,true)) throw InvalidInput("duplicate retired id");
    }
    // Khong cho mot lan nap moi lam mat dau vet ID da go.
    state_->retired.forEach([&](const std::string& id, bool) {
        next->retired.insert(id,true);
    });
    DynamicArray<PointKey> keys;
    keys.reserve(places.size());
    next->slots.reserve(places.size());
    for (const Place& p : places) {
        const auto slot = next->slots.size();
        if (next->retired.contains(p.id()) || !next->byId.insert(p.id(),slot))
            throw InvalidInput("duplicate or retired id");
        next->slots.pushBack(p);
        keys.pushBack(keyOf(p,slot));
    }
    next->byLat.build(keys.data(),keys.size());
    state_.swap(next);
}

void IndexedCatalog::load(const std::vector<Place>& places) {
    restore(places,{});
}
const Place* IndexedCatalog::find(const std::string& id) const {
    const auto* i = state_->byId.find(id);
    return i ? &state_->slots.at(*i).value() : nullptr;
}
PlaceRefs IndexedCatalog::range(Bounds box) const {
    box.validate();
    const auto slots = state_->byLat.range(box);
    PlaceRefs result;
    result.reserve(slots.size());
    for (auto i : slots) result.push_back(&state_->slots.at(i).value());
    return result;
}
void IndexedCatalog::stageAdd(const Place& p) {
    if (retired(p.id()) || find(p.id())) throw InvalidInput("duplicate or retired id");
    std::size_t i = 0;
    while (i < state_->slots.size() && state_->slots.at(i)) ++i;
    if (i == state_->slots.size()) state_->slots.pushBack(p);
    else state_->slots.at(i) = p;
    state_->byId.insert(p.id(),i);
    state_->byLat.insert(keyOf(p,i));
}
bool IndexedCatalog::stageUpdate(const std::string& id, const Place& p) {
    if (p.id() != id) throw InvalidInput("immutable id");
    const auto* slot = state_->byId.find(id);
    if (!slot) return false;
    auto& old = state_->slots.at(*slot).value();
    if (old.pos() != p.pos()) {
        if (!state_->byLat.erase(old.pos().lat(),id)) throw DataError("missing old key");
        state_->byLat.insert(keyOf(p,*slot));
    }
    old = p;
    return true;
}
bool IndexedCatalog::stageRemove(const std::string& id) {
    const auto* slot = state_->byId.find(id);
    if (!slot) return false;
    auto& cell = state_->slots.at(*slot);
    if (!state_->byLat.erase(cell->pos().lat(),id)) throw DataError("missing key");
    state_->retired.insert(id,true);
    state_->byId.erase(id);
    cell.reset();
    return true;
}

void IndexedCatalog::add(const Place& p) {
    IndexedCatalog next(*this);
    next.stageAdd(p);
    state_.swap(next.state_);
}
bool IndexedCatalog::update(const std::string& id, const Place& p) {
    IndexedCatalog next(*this);
    if (!next.stageUpdate(id,p)) return false;
    state_.swap(next.state_);
    return true;
}
bool IndexedCatalog::remove(const std::string& id) {
    IndexedCatalog next(*this);
    if (!next.stageRemove(id)) return false;
    state_.swap(next.state_);
    return true;
}

bool IndexedCatalog::consistent() const {
    // Ham chan doan. Kiem dung qua API cong khai cua N3.
    const State& s = *state_;
    if (s.byLat.size() != size()) return false;
    std::size_t live = 0;
    for (std::size_t i=0; i<s.slots.size(); ++i) {
        const auto& cell = s.slots.at(i);
        if (!cell) continue;
        ++live;
        const auto* link = s.byId.find(cell->id());
        if (!link || *link != i || retired(cell->id())) return false;
    }
    auto all = s.byLat.range({-90,-180,90,180});
    if (live != size() || all.size() != live) return false;
    const Place* prev = nullptr;
    for (auto i : all) {
        if (i >= s.slots.size() || !s.slots.at(i)) return false;
        const Place& p = *s.slots.at(i);
        const double lat = p.pos().lat(), lng = p.pos().lng();
        if (prev && (prev->pos().lat()>lat ||
            (prev->pos().lat()==lat && prev->id()>=p.id()))) return false;
        bool found = false;
        for (auto slot : s.byLat.range({lat,lng,lat,lng}))
            if (slot == i) { found = true; break; }
        if (!found) return false;
        prev = &p;
    }
    return true;
}
}
