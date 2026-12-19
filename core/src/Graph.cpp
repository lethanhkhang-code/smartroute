#include "sr/Graph.h"
#include <limits>
#include <utility>

namespace sr {
namespace {
void checkVertex(VertexId vertex, int count) {
    if (vertex < 0 || vertex >= count) throw InvalidInput("invalid vertex");
}
}

Graph& Graph::operator=(const Graph& other) {
    // Neu copy loi, ca chi muc va cac mang cu van con nguyen.
    if (this != &other) {
        Graph copy(other);
        *this = std::move(copy);
    }
    return *this;
}

Graph& Graph::operator=(Graph&& other) {
    if (this == &other) return *this;
    index_ = std::move(other.index_);
    pos_ = std::move(other.pos_);
    osm_ = std::move(other.osm_);
    adj_ = std::move(other.adj_);
    edges_ = std::move(other.edges_);
    inDeg_ = std::move(other.inDeg_);
    return *this;
}

VertexId Graph::addVertex(OsmId osmId, const Coordinates& pos) {
    const VertexId vertex = getVertexCount();
    if (vertex == std::numeric_limits<VertexId>::max()) throw InvalidInput("too many vertices");
    if (!index_.insert(osmId, vertex)) throw InvalidInput("duplicate OSM id");

    // Cac mang cung chi so phai luon mo ta cung mot dinh.
    const std::size_t oldSize = pos_.size();
    try {
        pos_.push_back(pos);
        osm_.push_back(osmId);
        adj_.emplace_back();
        inDeg_.push_back(0);
    } catch (...) {
        // Neu cap phat loi, chi go nhung phan tu vua them.
        index_.erase(osmId);
        if (pos_.size() > oldSize) pos_.pop_back();
        if (osm_.size() > oldSize) osm_.pop_back();
        if (adj_.size() > oldSize) adj_.pop_back();
        if (inDeg_.size() > oldSize) inDeg_.pop_back();
        throw;
    }
    return vertex;
}

EdgeId Graph::addEdge(VertexId u, VertexId v, Millimeter w) {
    checkVertex(u, getVertexCount());
    checkVertex(v, getVertexCount());
    if (w < 0 || w >= kInfDist) throw InvalidInput("invalid edge length");
    const EdgeId id = getEdgeCount();
    if (id == std::numeric_limits<EdgeId>::max()) throw InvalidInput("too many edges");
    // Moi cung co id rieng, ke ca khuyen va canh song song.
    const Edge edge{id, u, v, w};
    edges_.push_back(edge);
    try {
        adj_[u].push_back(edge);
    } catch (...) {
        edges_.pop_back();
        throw;
    }
    ++inDeg_[v];
    return id;
}

int Graph::getVertexCount() const noexcept { return static_cast<int>(pos_.size()); }
int Graph::getEdgeCount() const noexcept { return static_cast<int>(edges_.size()); }

const std::vector<Edge>& Graph::getNeighbors(VertexId u) const {
    checkVertex(u, getVertexCount());
    return adj_[u];
}

const Edge& Graph::edge(EdgeId e) const {
    if (e < 0 || e >= getEdgeCount()) throw InvalidInput("invalid edge");
    return edges_[e];
}

const Coordinates& Graph::position(VertexId v) const {
    checkVertex(v, getVertexCount());
    return pos_[v];
}

OsmId Graph::osmId(VertexId v) const {
    checkVertex(v, getVertexCount());
    return osm_[v];
}

std::optional<VertexId> Graph::findVertex(OsmId osmId) const {
    const VertexId* vertex = index_.find(osmId);
    if (!vertex) return std::nullopt;
    return *vertex;
}

int Graph::inDegree(VertexId v) const {
    checkVertex(v, getVertexCount());
    return inDeg_[v];
}

int Graph::outDegree(VertexId v) const {
    return static_cast<int>(getNeighbors(v).size());
}
} // namespace sr
