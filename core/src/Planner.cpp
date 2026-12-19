// [Owner: N1] Planner.cpp - Dieu phoi lap lich: Filter -> q -> Greedy -> Quay lui Nhanh can -> Chan doan Fallback.
#include "sr/Planner.h"

#include <algorithm>
#include <chrono>
#include <limits>
#include <string>
#include <vector>

#include "sr/Filter.h"
#include "sr/Greedy.h"
#include "sr/Scoring.h"

namespace sr {

namespace {

struct SearchRunResult {
    std::optional<Route> bestRoute;
    PlanKey bestKey;
    std::size_t nodes = 0;
    bool greedyFound = false;
};

PlanKey buildPlanKey(const Route& route, long long totalQ) {
    PlanKey key;
    key.q = totalQ;
    key.totalMin = route.minutes();
    key.budgetUsed = route.budgetUsed();
    key.ids.reserve(route.size());
    key.meals.reserve(route.size());
    for (const RouteStop& s : route.stops()) {
        key.ids.push_back(s.place.id());
        key.meals.push_back(s.meal);
    }
    return key;
}

// Kiem tra tat ca nhan bat buoc (required) co xuat hien it nhat mot lan trong danh sach kept khong
bool hasAllRequiredTags(TagMask required, const std::vector<const Place*>& kept) {
    if (required == 0) {
        return true;
    }
    TagMask present = 0;
    for (const Place* p : kept) {
        if (p) {
            present |= p->tags();
        }
    }
    return (present & required) == required;
}

SearchRunResult runBranchAndBound(const SearchContext& ctx,
                                  const SearchLimits& limits,
                                  const std::chrono::steady_clock::time_point& deadline,
                                  bool ignoreClosed = false) {
    SearchRunResult res;
    const Request& req = ctx.request;
    const std::size_t n = ctx.candidates.size();

    // 1. Chay Greedy de lay nghiem moc (chi khi khong o che do bo qua gio mo cua)
    if (!ignoreClosed) {
        if (auto gRes = greedy(ctx); gRes.has_value()) {
            res.greedyFound = true;
            res.bestRoute = std::move(gRes->route);
            res.bestKey = std::move(gRes->key);
        }
    }

    // 2. Quay lui Nhanh can (Branch & Bound) dung undoLast()
    Route route = ignoreClosed ? Route::diagnoseOpeningHours(req) : Route(req);
    std::vector<bool> used(n, false);

    auto dfs = [&](auto& self, long long curQ) -> void {
        ++res.nodes;
        if (res.nodes > limits.maxNodesPerSearch) {
            throw SearchInterrupted("max nodes exceeded");
        }
        if (std::chrono::steady_clock::now() >= deadline) {
            throw SearchInterrupted("time limit exceeded");
        }

        // Kiem tra nghiem hien tai co hop le hoan chinh khong
        if (static_cast<int>(route.size()) >= req.minStops() &&
            route.covers(req.required(), req.meals())) {
            PlanKey key = buildPlanKey(route, curQ);
            if (!res.bestRoute.has_value() || PlanComparator::isBetter(key, res.bestKey, ctx.policy)) {
                res.bestRoute = route;
                res.bestKey = std::move(key);
            }
        }

        const int slotsLeft = req.maxStops() - static_cast<int>(route.size());
        if (slotsLeft <= 0) {
            return;
        }

        // COST uu tien ngan sach. Diem thap hon van co the cho lo trinh re hon.
        if (res.bestRoute && ctx.policy == PolicyKind::Cost &&
            route.budgetUsed() > res.bestKey.budgetUsed) {
            return;
        }
        if (res.bestRoute && ctx.policy != PolicyKind::Cost) {
            std::vector<long long> remQ;
            remQ.reserve(n);
            for (std::size_t i = 0; i < n; ++i) {
                if (!used[i]) {
                    remQ.push_back(ctx.q[i]);
                }
            }
            const long long ub = upperBound(curQ, std::move(remQ), slotsLeft);
            if (ub < res.bestKey.q) {
                return;
            }
        }

        const std::string fromId = route.lastId();
        for (std::size_t i = 0; i < n; ++i) {
            if (used[i] || !ctx.candidates[i]) {
                continue;
            }
            const Place* p = ctx.candidates[i];
            const Travel tr = ctx.times.get(fromId, p->id());
            if (!tr.ok()) {
                continue;
            }
            const Minute travelMin = tr.minutes();

            auto tryStep = [&](const MealRequirement* meal) {
                if (route.tryAddStop(*p, travelMin, meal)) {
                    used[i] = true;
                    self(self, curQ + ctx.q[i]);
                    used[i] = false;
                    route.undoLast();
                }
            };

            tryStep(nullptr);
            for (const MealRequirement& m : req.meals()) {
                tryStep(&m);
            }
        }
    };

    dfs(dfs, 0);
    return res;
}

// H2: neu loai moi canh bi loi X thi con du diem de phu cac yeu cau khong?
// Chi ket luan khi ngay ca tap dat duoc lac quan cung khong du.
// Duyet toi da maxStops luot, O(maxStops*n^2), khong tinh nhu mot lan lap lich.
bool enough(const Request& r, const std::vector<const Place*>& pool) {
    if (static_cast<int>(pool.size()) < r.minStops() || !hasAllRequiredTags(r.required(),pool)) return false;
    for (const MealRequirement& meal : r.meals()) {
        int need=0, have=0;
        for (const auto& m : r.meals()) if (m.tag==meal.tag) ++need;
        for (const Place* p : pool) if (p->has(meal.tag)) ++have;
        if (have<need) return false;
    }
    return true;
}

bool blocked(const SearchContext& ctx, Status excluded) {
    const auto& pool=ctx.candidates;
    std::vector<const Place*> reached;
    std::vector<bool> seen(pool.size(),false), frontier(pool.size(),false);
    for (int step=0;step<ctx.request.maxStops();++step) {
        std::vector<bool> next(pool.size(),false);
        for (std::size_t i=0;i<pool.size();++i) {
            for (std::size_t j=0;j<pool.size();++j) {
                if (step==0 && j>0) break;
                if (step>0 && (!frontier[j] || j==i)) continue;
                const std::string& from=step==0 ? kStartId : pool[j]->id();
                Status status=ctx.times.get(from,pool[i]->id()).status();
                if (status==excluded || status==Status::NoRoute) continue;
                next[i]=true;
                if (!seen[i]) reached.push_back(pool[i]);
                seen[i]=true;
                break;
            }
        }
        // Cho phep lap diem trong tap lac quan. Khong the ket luan sai vi cat nhanh.
        if (step+1>=ctx.request.minStops() && enough(ctx.request,reached) &&
            std::find(next.begin(),next.end(),true)!=next.end()) return false;
        frontier.swap(next);
    }
    return true;
}

std::optional<FallbackCode> evidence(const SearchContext& ctx) {
    // Thu ca canh chua biet. Neu van thieu diem thi chac chan khong co duong.
    if (blocked(ctx,Status::NoRoute)) return FallbackCode::NoRoute;
    if (blocked(ctx,Status::SnapFailed)) return FallbackCode::SnapFailed;
    if (blocked(ctx,Status::Missing)) return FallbackCode::TravelMissing;
    std::vector<const Place*> hours, priced, verified;
    for (const Place* p : ctx.candidates) {
        if (p->hours()!=Hours::Unknown) hours.push_back(p);
        if (!p->price()) continue;
        priced.push_back(p);
        if (p->price()->source==Source::Verified) verified.push_back(p);
    }
    if (!enough(ctx.request,hours)) return FallbackCode::HoursUnknown;
    if (!enough(ctx.request,priced)) return FallbackCode::PriceUnknown;
    if (ctx.request.budgetMode()==BudgetMode::Strict && !enough(ctx.request,verified))
        return FallbackCode::PriceUnverified;
    return std::nullopt;
}

}  // namespace

Planner::Planner(const ITravelTimeProvider& times, const ScoringPolicy& policy, SearchLimits limits)
    : times_(times), policy_(policy), limits_(limits) {}

PlanOutcome Planner::plan(const Request& r, const std::vector<const Place*>& candidates) const {
    if (candidates.size() > static_cast<std::size_t>(kMaxCandidates)) {
        throw InvalidInput("Planner::plan: too many candidates");
    }

    const auto startClock = std::chrono::steady_clock::now();
    const auto deadline = startClock + limits_.totalTime;

    PlanOutcome out;

    // Buoc 1: Loc thuoc tinh co dinh
    const FilterResult fr = filterCandidates(r, candidates);
    for (const auto& [id, reason] : fr.rejected) {
        out.filtered.emplace_back(id, toString(reason));
    }

    // Buoc 2: Tinh mang diem luong tu hoa q[i]
    std::vector<long long> q;
    q.reserve(fr.kept.size());
    for (const Place* p : fr.kept) {
        try {
            q.push_back(quantize(policy_.score(*p)));
        } catch (const InvalidInput&) {
            // Thieu gia khi chinh sach can gia -> dat diem luong tu hoa mac dinh = 1
            q.push_back(1LL);
        }
    }

    // Buoc 3: Luot tim kiem chinh
    SearchContext mainCtx{r, fr.kept, q, times_, r.policy()};
    const SearchRunResult mainRes = runBranchAndBound(mainCtx, limits_, deadline);
    out.stats.nodes = mainRes.nodes;
    out.stats.totalNodes = mainRes.nodes;
    out.stats.searches = 1;
    out.stats.greedyFound = mainRes.greedyFound;
    out.stats.exhaustive = true;

    if (mainRes.bestRoute.has_value()) {
        out.kind = PlanOutcome::Kind::Ok;
        out.route = std::move(mainRes.bestRoute);
        out.key = std::move(mainRes.bestKey);
        out.stats.elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(
                                  std::chrono::steady_clock::now() - startClock)
                                  .count();
        return out;
    }

    // Buoc 4: Chan doan FALLBACK (toi da 5 luot noi long + 1 luot thu gio moi)
    out.kind = PlanOutcome::Kind::Fallback;

    // 4a. Kiem tra thieu nhan bat buoc ngay trong tap ung vien
    if (!enough(r,fr.kept)) {
        out.reason = FallbackCode::RequiredMissing;
        out.message = "Khong du dia diem dap ung day du cac so thich bat buoc.";
        out.suggestion = "Hay bo bot so thich bat buoc hoac mo rong ban kinh tim kiem.";
        out.stats.elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(
                                  std::chrono::steady_clock::now() - startClock)
                                  .count();
        return out;
    }

    if (auto reason=evidence(mainCtx)) {
        out.reason=*reason;
        out.message="Khong du du lieu hoac chang hop le de ghe cac diem bat buoc.";
        out.suggestion="Kiem tra ket noi, gio mo cua va gia theo ma chan doan.";
        out.stats.elapsedMs=std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now()-startClock).count();
        return out;
    }

    auto runRelaxed = [&](const Request& trial, bool ignoreClosed = false) -> std::optional<Route> {
        if (out.stats.searches >= limits_.maxSearches) return std::nullopt;
        SearchContext ctx{trial, fr.kept, q, times_, trial.policy()};
        auto result = runBranchAndBound(ctx, limits_, deadline, ignoreClosed);
        out.stats.totalNodes += result.nodes;
        ++out.stats.searches;
        return result.bestRoute;
    };

    // Moi luot chi noi long mot rang buoc cua yeu cau goc.
    if (auto waiting = runRelaxed(r.withMaxWait(r.timeMinutes()))) {
        out.reason = FallbackCode::WaitTooLong;
        out.message = "Thoi gian cho vuot gioi han.";
        out.suggestion = "Hay lui gio khoi hanh hoac tang thoi gian cho.";
        Minute delay = 0;
        for (const auto& stop : waiting->stops()) delay = std::max(delay, stop.timing.wait);
        if (delay > 0 && delay < 1440 - r.departure()) {
            auto fields = r.fields();
            fields.departure += delay;
            if (runRelaxed(Request(fields))) out.suggestedDeparture = fields.departure;
        }
    } else if (!r.meals().empty() && runRelaxed(r.withoutMealWindows())) {
        out.reason = FallbackCode::MealWindowMissed;
        out.message = "Khong the sap xep bua an trong khung gio yeu cau.";
        out.suggestion = "Hay noi rong khung gio bua an.";
    } else if (runRelaxed(r, true)) {
        out.reason = FallbackCode::Closed;
        out.message = "Dia diem dong cua trong thoi gian du kien.";
        out.suggestion = "Hay doi gio di hoac dia diem.";
    } else if (auto longer = runRelaxed(r.withTimeMinutes(std::numeric_limits<Minute>::max() - r.departure()))) {
        out.reason = FallbackCode::TimeTooShort;
        out.extraMinutesNeeded = longer->minutes() - r.timeMinutes();
        out.message = "Khong du thoi gian cho lo trinh.";
        out.suggestion = "Hay tang thoi gian hoac giam so diem.";
    } else if (auto richer = runRelaxed(r.withBudget(std::numeric_limits<Money>::max()))) {
        out.reason = FallbackCode::OverBudget;
        out.extraBudgetNeeded = richer->budgetUsed() - r.budget();
        out.message = "Ngan sach hien tai khong du.";
        out.suggestion = "Hay tang ngan sach hoac doi dia diem.";
    } else {
        out.reason=FallbackCode::NoFeasiblePlan;
        out.message="Khong tim thay lich thoa tat ca rang buoc.";
        out.suggestion="Thu thay doi thoi gian, ngan sach hoac so diem.";
    }
    out.stats.elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(
                              std::chrono::steady_clock::now() - startClock)
                              .count();
    return out;
}

}  // namespace sr
