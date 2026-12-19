// SmartRoute V2.3 - Algorithms.cpp (Owner: N3)
#include "sr/Algorithms.h"
#include "sr/MinHeap.h"
#include <utility>

namespace sr {

// 1. Tìm đường ngắn nhất bằng MinHeap (Ch.14 Priority Queue) — O((V + E) log V)
ShortestPaths dijkstra(const Graph& g, VertexId source) {
    int numVertices = g.getVertexCount();
    if (source < 0 || source >= numVertices) {
        throw InvalidInput("dijkstra: source nam ngoai pham vi do thi");
    }

    // Khởi tạo bảng kết quả ban đầu (Ch.05 Dynamic Arrays)
    ShortestPaths result;
    result.source = source;
    result.dist.assign(numVertices, kInfDist);
    result.parent.assign(numVertices, kNoVertex);
    result.parentEdge.assign(numVertices, kNoEdge);
    result.dist[source] = 0;

    // Tạo MinHeap và đưa đỉnh xuất phát vào đầu tiên (Ch.14)
    MinHeap heap;
    heap.push({source, 0});

    while (!heap.empty()) {
        HeapNode current = heap.pop();
        result.heapPops++;

        int u = current.vertex;
        if (current.dist > result.dist[u]) {
            result.staleSkips++;  // Bỏ qua bản ghi cũ trong heap
            continue;
        }

        // Duyệt tất cả các cạnh kề xuất phát từ đỉnh u
        const std::vector<Edge>& neighbors = g.getNeighbors(u);
        for (const Edge& e : neighbors) {
            // [Ch.01 Tiền điều kiện / Phòng thủ 2 lớp] Chặn cạnh trọng số âm vì Dijkstra chỉ đúng khi weight >= 0
            if (e.weight < 0) {
                throw InvalidInput("dijkstra: canh co trong so am");
            }
            if (e.weight > kInfDist - result.dist[u]) {
                continue;  // [Phòng thủ tràn số - CONTRACT] Chống tràn 64-bit khi cộng với kInfDist
            }

            int v = e.to;
            Millimeter newDist = result.dist[u] + e.weight;
            if (newDist < result.dist[v]) {
                result.dist[v] = newDist;
                result.parent[v] = u;
                result.parentEdge[v] = e.id;
                result.relaxations++;
                heap.push({v, newDist});
            }
        }
    }

    return result;
}

// 2. Truy vết dãy ĐỈNH từ source -> target (Ch.05: mảng + 2 vị trí left/right) — O(V)
std::vector<VertexId> buildPath(VertexId source, VertexId target, const ShortestPaths& sp) {
    // [Phòng thủ dữ liệu - Ngoài giáo trình] Đảm bảo 2 mảng dist và parent cùng kích thước
    if (sp.parent.size() != sp.dist.size()) {
        throw DataError("buildPath: kich thuoc mang parent khong khop dist");
    }
    int n = static_cast<int>(sp.dist.size());
    if (source < 0 || source >= n || target < 0 || target >= n || source != sp.source) {
        throw InvalidInput("buildPath: source hoac target khong hop le");
    }
    if (source == target) {
        return {source};  // Nguồn trùng đích
    }
    if (sp.dist[target] == kInfDist) {
        return {};  // Không tới được
    }

    // Dò ngược từ target về source theo mảng parent
    std::vector<VertexId> path;
    int current = target;
    int steps = 0;

    while (current != source) {
        if (current < 0 || current >= n || steps >= n) {
            throw DataError("buildPath: chuoi parent bi loi hoac vong tron");
        }
        path.push_back(current);
        current = sp.parent[current];
        steps++;
    }
    path.push_back(source);

    // Đảo ngược mảng path bằng 2 vị trí left/right (Ch.05 Two Pointers)
    int left = 0;
    int right = static_cast<int>(path.size()) - 1;
    while (left < right) {
        std::swap(path[left], path[right]);
        left++;
        right--;
    }

    return path;
}

// 3. Truy vết dãy ID CẠNH từ source -> target (y hệt sườn buildPath) — O(V)
std::vector<EdgeId> buildEdgePath(const Graph& g, VertexId source, VertexId target, const ShortestPaths& sp) {
    // [Phòng thủ dữ liệu - Ngoài giáo trình] Đảm bảo 3 mảng dist, parent, parentEdge cùng kích thước
    if (sp.parent.size() != sp.dist.size() || sp.parentEdge.size() != sp.dist.size()) {
        throw DataError("buildEdgePath: kich thuoc mang ShortestPaths khong khop");
    }
    int n = static_cast<int>(sp.dist.size());
    if (source < 0 || source >= n || target < 0 || target >= n || source != sp.source) {
        throw InvalidInput("buildEdgePath: source hoac target khong hop le");
    }
    if (source == target || sp.dist[target] == kInfDist) {
        return {};
    }

    std::vector<EdgeId> edges;
    int current = target;
    int steps = 0;

    while (current != source) {
        if (current < 0 || current >= n || steps >= n) {
            throw DataError("buildEdgePath: chuoi parent bi loi");
        }
        EdgeId edgeId = sp.parentEdge[current];
        if (edgeId < 0 || edgeId >= g.getEdgeCount()) {
            throw DataError("buildEdgePath: parentEdge khong hop le");
        }
        // [Phòng thủ 2 lớp - Ngoài giáo trình] Kiểm tra cạnh có đúng nối từ parent[current] -> current không
        const Edge& e = g.edge(edgeId);
        if (e.from != sp.parent[current] || e.to != current) {
            throw DataError("buildEdgePath: canh cha khong khop hai dau dinh");
        }
        edges.push_back(edgeId);
        current = sp.parent[current];
        steps++;
    }

    // Đảo ngược mảng edges bằng 2 vị trí left/right
    int left = 0;
    int right = static_cast<int>(edges.size()) - 1;
    while (left < right) {
        std::swap(edges[left], edges[right]);
        left++;
        right--;
    }

    return edges;
}

// 4. Cộng tổng chiều dài các cạnh trên đường đi — O(số cạnh)
Millimeter pathLength(const Graph& g, const std::vector<EdgeId>& edges) {
    Millimeter total = 0;
    for (EdgeId edgeId : edges) {
        Millimeter w = g.edge(edgeId).weight;
        // [Ch.01 Tính đúng đắn / CONTRACT] Chặn trọng số âm và chống tràn số 64-bit khi cộng dồn
        if (w < 0 || w > kInfDist - total) {
            throw DataError("pathLength: trong so am hoac tran so");
        }
        total += w;
    }
    return total;
}

}  // namespace sr
