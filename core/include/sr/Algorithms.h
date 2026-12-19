// [Owner: N3] SmartRoute V2.3 - Algorithms.h
// Giao diện thuật toán Dijkstra (lazy, dùng MinHeap tự cài) và truy vết đường đi trên Graph của N2.
#pragma once

#include <cstddef>
#include <vector>

#include "sr/Common.h"
#include "sr/Graph.h"

namespace sr {

// Kết quả đường đi ngắn nhất một nguồn và thống kê thực thi
struct ShortestPaths {
    VertexId source = kNoVertex;       // Đỉnh nguồn
    std::vector<Millimeter> dist;      // Khoảng cách ngắn nhất (kInfDist nếu không tới, dist[source] = 0)
    std::vector<VertexId> parent;      // Đỉnh cha (kNoVertex cho nguồn và đỉnh không tới)
    std::vector<EdgeId> parentEdge;    // Cạnh cuối trên đường ngắn nhất (kNoEdge cho nguồn/không tới)

    // --- Thống kê thực thi ---
    std::size_t heapPops = 0;          // Số lần pop khỏi heap
    std::size_t staleSkips = 0;        // Số bản ghi cũ bị bỏ qua (dist trong heap > dist hiện tại)
    std::size_t relaxations = 0;       // Số lần cập nhật khoảng cách thành công
};

// --- Đường đi ngắn nhất và truy vết ---

// Lazy Dijkstra từ source (chống tràn cộng khoảng cách, ưu tiên cạnh duyệt trước khi bằng); O((V + E) log V), bộ nhớ O(V + E); ném InvalidInput nếu source ngoài miền
ShortestPaths dijkstra(const Graph& g, VertexId source);

// Truy vết dãy đỉnh source -> target ({source} nếu trùng, {} nếu không tới); ném InvalidInput nếu ngoài miền/sai nguồn, DataError nếu chuỗi cha hỏng
std::vector<VertexId> buildPath(VertexId source, VertexId target, const ShortestPaths& sp);

// Truy vết dãy EdgeId source -> target qua parentEdge (hỗ trợ cạnh song song; {} nếu trùng/không tới); ném DataError nếu chuỗi cha hỏng
std::vector<EdgeId> buildEdgePath(const Graph& g, VertexId source, VertexId target, const ShortestPaths& sp);

// Tính tổng trọng số dãy cạnh (đối chiếu bất biến pathLength == dist[target])
Millimeter pathLength(const Graph& g, const std::vector<EdgeId>& edges);

}  // namespace sr
