// [Owner: N3] SmartRoute V2.3 - GraphTravelProvider.cpp
// Cài đặt nguồn thời gian và hình học chặng từ đồ thị đi bộ OSM (chế độ --provider=graph).
#include "sr/GraphTravelProvider.h"

#include <limits>
#include <utility>

namespace sr {

namespace {

// Cộng hai giá trị Millimeter an toàn (chống tràn int64 -> kInfDist)
Millimeter safeAddMm(Millimeter a, Millimeter b) noexcept {
    // Kiểm tra ngưỡng tràn trước khi cộng
    if (a >= kInfDist - b) {
        return kInfDist;
    }
    return a + b;
}

// Quy đổi tổng quãng đường (mm) sang phút làm tròn lên một lần bằng số nguyên (tránh tràn int64)
Minute ceilMinutesFromMm(Millimeter totalMm, int metersPerHour) {
    // Quãng đường bằng 0 tương ứng 0 phút
    if (totalMm <= 0) {
        return 0;
    }
    // Mẫu số: mm đi được trong 1 giờ = metersPerHour * 1000
    const long long denom = static_cast<long long>(metersPerHour) * 1000LL;
    // Tách thương và dư để tính ceil(totalMm * 60 / denom) không tràn 64-bit
    const long long q = totalMm / denom;
    const long long r = totalMm % denom;
    const long long mins = q * 60LL + (r * 60LL + denom - 1LL) / denom;
    // Chặn tràn kiểu Minute (int)
    if (mins > std::numeric_limits<Minute>::max()) {
        throw InvalidInput("GraphTravelProvider: travel minutes overflow");
    }
    return static_cast<Minute>(mins);
}

}  // namespace

// --- Khởi tạo & Chuẩn bị dữ liệu ---

// Khởi tạo provider với đồ thị, Snapper và vận tốc đi bộ
GraphTravelProvider::GraphTravelProvider(const Graph& g, const Snapper& snapper, int metersPerHour)
    : g_(g), snapper_(snapper), metersPerHour_(metersPerHour) {
    // Kiểm tra vận tốc đi bộ phải dương
    if (metersPerHour_ <= 0) {
        throw InvalidInput("GraphTravelProvider: metersPerHour must be > 0");
    }
}

// Gắn nút cho tập điểm đầu vào và chạy Dijkstra đúng một lần cho mỗi nút nguồn duy nhất
void GraphTravelProvider::prepare(const std::vector<std::pair<std::string, Coordinates>>& points) {
    // Chặn gọi prepare quá một lần
    if (prepared_) {
        throw InvalidInput("GraphTravelProvider: already prepared");
    }
    // Kiểm tra giới hạn số điểm tối đa (START + kMaxCandidates)
    bool hasDestination=false;
    for (const auto& point:points) if (point.first=="END") hasDestination=true;
    if (points.size() > static_cast<std::size_t>(kMaxPoints+(hasDestination?1:0))) {
        throw InvalidInput("GraphTravelProvider: too many points");
    }

    // Dựng dữ liệu vào biến cục bộ để đảm bảo an toàn ngoại lệ mạnh
    std::map<std::string, Coordinates> localPoints;
    std::map<std::string, SnapResult> localSnaps;
    std::map<VertexId, ShortestPaths> localTrees;
    GraphProviderStats localStats;

    for (const auto& [id, pos] : points) {
        // Kiểm tra ID hợp lệ và chưa xuất hiện
        if (id.empty()) {
            throw InvalidInput("GraphTravelProvider: empty point id");
        }
        if (!localPoints.emplace(id, pos).second) {
            throw InvalidInput("GraphTravelProvider: duplicate point id: " + id);
        }

        // Gắn tọa độ vào nút mạng đường khả dụng
        SnapResult snapRes = snapper_.snap(pos);
        localSnaps.emplace(id, snapRes);

        if (!snapRes.ok) {
            // Ghi nhận điểm gắn nút thất bại
            ++localStats.snapFailures;
            continue;
        }

        // Ghi nhận điểm gắn nút thành công
        ++localStats.snappedPoints;

        // Chỉ chạy Dijkstra một lần cho mỗi nút nguồn duy nhất
        if (localTrees.find(snapRes.vertex) == localTrees.end()) {
            ShortestPaths sp = dijkstra(g_, snapRes.vertex);
            ++localStats.dijkstraRuns;
            localStats.heapPops += sp.heapPops;
            localStats.staleSkips += sp.staleSkips;
            localTrees.emplace(snapRes.vertex, std::move(sp));
        }
    }

    // Công bố trạng thái sau khi toàn bộ bước chuẩn bị thành công
    points_ = std::move(localPoints);
    snaps_ = std::move(localSnaps);
    trees_ = std::move(localTrees);
    stats_ = localStats;
    prepared_ = true;
}

// --- Tra cứu thời gian & Hình học chặng ---

// Tra thời gian di chuyển có hướng từ from đến to
Travel GraphTravelProvider::get(const std::string& from, const std::string& to) const {
    // Chưa chuẩn bị hoặc trùng ID -> Missing
    if (!prepared_ || from == to) {
        return Travel::missing();
    }

    // Tra kết quả gắn nút của hai đầu chặng
    const auto itFrom = snaps_.find(from);
    const auto itTo = snaps_.find(to);
    if (itFrom == snaps_.end() || itTo == snaps_.end()) {
        return Travel::missing();
    }

    // Một trong hai điểm không gắn được nút -> SnapFailed
    const SnapResult& sFrom = itFrom->second;
    const SnapResult& sTo = itTo->second;
    if (!sFrom.ok || !sTo.ok) {
        return Travel::snapFailed();
    }

    // Tra khoảng cách ngắn nhất trên cây Dijkstra từ nút nguồn
    const auto itTree = trees_.find(sFrom.vertex);
    if (itTree == trees_.end()) {
        return Travel::missing();
    }
    const Millimeter graphDist = itTree->second.dist[static_cast<std::size_t>(sTo.vertex)];
    if (graphDist == kInfDist) {
        return Travel::noRoute();
    }

    // Cộng tổng mm gồm: đoạn nối đầu + đường trên đồ thị + đoạn nối cuối
    const Millimeter totalMm = safeAddMm(safeAddMm(sFrom.connector, graphDist), sTo.connector);
    if (totalMm == kInfDist) {
        return Travel::noRoute();
    }

    // Quy đổi sang phút làm tròn lên một lần duy nhất cho cả chặng
    return Travel::available(ceilMinutesFromMm(totalMm, metersPerHour_));
}

// Dựng hình học chặng (tọa độ các điểm và danh sách EdgeId) từ from đến to
LegGeometry GraphTravelProvider::geometry(const std::string& from, const std::string& to) const {
    // Trả rỗng nếu chặng không khả dụng
    if (!get(from, to).ok()) {
        return {};
    }

    // Lấy thông tin gắn nút, tọa độ gốc và cây đường ngắn nhất
    const SnapResult& sFrom = snaps_.at(from);
    const SnapResult& sTo = snaps_.at(to);
    const Coordinates& pFrom = points_.at(from);
    const Coordinates& pTo = points_.at(to);
    const ShortestPaths& sp = trees_.at(sFrom.vertex);

    // Truy vết dãy đỉnh và dãy cạnh trên đồ thị
    const std::vector<VertexId> verts = buildPath(sFrom.vertex, sTo.vertex, sp);
    if (verts.empty()) {
        return {};
    }
    std::vector<EdgeId> edges = buildEdgePath(g_, sFrom.vertex, sTo.vertex, sp);

    // Ghép tọa độ: [điểm đầu nếu nối > 0] + các nút đường đi + [điểm cuối nếu nối > 0]
    LegGeometry out;
    out.points.reserve(verts.size() + 2);
    if (sFrom.connector > 0) {
        out.points.push_back(pFrom);
    }
    for (VertexId v : verts) {
        out.points.push_back(g_.position(v));
    }
    if (sTo.connector > 0) {
        out.points.push_back(pTo);
    }
    out.edges = std::move(edges);
    return out;
}

}  // namespace sr
