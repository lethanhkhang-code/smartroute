// N6. Chi muc xep hang cua MC2. N4 duyet giao dien.
#pragma once
#include "sr/manual/PlaceQuery.h"
#include <array>

namespace sr::manual {
enum class TopOrder { RatingDesc, PriceAsc };
constexpr std::size_t kTopLimit = 10;

struct TopQuery {
    PlaceFilter filter;  // page phai bang 1
    TopOrder rank = TopOrder::RatingDesc;
    std::size_t k = kTopLimit;
};
struct TopResult {
    PlaceRefs items; // tot nhat truoc
    std::size_t total = 0;        // so diem qua loc, truoc gioi han k
};
struct RankKey {
    const Place* place = nullptr;
};

// Bat bien: 0 <= size_ <= limit_ <= kTopLimit, limit_ > 0.
// Tu cai siftUp/siftDown. Goc la phan tu kem nhat dang giu.
// Chi muon Place trong truy van. Cung mot phep so sanh cho moi thao tac.
class BoundedHeap {
    std::array<RankKey, kTopLimit> entries_{};
    std::size_t size_ = 0;
    std::size_t limit_;
    TopOrder rank_;
    bool better(RankKey a, RankKey b) const;
    void siftDown();
public:
    BoundedHeap(std::size_t limit, TopOrder rank);
    std::size_t size() const noexcept { return size_; }
    void offer(const RankKey& candidate);
    RankKey popWorst(); // rong -> InvalidInput
};

// N6 goi filterPlaces cua N4. k ngoai [1,10] hoac page khac 1 -> InvalidInput.
TopResult topPlaces(const IPlaces& places, const TopQuery& query, const Draft* selected);
}
