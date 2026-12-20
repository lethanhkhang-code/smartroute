// N6. Doi chieu Greedy.cpp cua nhom trong SOURCE_QUOC_CUONG_N1.
// Chi dung o H2. Route quyet dinh tinh hop le, PlanComparator chon tien to.
#include "sr/Greedy.h"
#include <utility>
#include <limits>

namespace sr {
namespace {
struct Step {
    const Place* place = nullptr;
    const MealRequirement* meal = nullptr;
    Minute travel = 0;
    Minute duration = 0;
    long long q = 0;
};

bool betterStep(const Step& a, const Step& b) {
    if (!b.place) return true;
    // q <= 1 000 000, duration la so phut int duong.
    const auto left = a.q * b.duration;
    const auto right = b.q * a.duration;
    if (left != right) return left > right;
    if (a.duration != b.duration) return a.duration < b.duration;
    if (a.place->id() != b.place->id()) return a.place->id() < b.place->id();
    if (!a.meal || !b.meal) return !a.meal && b.meal;
    return a.meal->meal < b.meal->meal;
}
} // namespace

std::optional<GreedyResult> greedy(const SearchContext& ctx) {
    if (ctx.q.size() != ctx.candidates.size() || ctx.q.size() > kMaxCandidates)
        throw InvalidInput("candidate count");
    for (long long q : ctx.q)
        if (q < 1 || q > kScoreUnits) throw InvalidInput("candidate score");

    const auto& r = ctx.request;
    Route route(r);
    PlanKey key;
    std::optional<GreedyResult> best;
    while (static_cast<int>(route.size()) < r.maxStops()) {
        Step next;
        const Minute now = route.departure() + route.minutes();
        for (std::size_t i = 0; i < ctx.candidates.size(); ++i) {
            const Place* p = ctx.candidates[i];
            if (!p) throw InvalidInput("null candidate");
            bool used = false;
            for (const auto& id : key.ids)
                if (id == p->id()) used = true;
            if (used) continue;
            const Travel leg = ctx.times.get(route.lastId(), p->id());
            if (!leg.ok()) continue;
            // Thu luot thuong truoc, sau do thu moi bua. Route loai bua trung.
            for (std::size_t j = 0; j <= r.meals().size(); ++j) {
                const auto* meal = j == 0 ? nullptr : &r.meals()[j-1];
                const Decision d = route.evaluate(*p, leg.minutes(), meal);
                if (d.reason != Reason::Ok) continue;
                Step choice{p, meal, leg.minutes(), d.finish - now, ctx.q[i]};
                if (betterStep(choice, next)) next = choice;
            }
        }
        if (!next.place) break;
        if (!route.tryAddStop(*next.place, next.travel, next.meal))
            throw std::logic_error("inconsistent Route decision");
        key.q += next.q;
        key.totalMin = route.minutes();
        key.budgetUsed = route.budgetUsed();
        key.ids.push_back(next.place->id());
        key.meals.push_back(route.stops().back().meal);
        if (static_cast<int>(route.size()) < r.minStops() || !route.covers(r.required(), r.meals()))
            continue;
        if (!best || PlanComparator::isBetter(key, best->key, ctx.policy))
            best = GreedyResult{route, key};
    }
    return best;
}

long long upperBound(long long currentQ, std::vector<long long> remainingQ, int slotsLeft) {
    // Toi da 4 luot, kMaxCandidates diem. Chi chon tung gia tri lon nhat tren ban sao.
    for (std::size_t i = 0; i < remainingQ.size() && slotsLeft > 0; ++i, --slotsLeft) {
        auto largest = i;
        for (auto j = i+1; j < remainingQ.size(); ++j)
            if (remainingQ[j] > remainingQ[largest]) largest = j;
        std::swap(remainingQ[i], remainingQ[largest]);
        if (remainingQ[i] < 0 || currentQ > std::numeric_limits<long long>::max() - remainingQ[i])
            throw InvalidInput("bound score");
        currentQ += remainingQ[i];
    }
    return currentQ;
}
} // namespace sr
