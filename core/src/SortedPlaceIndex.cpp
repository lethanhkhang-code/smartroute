// N3. SortedPlaceIndex.cpp — Chi muc dia diem sap xep tang dan theo (lat, id).
#include "sr/manual/SortedPlaceIndex.h"
#include "sr/Sorting.h"

namespace sr::manual {

namespace {  // Ham phu noi bo file nay (Ch.04 ADT — dong goi, giau cai dat)

// Quy tac so sanh khoa: lat nho hon dung truoc; bang lat thi id nho hon dung truoc.
bool lessKey(const PointKey& a, const PointKey& b) noexcept {
    if (a.lat != b.lat) {
        return a.lat < b.lat;
    }
    return a.id < b.id;
}

// Ch.09 (Binary Search): tim vi tri dau tien co (lat, id) >= target — O(log n)
std::size_t lowerByKey(const DynamicArray<PointKey>& keys, const PointKey& target) {
    std::size_t left = 0;
    std::size_t right = keys.size();
    while (left < right) {
        std::size_t mid = left + (right - left) / 2;  // Tranh tran so khi cong (left + right)
        if (lessKey(keys.at(mid), target)) {
            left = mid + 1;
        } else {
            right = mid;
        }
    }
    return left;
}

}  // namespace

// 1. Dung lai toan bo chi muc bang Merge Sort cua N2 (Ch.12 Divide-and-Conquer) — O(n log n)
void SortedPlaceIndex::build(const PointKey* keys, std::size_t n) {
    if (n > 0 && keys == nullptr) {
        throw InvalidInput("SortedPlaceIndex::build: con tro keys rong");
    }

    keys_.clear();
    if (n == 0) {
        return;
    }

    // Cap phat truoc va nap vao DynamicArray cua N5, sau do sap truc tiep bang mergeSort cua N2
    keys_.reserve(n);
    for (std::size_t i = 0; i < n; ++i) {
        keys_.pushBack(keys[i]);
    }
    sr::mergeSort(keys_.data(), keys_.size(), lessKey);
}

// 2. Chen 1 diem vao dung vi tri giu mang sap xep (Ch.09 Binary Search + Ch.05 Dynamic Array) — O(n)
void SortedPlaceIndex::insert(const PointKey& key) {
    std::size_t pos = lowerByKey(keys_, key);
    keys_.insert(pos, key);  // DynamicArray tu dich phai cac phan tu tu pos sang phai 1 o
}

// 3. Tim va xoa dung diem co (lat, id) (Ch.09 Binary Search + Ch.05 Dynamic Array) — O(n)
bool SortedPlaceIndex::erase(double lat, const std::string& id) {
    PointKey target{lat, 0.0, id, 0};
    std::size_t pos = lowerByKey(keys_, target);

    if (pos < keys_.size() && keys_.at(pos).lat == lat && keys_.at(pos).id == id) {
        keys_.erase(pos);
        return true;
    }
    return false;
}

// 4. Tim vi tri dau tien co keys_[i].lat >= lat bang Binary Search (Ch.09) — O(log n)
std::size_t SortedPlaceIndex::lower(double lat) const {
    std::size_t left = 0;
    std::size_t right = keys_.size();
    while (left < right) {
        std::size_t mid = left + (right - left) / 2;
        if (keys_.at(mid).lat < lat) {
            left = mid + 1;
        } else {
            right = mid;
        }
    }
    return left;
}

// 5. Tim vi tri dau tien co keys_[i].lat > lat bang Binary Search (Ch.09) — O(log n)
std::size_t SortedPlaceIndex::upper(double lat) const {
    std::size_t left = 0;
    std::size_t right = keys_.size();
    while (left < right) {
        std::size_t mid = left + (right - left) / 2;
        if (keys_.at(mid).lat <= lat) {
            left = mid + 1;
        } else {
            right = mid;
        }
    }
    return left;
}

// 6. Tra cuu tat ca slot nam trong khung toa do box (giu nguyen phan da viet san) — O(log n + m), m la so diem trong dai vi do
std::vector<std::size_t> SortedPlaceIndex::range(Bounds box) const {
    box.validate();
    std::vector<std::size_t> result;
    const auto end = upper(box.north);
    for (auto i = lower(box.south); i < end; ++i) {
        const auto& key = keys_.at(i);
        if (box.west <= key.lng && key.lng <= box.east) {
            result.push_back(key.slot);
        }
    }
    return result;
}

}  // namespace sr::manual
