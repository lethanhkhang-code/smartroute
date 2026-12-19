// SmartRoute V2.3 - Place.cpp (Owner: N4) - DA CAI DAT, port tu khung 04 V2.2 (N4 review)
#include "sr/Place.h"
#include "sr/PlaceChecks.h"
#include <utility>
#include <cmath>

namespace sr {

namespace {
const char* const kSource[] = {"VERIFIED", "GOOGLE_RANGE", "GOOGLE_LEVEL", "CATEGORY_ESTIMATE", "USER_ESTIMATE"};
const char* const kHours[] = {"CURRENT", "REGULAR", "UNKNOWN"};
bool blank(const std::string& s) {
    return s.find_first_not_of(" \t\n\r\f\v") == std::string::npos;
}
}  // namespace

Source parseSource(const std::string& s) {
    for (int i = 0; i < 5; ++i)
        if (s == kSource[i]) return static_cast<Source>(i);
    throw InvalidInput("unknown price source: " + s);
}
const char* toString(Source s) noexcept { return kSource[static_cast<int>(s)]; }

Hours parseHours(const std::string& s) {
    for (int i = 0; i < 3; ++i)
        if (s == kHours[i]) return static_cast<Hours>(i);
    throw InvalidInput("unknown hours_source: " + s);
}
const char* toString(Hours h) noexcept { return kHours[static_cast<int>(h)]; }

void PriceInfo::validate() const {
    if (source < Source::Verified || source > Source::UserEstimate) throw InvalidInput("price.source");
    if (!checkedOn.empty()) checkDate(checkedOn);
    if (low < 0 || low > expected || expected > high || (expected == 0 && source != Source::Verified))
        throw InvalidInput("invalid price");
}

Place::Place(std::string id, std::string name, Coordinates pos, TagMask tags, std::optional<double> rating,
             Minute visitMinutes, std::optional<PriceInfo> price, Hours hours, Windows windows)
    : id_(std::move(id)), name_(std::move(name)), pos_(pos), tags_(tags), rating_(rating), visit_(visitMinutes),
      price_(std::move(price)), hours_(hours), windows_(std::move(windows)) {
    checkPlaceId(id_);
    if (hours_ < Hours::Current || hours_ > Hours::Unknown) throw InvalidInput("hours_source");
    if (blank(name_)) throw InvalidInput("place.name: empty");
    if (tags_ == 0) throw InvalidInput("place.tags: empty");
    if (visit_ <= 0) throw InvalidInput("place.visit_minutes: must be > 0");
    if (rating_ && (!std::isfinite(*rating_) || *rating_ < 0 || *rating_ > 5)) throw InvalidInput("place.rating: 0..5");
    if (price_) price_->validate();
    if (hours_ == Hours::Unknown && !windows_.empty()) throw InvalidInput("place.windows: must be null when UNKNOWN");
    Minute last = 0;
    for (const auto& w : windows_) {
        if (w.open < last || w.close <= w.open) throw InvalidInput("place.windows: unsorted, overlapping or empty");
        last = w.close;
    }
}

Place Place::withPrice(std::optional<PriceInfo> price) const {
    return Place(id_, name_, pos_, tags_, rating_, visit_, std::move(price), hours_, windows_);
}

void PlaceCatalog::add(std::unique_ptr<Place> p) {
    if (!p) throw InvalidInput("catalog: null place");
    if (find(p->id())) throw InvalidInput("catalog: duplicate id " + p->id());
    items_.push_back(std::move(p));
}

const Place* PlaceCatalog::find(const std::string& id) const noexcept {
    for (const auto& p : items_)
        if (p->id() == id) return p.get();
    return nullptr;
}

bool PlaceCatalog::remove(const std::string& id) {
    for (auto it=items_.begin(); it!=items_.end(); ++it) {
        if ((*it)->id() == id) {
            items_.erase(it);
            return true;
        }
    }
    return false;
}

std::vector<const Place*> PlaceCatalog::all() const {
    std::vector<const Place*> out;
    out.reserve(items_.size());
    for (const auto& p : items_) out.push_back(p.get());
    return out;
}

}  // namespace sr
