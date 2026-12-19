// SmartRoute V2.3 - Route.cpp (Owner: N5) - DA CAI DAT, port tu khung 04 V2.2 (N5 + N6 review)
#include "sr/Route.h"
#include <algorithm>
#include <limits>
#include <stdexcept>

namespace sr {

const char* toString(Reason r) noexcept {
    static const char* const names[] = {"Ok", "NotApplicable", "MealWindowMissed", "Full", "Duplicate",
                                        "InvalidTravel", "TimeTooShort", "HoursUnknown", "Closed", "WaitTooLong",
                                        "PriceUnknown", "PriceUnverified", "OverBudget", "Overflow"};
    return names[static_cast<int>(r)];
}

Route::Route(const Request& r)
    : Route(r.timeMinutes(), r.budget(), r.maxStops(), r.departure(), r.budgetMode(), r.maxWait(), r.partySize()) {}

Route::Route(Minute limit, Money budget, int maxStops, Minute departure, BudgetMode mode, Minute maxWait, int people)
    : limit_(limit), maxStops_(maxStops), departure_(departure), maxWait_(maxWait), people_(people),
      budget_(budget), mode_(mode) {
    if (people < 1 || limit <= 0 || budget < 0 || maxStops <= 0 || departure < 0 || departure >= kMinutesPerDay ||
        maxWait < 0 || limit > std::numeric_limits<Minute>::max() - departure)
        throw InvalidInput("route: invalid limits");
}

Route Route::diagnoseOpeningHours(const Request& r) {
    Route route(r);
    route.ignoreOpeningHours_ = true;
    return route;
}

Decision Route::evaluate(const Place& p, Minute travel, const MealRequirement* meal) const {
    if (meal) {
        if (meal->meal.empty() || meal->window.open < 0 || meal->window.close <= meal->window.open)
            throw InvalidInput("route: invalid meal");
        if (!p.has(meal->tag)) return {Reason::NotApplicable};
        for (const auto& s : stops_)
            if (s.meal == meal->meal) return {Reason::Duplicate};
    }
    if (stops_.size() >= static_cast<std::size_t>(maxStops_)) return {Reason::Full};
    for (const auto& s : stops_)
        if (s.place.id() == p.id()) return {Reason::Duplicate};
    if (travel < 0) return {Reason::InvalidTravel};
    if (travel > limit_ - total_ || p.visit() > limit_ - total_ - travel) return {Reason::TimeTooShort};
    if (p.hours() == Hours::Unknown) return {Reason::HoursUnknown};
    if (!p.price()) return {Reason::PriceUnknown};
    const PriceInfo& price = *p.price();
    if (mode_ == BudgetMode::Strict && price.source != Source::Verified) return {Reason::PriceUnverified};
    Money unit = mode_ == BudgetMode::Strict ? price.high : price.expected;
    if (unit > (budget_ - used_) / people_) return {Reason::OverBudget};
    if (price.high > (std::numeric_limits<Money>::max() - high_) / people_) return {Reason::Overflow};
    const Money charge = unit * people_;
    const Minute arrival = departure_ + total_ + travel;
    bool openWithoutMeal = false;
    const auto& windows = p.windows();
    const std::size_t count = ignoreOpeningHours_ ? 1 : windows.size();
    for (std::size_t i = 0; i < count; ++i) {
        TimeWindow w = ignoreOpeningHours_ ? TimeWindow{0, std::numeric_limits<Minute>::max()} : windows[i];
        if (p.visit() <= w.close - std::max(arrival, w.open)) openWithoutMeal = true;
        if (meal) {
            w.open = std::max(w.open, meal->window.open);
            w.close = std::min(w.close, meal->window.close);
        }
        const Minute start = std::max(arrival, w.open);
        const Minute wait = start - arrival;
        if (p.visit() > w.close - start) continue;
        if (wait > maxWait_) return {Reason::WaitTooLong, arrival, wait, start, 0, 0};
        if (p.visit() > departure_ + limit_ - start) return {Reason::TimeTooShort};
        return {Reason::Ok, arrival, wait, start, start + p.visit(), charge};
    }
    return {meal && openWithoutMeal ? Reason::MealWindowMissed : Reason::Closed};
}

bool Route::canAdd(const Place& p, Minute travel, const MealRequirement* meal) const {
    return evaluate(p, travel, meal).reason == Reason::Ok;
}

bool Route::tryAddStop(const Place& p, Minute travel, const MealRequirement* meal) {
    const Decision d = evaluate(p, travel, meal);
    if (d.reason != Reason::Ok) return false;
    stops_.push_back({p, travel, d, meal ? meal->meal : std::string()});
    total_ = d.finish - departure_;
    used_ += d.charge;
    low_ += p.price()->low * people_;
    expected_ += p.price()->expected * people_;
    high_ += p.price()->high * people_;
    return true;
}

void Route::undoLast() {
    if (stops_.empty()) throw std::logic_error("Route::undoLast on empty route");
    // Khoi phuc truoc pop_back. Tag va bua duoc tinh tu danh sach con lai.
    // Diem q thuoc Planner, khong luu hai ban trang thai o Route.
    const RouteStop& s = stops_.back();
    total_ = s.timing.arrival - s.travel - departure_;
    used_ -= s.timing.charge;
    low_ -= s.place.price()->low * people_;
    expected_ -= s.place.price()->expected * people_;
    high_ -= s.place.price()->high * people_;
    stops_.pop_back();
}

bool Route::covers(TagMask required, const std::vector<MealRequirement>& meals) const {
    for (const auto& m : meals) {
        bool found = false;
        for (const auto& s : stops_) found = found || s.meal == m.meal;
        if (!found) return false;
    }
    TagMask have = 0;
    for (const auto& s : stops_) have |= s.place.tags();
    return hasAll(have, required);
}

bool Route::hasEstimate() const noexcept {
    for (const auto& s : stops_)
        if (s.place.price()->source != Source::Verified) return true;
    return false;
}

bool Route::hasRegularHours() const noexcept {
    for (const auto& s : stops_)
        if (s.place.hours() == Hours::Regular) return true;
    return false;
}

const std::string& Route::lastId() const noexcept { return stops_.empty() ? kStartId : stops_.back().place.id(); }

}  // namespace sr
