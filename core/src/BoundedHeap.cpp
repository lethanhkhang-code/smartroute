#include "sr/manual/BoundedHeap.h"
namespace sr::manual {
BoundedHeap::BoundedHeap(std::size_t limit, TopOrder rank)
    : limit_(limit), rank_(rank) {
    if (limit == 0 || limit > kTopLimit) throw InvalidInput("k");
    if (rank != TopOrder::RatingDesc && rank != TopOrder::PriceAsc)
        throw InvalidInput("top rank");
}
bool BoundedHeap::better(RankKey a,RankKey b) const {
    const auto& x=*a.place;
    const auto& y=*b.place;
    if (rank_==TopOrder::RatingDesc) {
        if (x.rating()!=y.rating()) return x.rating()>y.rating();
    } else {
        if (bool(x.price())!=bool(y.price())) return bool(x.price());
        if (x.price() && x.price()->expected!=y.price()->expected)
            return x.price()->expected<y.price()->expected;
    }
    return x.id()<y.id();
}
void BoundedHeap::siftDown() {
    std::size_t i=0;
    while (2*i+1<size_) {
        auto child=2*i+1;
        if (child+1<size_ && better(entries_[child],entries_[child+1])) ++child;
        if (!better(entries_[i],entries_[child])) break;
        std::swap(entries_[i],entries_[child]);
        i=child;
    }
}
void BoundedHeap::offer(const RankKey& candidate) {
    if (!candidate.place) throw InvalidInput("place");
    if (size_==limit_) {
        if (better(candidate,entries_[0])) {
            entries_[0]=candidate;
            siftDown();
        }
        return;
    }
    // Khi con cho, day ung vien kem hon len phia goc.
    auto i=size_++;
    entries_[i]=candidate;
    while (i && better(entries_[(i-1)/2],entries_[i])) {
        std::swap(entries_[i],entries_[(i-1)/2]);
        i=(i-1)/2;
    }
}
RankKey BoundedHeap::popWorst() {
    if (!size_) throw InvalidInput("empty heap");
    auto result=entries_[0];
    entries_[0]=entries_[--size_];
    entries_[size_]={};
    siftDown();
    return result;
}
TopResult topPlaces(const IPlaces& places, const TopQuery& q, const Draft* selected) {
    if (q.filter.page!=1) throw InvalidInput("top page");
    BoundedHeap heap(q.k,q.rank);
    auto matches=filterPlaces(places,q.filter,selected);
    for (auto p:matches) heap.offer({p});
    TopResult out{{},matches.size()};
    out.items.resize(heap.size());
    // Lay tu kem den tot, ghi nguoc de ket qua tot nhat dung dau.
    while (heap.size()) {
        auto i=heap.size()-1;
        out.items[i]=heap.popWorst().place;
    }
    return out;
}
}
