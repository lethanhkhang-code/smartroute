// SmartRoute V2.3 - Graph.h
// Owner: N2. HOP DONG N2 -> N3. Do thi CO HUONG, danh sach ke, trong so Millimeter >= 0, cho phep canh song song.
#pragma once
#include <optional>
#include <vector>
#include "sr/Common.h"
#include "sr/Coordinates.h"
#include "sr/HashMap.h"

namespace sr {

struct Edge {
    EdgeId id = kNoEdge;       // chi so toan cuc 0..E-1, theo thu tu addEdge
    VertexId from = kNoVertex;
    VertexId to = kNoVertex;
    Millimeter weight = 0;     // >= 0
};

class Graph {
public:
    Graph() = default;
    Graph(const Graph&) = default;
    Graph(Graph&&) = default;
    Graph& operator=(const Graph& other);
    Graph& operator=(Graph&& other);

    // Them dinh moi, tra ve chi so lien tiep (0, 1, 2, ...). osmId trung -> InvalidInput.
    VertexId addVertex(OsmId osmId, const Coordinates& pos);
    // CHI them u -> v (khong tu them chieu nguoc). u/v ngoai mien hoac w < 0 -> InvalidInput.
    // u == v (khuyen) duoc chap nhan. Canh song song duoc giu rieng (id khac nhau). Tra ve EdgeId moi.
    EdgeId addEdge(VertexId u, VertexId v, Millimeter w);

    int getVertexCount() const noexcept;
    int getEdgeCount() const noexcept;
    // Cac canh DI RA tu u, theo thu tu them. u ngoai mien -> InvalidInput.
    const std::vector<Edge>& getNeighbors(VertexId u) const;
    const Edge& edge(EdgeId e) const;                // ngoai mien -> InvalidInput
    const Coordinates& position(VertexId v) const;   // ngoai mien -> InvalidInput
    OsmId osmId(VertexId v) const;                   // ngoai mien -> InvalidInput
    std::optional<VertexId> findVertex(OsmId osmId) const;  // tra qua HashMap, O(1) trung binh
    int inDegree(VertexId v) const;                  // dung cho Snapper
    int outDegree(VertexId v) const;

private:
    // Move cua HashMap co the cap phat. Lam truoc khi lay cac mang cua nguon.
    HashMap<OsmId, VertexId> index_;
    std::vector<Coordinates> pos_;
    std::vector<OsmId> osm_;
    std::vector<std::vector<Edge>> adj_;
    std::vector<Edge> edges_;
    std::vector<int> inDeg_;
};

}  // namespace sr
