// SmartRoute V2.3 - Greedy.h
// Owner: N6. Phuong an moc va can tren cho quay lui. N1 goi tu Planner.
#pragma once
#include <optional>
#include <vector>
#include "sr/PlanComparator.h"
#include "sr/Route.h"
#include "sr/SearchContext.h"

namespace sr {

struct GreedyResult {
    Route route;
    PlanKey key;
};

// Lap tu START: moi buoc xet moi (ung vien chua ghe x {luot thuong, tung bua chua gan}) co
// times.get(last, id).ok() va Route::evaluate == Ok; chon ty le q[i] / (di + cho + ghe) LON NHAT
// (so sanh cheo bang so nguyen: q_a * t_b vs q_b * t_a). Hoa -> it phut tang them hon -> ID nho hon
// -> luot thuong truoc bua. Dung khi khong con luot hop le hoac du maxStops.
// Tra ve tien to TOT NHAT (theo PlanComparator) trong cac tien to da du dieu kien
// (covers(required, meals) && size >= minStops). Khong co -> nullopt.
std::optional<GreedyResult> greedy(const SearchContext& ctx);

// Can tren RATING/BALANCED: currentQ + tong 'slotsLeft' gia tri lon nhat trong remainingQ.
// remainingQ: q cua MOI ung vien chua ghe (KE CA noi dang den qua som). slotsLeft <= 0 -> currentQ.
// Quay lui cat khi upperBound < best.q (KHONG cat khi bang). COST khong dung ham nay.
long long upperBound(long long currentQ, std::vector<long long> remainingQ, int slotsLeft);

}  // namespace sr
