// [Owner: N3] SmartRoute V2.3 - MinHeap.h
// Heap nhị phân cực tiểu tự cài trên std::vector (không dùng std::priority_queue).
#pragma once

#include <cstddef>
#include <vector>

#include "sr/Common.h"

namespace sr {

// Phần tử lưu trong MinHeap của Dijkstra
struct HeapNode {
    VertexId vertex = kNoVertex;  // Chỉ số đỉnh
    Millimeter dist = 0;          // Khoảng cách ứng viên từ nguồn (Millimeter)
};

// Heap cực tiểu xác định: dist nhỏ hơn trước, bằng dist thì vertex nhỏ hơn trước
class MinHeap {
public:
    // --- Thao tác heap ---

    // Chèn nút vào heap; O(log h)
    void push(HeapNode n);

    // Xem nút nhỏ nhất; O(1); ném std::out_of_range("MinHeap empty") nếu rỗng
    const HeapNode& top() const;

    // Lấy và xóa nút nhỏ nhất; O(log h); ném std::out_of_range("MinHeap empty") nếu rỗng
    HeapNode pop();

    // --- Trạng thái và thống kê ---

    // Kiểm tra heap rỗng
    bool empty() const noexcept { return a_.empty(); }

    // Lấy số phần tử hiện có trong heap
    std::size_t size() const noexcept { return a_.size(); }

    // Cấp phát trước dung lượng mảng nền
    void reserve(std::size_t n) { a_.reserve(n); }

    // Lấy tổng số lần push (phục vụ bảng đo)
    std::size_t pushCount() const noexcept { return pushes_; }

    // Lấy tổng số lần pop (phục vụ bảng đo)
    std::size_t popCount() const noexcept { return pops_; }

private:
    std::vector<HeapNode> a_;  // Mảng lưu cây heap nhị phân
    std::size_t pushes_ = 0;   // Bộ đếm số lần chèn
    std::size_t pops_ = 0;     // Bộ đếm số lần lấy ra
};

}  // namespace sr
