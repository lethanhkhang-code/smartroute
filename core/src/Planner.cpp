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

// Moi nhu cau phai duoc gan cho mot diem rieng, ke ca hai nhu cau cung tag.
bool coversPlaceGroups(const Route& route, const Request& request) {
    const auto& groups=request.fields().requiredPlaceGroups;
    if (groups.size()>route.size()) return false;
    std::vector<bool> assigned(route.size(),false);
    auto match=[&](auto& self,std::size_t group)->bool {
        if (group==groups.size()) return true;
        for (std::size_t i=0;i<route.size();++i) {
            if (assigned[i]) continue;
            const auto& ids=groups[group];
            const auto& id=route.stops()[i].place.id();
            if (std::find(ids.begin(),ids.end(),id)==ids.end()) continue;
            assigned[i]=true;
            if (self(self,group+1)) return true;
            assigned[i]=false;
        }
        return false;
    };
    return match(match,0);
}

double routeDistance(const Route& route,const Request& request,bool includeEnd=true) {
    double meters=0;
    std::string from=kStartId;
    for (const auto& stop:route.stops()) {
        const auto edge=request.fields().distanceEdges.find({from,stop.place.id()});
        if (edge==request.fields().distanceEdges.end()) return std::numeric_limits<double>::infinity();
        meters+=edge->second;
        from=stop.place.id();
    }
    if (includeEnd && request.fields().destination) {
        const auto edge=request.fields().distanceEdges.find({from,"END"});
        if (edge==request.fields().distanceEdges.end()) return std::numeric_limits<double>::infinity();
        meters+=edge->second;
    }
    return meters;
}

PlanKey buildPlanKey(const Route& route, long long totalQ, const Request& request,const ITravelTimeProvider& times) {
    PlanKey key;
    key.q = totalQ;
    key.totalMin = route.minutes();
    if (request.fields().destination) key.totalMin+=times.get(route.lastId(),"END").minutes();
    key.budgetUsed = route.budgetUsed();
    if (request.fields().optimizeDistance) key.distanceMeters=routeDistance(route,request);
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
    if (!ignoreClosed && !req.fields().optimizeDistance && !req.fields().destination) {
        if (auto gRes = greedy(ctx); gRes.has_value() && coversPlaceGroups(gRes->route,req)) {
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
        if ((res.nodes & 1023U) == 0 && std::chrono::steady_clock::now() > deadline) {
            throw SearchInterrupted("time limit exceeded");
        }
        if (req.fields().optimizeDistance && res.bestRoute &&
            routeDistance(route,req,false)>res.bestKey.distanceMeters) return;

        // Kiem tra nghiem hien tai co hop le hoan chinh khong
        if (static_cast<int>(route.size()) >= req.minStops() &&
            route.covers(req.required(), req.meals()) && coversPlaceGroups(route,req) &&
            (!req.fields().destination || (ctx.times.get(route.lastId(),"END").ok() &&
             ctx.times.get(route.lastId(),"END").minutes()<=req.timeMinutes()-route.minutes()))) {
            PlanKey key = buildPlanKey(route, curQ,req,ctx.times);
            const bool shorter=req.fields().optimizeDistance && key.distanceMeters<res.bestKey.distanceMeters;
            const bool sameDistance=!req.fields().optimizeDistance || key.distanceMeters==res.bestKey.distanceMeters;
            if (!res.bestRoute.has_value() || shorter || (sameDistance && PlanComparator::isBetter(key, res.bestKey, ctx.policy))) {
                res.bestRoute = route;
                res.bestKey = std::move(key);
            }
        }

        const int slotsLeft = req.maxStops() - static_cast<int>(route.size());
        if (slotsLeft <= 0) {
            return;
        }

        // COST uu tien ngan sach. Diem thap hon van co the cho lo trinh re hon.
        if (!req.fields().optimizeDistance && res.bestRoute && ctx.policy == PolicyKind::Cost &&
            route.budgetUsed() > res.bestKey.budgetUsed) {
            return;
        }
        if (!req.fields().optimizeDistance && res.bestRoute && ctx.policy != PolicyKind::Cost) {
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
            if (req.fields().optimizeDistance && !req.fields().distanceEdges.count({fromId,p->id()})) continue;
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

}  // namespace

Planner::Planner(const ITravelTimeProvider& times, const ScoringPolicy& policy, SearchLimits limits)
    : times_(times), policy_(policy), limits_(limits) {}

PlanOutcome Planner::plan(const Request& r, const std::vector<const Place*>& candidates) const {
    if (candidates.size() > static_cast<std::size_t>(kMaxCandidates)) {
        throw InvalidInput("Planner::plan: too many candidates");
    }

    if (r.fields().destination) for (const Place* p:candidates)
        if (p && p->id()=="END") throw InvalidInput("reserved destination id");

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
    const bool missingMeal = std::any_of(r.meals().begin(), r.meals().end(), [&](const auto& meal) {
        const auto needed = std::count_if(r.meals().begin(), r.meals().end(),
            [&](const auto& m) { return m.tag == meal.tag; });
        const auto available = std::count_if(fr.kept.begin(), fr.kept.end(),
            [&](const Place* p) { return p && p->has(meal.tag); });
        return available < needed;
    });
    if (static_cast<int>(fr.kept.size()) < r.minStops() || missingMeal ||
        !hasAllRequiredTags(r.required(), fr.kept)) {
        out.reason = FallbackCode::RequiredMissing;
        out.message = "Khong du dia diem dap ung day du cac so thich bat buoc.";
        out.suggestion = "Hay bo bot so thich bat buoc hoac mo rong ban kinh tim kiem.";
        out.stats.elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(
                                  std::chrono::steady_clock::now() - startClock)
                                  .count();
        return out;
    }

    // Chỉ kết luận khi mọi chặng xuất phát đều gặp cùng một lỗi.
    const auto first = times_.get(kStartId, fr.kept.front()->id()).status();
    if (first != Status::Available && std::all_of(fr.kept.begin(), fr.kept.end(), [&](const Place* p) {
            return times_.get(kStartId, p->id()).status() == first;
        })) {
        if (first == Status::NoRoute) {
            out.reason = FallbackCode::NoRoute;
            out.message = "Không có đường từ điểm xuất phát tới các địa điểm đã chọn.";
        } else if (first == Status::SnapFailed) {
            out.reason = FallbackCode::SnapFailed;
            out.message = "Không ghép được tọa độ vào mạng đường.";
        } else {
            out.reason = FallbackCode::TravelMissing;
            out.message = "Thiếu thời gian di chuyển từ điểm xuất phát.";
        }
        out.suggestion = "Thử đổi điểm xuất phát hoặc phương tiện.";
        out.stats.elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - startClock).count();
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
        const Minute tail=r.fields().destination?times_.get(longer->lastId(),"END").minutes():0;
        out.extraMinutesNeeded = longer->minutes()+tail-r.timeMinutes();
        out.message = "Khong du thoi gian cho lo trinh.";
        out.suggestion = "Hay tang thoi gian hoac giam so diem.";
    } else if (auto richer = runRelaxed(r.withBudget(std::numeric_limits<Money>::max()))) {
        out.reason = FallbackCode::OverBudget;
        out.extraBudgetNeeded = richer->budgetUsed() - r.budget();
        out.message = "Ngan sach hien tai khong du.";
        out.suggestion = "Hay tang ngan sach hoac doi dia diem.";
    } else {
        bool anyPriceUnknown = false;
        bool anyPriceUnverified = false;
        bool anyHoursUnknown = false;
        for (const Place* p : fr.kept) {
            if (!p) continue;
            if (!p->price().has_value()) {
                anyPriceUnknown = true;
            } else if (r.budgetMode() == BudgetMode::Strict && p->price()->source != Source::Verified) {
                anyPriceUnverified = true;
            }
            if (p->hours() == Hours::Unknown) {
                anyHoursUnknown = true;
            }
        }
        if (anyPriceUnknown) {
            out.reason = FallbackCode::PriceUnknown;
            out.message = "Co dia diem bat buoc chua co thong tin gia.";
            out.suggestion = "Hay bo sung gia du kien hoac chon dia diem khac.";
        } else if (anyPriceUnverified) {
            out.reason = FallbackCode::PriceUnverified;
            out.message = "Che do STRICT yeu cau gia da xac thuc (VERIFIED).";
            out.suggestion = "Hay chuyen sang che do FLEXIBLE.";
        } else if (anyHoursUnknown) {
            out.reason = FallbackCode::HoursUnknown;
            out.message = "Co dia diem chua ro gio mo cua.";
            out.suggestion = "Hay chon dia diem co gio mo cua ro rang.";
        } else {
            out.reason = FallbackCode::NoFeasiblePlan;
            out.message = "Khong tim thay lo trinh kha thi voi cac rang buoc hien tai.";
            out.suggestion = "Hay thu noi long rang buoc ve gio mo cua, ngan sach hoac so diem dung.";
        }
    }
    out.stats.elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(
                              std::chrono::steady_clock::now() - startClock)
                              .count();
    return out;
}

}  // namespace sr
