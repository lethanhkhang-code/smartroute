// SmartRoute V2.3 - MinHeap.cpp (Owner: N3)
#include "sr/MinHeap.h"

#include <stdexcept>
#include <utility>

namespace sr {  // toàn bộ dự án của nhóm bọc trong namespace sr để đảm bảo không bao giờ đụng tên với thư viện ngoài.

namespace {  // namespace không có tên (anonymous namespace) chỉ nội bộ file này được dùng

// Quy tắc so sánh ưu tiên (Ch.14 Priority Queue):
// dist nhỏ hơn ưu tiên hơn; nếu bằng dist thì vertex nhỏ hơn ưu tiên hơn.
bool hasHigherPriority(const HeapNode& x, const HeapNode& y) noexcept {
    if (x.dist != y.dist) {
        return x.dist < y.dist;
    }
    return x.vertex < y.vertex;
}

// Ch.14 (Heapify-Up / Sift-Up) trên mảng động (Ch.05) — O(log n)
void siftUp(std::vector<HeapNode>& a, std::size_t i) {
    while (i > 0) {
        std::size_t parent = (i - 1) / 2;  // Công thức tìm cha trong cây nhị phân hoàn chỉnh (Ch.13–14)
        if (hasHigherPriority(a[i], a[parent])) {
            std::swap(a[i], a[parent]);
            i = parent;
        } else {
            break;
        }
    }
}

// Ch.14 (Heapify-Down / Sift-Down) — O(log n)
void siftDown(std::vector<HeapNode>& a, std::size_t i) {
    std::size_t n = a.size();
    while (true) {
        std::size_t left = 2 * i + 1;
        std::size_t right = 2 * i + 2;
        std::size_t best = i;

        if (left < n && hasHigherPriority(a[left], a[best])) {
            best = left;
        }
        if (right < n && hasHigherPriority(a[right], a[best])) {
            best = right;
        }

        if (best != i) {
            std::swap(a[i], a[best]);
            i = best;
        } else {
            break;
        }
    }
}
}  // namespace nội bộ file này

// Ch.04 (ADT Priority Queue) + Ch.05 (Dynamic Array) + Ch.14 (Min-Heap): O(log n)
void MinHeap::push(HeapNode n) {
    a_.push_back(n);            // Thêm cuối mảng động: O(1) trung bình (Ch.05)
    ++pushes_;                  // Đếm số thao tác để đo thực nghiệm (Ch.02)
    siftUp(a_, a_.size() - 1);  // Đẩy lên giữ bất biến Cha <= Con: O(log n) (Ch.14)
}

// Xem phần tử ưu tiên nhất ở gốc mảng a_[0] — O(1)
const HeapNode& MinHeap::top() const {
    if (a_.empty()) {
        throw std::out_of_range("MinHeap empty");
    }
    return a_[0];
}

// Lấy và xóa phần tử nhỏ nhất ở gốc — O(log n)
HeapNode MinHeap::pop() {
    if (a_.empty()) {
        throw std::out_of_range("MinHeap empty");
    }
    HeapNode root = a_[0];
    a_[0] = a_.back();  // Đưa phần tử cuối lên gốc thay vì dồn mảng O(n)
    a_.pop_back();
    ++pops_;
    if (!a_.empty()) {
        siftDown(a_, 0);  // Đẩy xuống khôi phục bất biến Min-Heap: O(log n)
    }
    return root;
}
}  // namespace sr
