// [Owner: N3] SmartRoute V2.3 - GraphTravelProvider.h
// Nguồn thời gian di chuyển chế độ --provider=graph: tính ma trận P x P từ mạng đi bộ OSM.
#pragma once

#include <cstddef>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "sr/Algorithms.h"
#include "sr/Graph.h"
#include "sr/Snapper.h"
#include "sr/Travel.h"

namespace sr {

// Thống kê gắn nút và chạy Dijkstra của GraphTravelProvider
struct GraphProviderStats {
    int snappedPoints = 0;       // Số điểm gắn nút thành công
    int snapFailures = 0;        // Số điểm gắn nút thất bại
    int dijkstraRuns = 0;        // Số lần chạy Dijkstra (= số nút nguồn khác nhau)
    std::size_t heapPops = 0;    // Tổng số lần pop khỏi heap
    std::size_t staleSkips = 0;  // Tổng số bản ghi cũ bị bỏ qua
};

// Bộ cung cấp thời gian và hình học chặng dựa trên đồ thị OSM
class GraphTravelProvider final : public ITravelTimeProvider {
public:
    // Khởi tạo với tham chiếu đồ thị và Snapper (phải sống lâu hơn provider); ném InvalidInput nếu metersPerHour <= 0
    GraphTravelProvider(const Graph& g, const Snapper& snapper, int metersPerHour = 5000);

    // Gắn nút danh sách điểm ("START" + các Place) và chạy Dijkstra cho từng nút nguồn duy nhất (chỉ gọi 1 lần);
    // ném InvalidInput nếu đã prepare, trùng ID hoặc vượt kMaxPoints
    void prepare(const std::vector<std::pair<std::string, Coordinates>>& points);

    // Trả thời gian chặng from -> to (Missing/SnapFailed/NoRoute hoặc làm tròn lên một lần bằng số nguyên từ tổng mm)
    Travel get(const std::string& from, const std::string& to) const override;

    // Dựng hình học chặng (gồm đầu nối nếu > 0, tọa độ nút buildPath và dãy buildEdgePath); trả rỗng nếu get() lỗi
    LegGeometry geometry(const std::string& from, const std::string& to) const override;

    // Trả tên nguồn thời gian ("graph")
    std::string name() const override { return "graph"; }

    // Lấy thống kê thực thi của provider
    const GraphProviderStats& stats() const noexcept { return stats_; }

private:
    const Graph& g_;                               // Tham chiếu đồ thị đi bộ OSM
    const Snapper& snapper_;                       // Tham chiếu bộ gắn tọa độ vào nút
    int metersPerHour_;                            // Vận tốc đi bộ (mét/giờ)
    std::map<std::string, Coordinates> points_;    // Bảng ID -> tọa độ gốc
    std::map<std::string, SnapResult> snaps_;      // Bảng ID -> kết quả gắn nút
    std::map<VertexId, ShortestPaths> trees_;      // Cây đường ngắn nhất theo từng nút nguồn
    bool prepared_ = false;                        // Cờ đánh dấu đã gọi prepare thành công
    GraphProviderStats stats_;                     // Thống kê quá trình chuẩn bị
};

}  // namespace sr
