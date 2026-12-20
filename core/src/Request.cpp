// SmartRoute V2.3 - Request.cpp (Owner: N4) - DA CAI DAT (N4 review)
#include "sr/Request.h"
#include <utility>
#include <cctype>
#include <cmath>
#include <limits>


namespace sr {

namespace {
std::string upper(std::string s) {
    for (auto& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return s;
}
}  // namespace

BudgetMode parseBudgetMode(const std::string& s) {
    if (s == "STRICT") return BudgetMode::Strict;
    if (s == "FLEXIBLE") return BudgetMode::Flexible;
    throw InvalidInput("unknown budget_mode: " + s);
}
BudgetScope parseBudgetScope(const std::string& s) {
    if (s == "WHOLE_GROUP") return BudgetScope::WholeGroup;
    if (s == "PER_PERSON") return BudgetScope::PerPerson;
    throw InvalidInput("unknown budget_scope: " + s);
}
PolicyKind parsePolicy(const std::string& s) {
    const std::string u = upper(s);
    if (u == "RATING") return PolicyKind::Rating;
    if (u == "BALANCED") return PolicyKind::Balanced;
    if (u == "COST") return PolicyKind::Cost;
    throw InvalidInput("unknown policy: " + s);
}
ProviderKind parseProvider(const std::string& s) {
    if (s == "matrix") return ProviderKind::Matrix;
    if (s == "graph") return ProviderKind::Graph;
    if (s == "fake") return ProviderKind::Fake;
    throw InvalidInput("unknown provider: " + s);
}
const char* toString(BudgetMode m) noexcept { return m == BudgetMode::Strict ? "STRICT" : "FLEXIBLE"; }
const char* toString(PolicyKind p) noexcept {
    return p == PolicyKind::Rating ? "RATING" : p == PolicyKind::Balanced ? "BALANCED" : "COST";
}
const char* toString(ProviderKind p) noexcept {
    return p == ProviderKind::Matrix ? "matrix" : p == ProviderKind::Graph ? "graph" : "fake";
}

Money normalizeBudget(Money amount, int people, BudgetScope scope) {
    if (amount < 0 || people < 1) throw InvalidInput("invalid budget or party_size");
    if (scope == BudgetScope::WholeGroup) return amount;
    if (scope != BudgetScope::PerPerson) throw InvalidInput("budget_scope");
    if (amount > std::numeric_limits<Money>::max() / people) throw InvalidInput("group budget overflow");
    return amount * people;
}

Request::Request(RequestFields f) : f_(std::move(f)) {
    if (f_.destination && (f_.destinationLabel.find_first_not_of(" \t\r\n")==std::string::npos || f_.destinationLabel.size()>1000)) throw InvalidInput("destination label");
    if (f_.requiredPlaceGroups.size()>static_cast<std::size_t>(f_.maxStops))
        throw InvalidInput("too many required place groups");
    for (const auto& group:f_.requiredPlaceGroups) {
        if (group.empty() || group.size()>kMaxCandidates) throw InvalidInput("required place group");
        for (const auto& id:group)
            if (id.empty() || id==kStartId) throw InvalidInput("required place id");
    }
    if (f_.distanceEdges.size()>(kMaxPoints+1)*(kMaxPoints+1) || (f_.optimizeDistance && f_.distanceEdges.empty()))
        throw InvalidInput("distance matrix");
    for (const auto& edge:f_.distanceEdges)
        if (!std::isfinite(edge.second) || edge.second<0 || edge.second>1e9)
            throw InvalidInput("distance meters");
    if (f_.budgetMode != BudgetMode::Strict && f_.budgetMode != BudgetMode::Flexible)
        throw InvalidInput("budget_mode");
    if (f_.policy < PolicyKind::Rating || f_.policy > PolicyKind::Cost) throw InvalidInput("policy");
    if (f_.departureAt.find_first_not_of(" \t\r\n") == std::string::npos) throw InvalidInput("request.departure_at: empty");
    if (f_.departure < 0 || f_.departure >= kMinutesPerDay) throw InvalidInput("request.departure: 0..1439");
    if (f_.timeMinutes <= 0 || f_.timeMinutes > std::numeric_limits<Minute>::max() - f_.departure)
        throw InvalidInput("request.time_minutes: must be > 0");
    if (f_.budget < 0) throw InvalidInput("request.budget: must be >= 0");
    if (f_.partySize < 1) throw InvalidInput("request.party_size: must be >= 1");
    if (f_.minStops < 1 || f_.minStops > f_.maxStops || f_.maxStops > kMaxStops)
        throw InvalidInput("request.min_stops/max_stops: need 1 <= min <= max <= 4");
    if (f_.maxWait < 0) throw InvalidInput("request.max_wait_minutes: must be >= 0");
    if (!std::isfinite(f_.maxDistanceKm) || f_.maxDistanceKm <= 0) throw InvalidInput("request.max_distance_km: must be > 0");
    if (f_.minRating && (!std::isfinite(*f_.minRating) || *f_.minRating < 0 || *f_.minRating > 5))
        throw InvalidInput("request.min_rating: 0..5");
    if ((f_.required & f_.preferred) != 0) throw InvalidInput("request: tag both required and preferred");
    if (f_.meals.size() > static_cast<std::size_t>(f_.maxStops)) throw InvalidInput("request.meal_windows: more meals than max_stops");
    // Toi da 4 bua, chi can nhieu nhat 6 phep so sanh ten.
    for (std::size_t i=0; i<f_.meals.size(); ++i) {
        const auto& m=f_.meals[i];
        if (m.meal.find_first_not_of(" \t\r\n")==std::string::npos || m.tag>Tag::Checkin)
            throw InvalidInput("invalid meal");
        for (std::size_t j=0; j<i; ++j)
            if (m.meal == f_.meals[j].meal) throw InvalidInput("duplicate meal");
        if (m.window.open < 0 || m.window.close <= m.window.open) throw InvalidInput("request.meal_windows: bad window");
    }
}

Request Request::withDeparture(Minute departure, std::string departureAt) const {
    RequestFields f = f_;
    f.departure = departure;
    f.departureAt = std::move(departureAt);
    return Request(f);
}
Request Request::withTimeMinutes(Minute t) const { RequestFields f = f_; f.timeMinutes = t; return Request(f); }
Request Request::withBudget(Money b) const { RequestFields f = f_; f.budget = b; return Request(f); }
Request Request::withMaxWait(Minute w) const { RequestFields f = f_; f.maxWait = w; return Request(f); }
Request Request::withoutMealWindows() const {
    RequestFields f = f_;
    for (auto& m : f.meals) m.window = {0, std::numeric_limits<Minute>::max()};
    return Request(f);
}

}  // namespace sr
