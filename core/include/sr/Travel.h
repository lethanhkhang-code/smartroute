// Hợp đồng nguồn thời gian di chuyển giữa các điểm và bản cài tra cứu dạng ma trận.
#pragma once

#include <map>

#include "sr/Leg.h"

namespace sr {

// Hình học một chặng đường để giao diện Web vẽ (rỗng nếu dùng chế độ matrix).
struct LegGeometry {
    std::vector<Coordinates> points;  // Chuỗi tọa độ theo chiều di chuyển (gồm hai đầu)
    std::vector<EdgeId> edges;        // Danh sách mã cạnh tương ứng (chỉ dùng chế độ graph)
};

// Giao diện nguồn thời gian di chuyển; mỗi lần chạy chỉ chọn một thể hiện tại main.
class ITravelTimeProvider {
public:
    // Hàm hủy ảo cho lớp giao diện.
    virtual ~ITravelTimeProvider() = default;

    // Tra thời gian từ from ("START" hoặc Place ID) đến to (Place ID); cùng ID hoặc chưa có -> Missing.
    virtual Travel get(const std::string& from, const std::string& to) const = 0;

    // Lấy hình học đường đi của chặng (mặc định trả rỗng).
    virtual LegGeometry geometry(const std::string& from, const std::string& to) const {
        (void)from;
        (void)to;
        return {};
    }

    // Trả tên nguồn thời gian cho trường JSON "provider" ("matrix" | "graph" | "fake").
    virtual std::string name() const = 0;
};

// Bảng tra cứu thời gian từ JSON travel_minutes (dùng chung cho chế độ matrix và fake).
class MatrixProvider final : public ITravelTimeProvider {
public:
    // Khởi tạo bảng tra cứu với tên nguồn hiển thị.
    explicit MatrixProvider(std::string name = "matrix") : name_(std::move(name)) {}

    // Ghi hoặc cập nhật một chặng; from/to rỗng hoặc from == to -> InvalidInput.
    void put(const std::string& from, const std::string& to, Travel t);

    // Tra cứu thời gian chặng (from, to); không tồn tại -> Travel::missing().
    Travel get(const std::string& from, const std::string& to) const override;

    // Trả tên nguồn thời gian hiện tại.
    std::string name() const override { return name_; }

private:
    std::string name_;                                           // Tên nguồn ("matrix" | "fake")
    std::map<std::pair<std::string, std::string>, Travel> data_; // Bảng ánh xạ cặp điểm -> thông tin di chuyển
};

}  // namespace sr
