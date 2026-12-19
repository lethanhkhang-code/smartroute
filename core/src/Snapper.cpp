#include "sr/Snapper.h"
#include "sr/Geo.h"
#include "sr/Sorting.h"
#include <cmath>

namespace sr {
namespace {
struct Candidate {
    Millimeter distance;
    VertexId vertex;
};

bool nearer(const Candidate& a, const Candidate& b) {
    if (a.distance != b.distance) return a.distance < b.distance;
    return a.vertex < b.vertex;
}
}

// Chi muon graph. Ben goi giu graph song va khong sua trong luc snap.
Snapper::Snapper(const Graph& g, SnapOptions opt) : g_(g), opt_(opt) {
    if (opt_.k < 3 || opt_.k > 5) throw InvalidInput("Snapper: k must be 3..5");
    if (!std::isfinite(opt_.maxConnectorMeters) || opt_.maxConnectorMeters <= 0)
        throw InvalidInput("Snapper: maxConnectorMeters must be > 0");
}

SnapResult Snapper::snap(const Coordinates& p) const {
    const int count = g_.getVertexCount();
    if (count == 0) return {false, kNoVertex, 0, "EMPTY_GRAPH"};
    std::vector<Candidate> candidates;
    candidates.reserve(count);
    for (VertexId v = 0; v < count; ++v) {
        const double meters = haversineMeters(p, g_.position(v));
        if (!std::isfinite(meters) || meters < 0 || meters >= static_cast<double>(kInfDist) / 1000)
            throw DataError("invalid Haversine distance");
        candidates.push_back({std::llround(meters * 1000), v});
    }
    mergeSort(candidates, nearer);
    if (candidates.front().distance / 1000.0 > opt_.maxConnectorMeters)
        return {false, kNoVertex, 0, "NO_VERTEX_IN_RANGE"};

    // Chon trong k nut gan nhat, khong loc bac truoc khi lay k.
    for (int i = 0; i < count && i < opt_.k; ++i) {
        const Candidate& candidate = candidates[i];
        if (candidate.distance / 1000.0 > opt_.maxConnectorMeters) break;
        const VertexId v = candidate.vertex;
        if (g_.inDegree(v) > 0 && g_.outDegree(v) > 0)
            return {true, v, candidate.distance, ""};
    }
    return {false, kNoVertex, 0, "NO_USABLE_VERTEX"};
}
} // namespace sr
