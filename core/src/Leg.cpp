// [Owner: N1] Leg.cpp — Chuyển đổi trạng thái chặng và truy cập thời gian di chuyển Travel
#include "sr/Leg.h"

#include <stdexcept>

namespace sr {

// --- Chuyển đổi trạng thái chặng ---
// Phân tích chuỗi trạng thái JSON sang enum Status; chuỗi lạ ném InvalidInput
Status parseTravelStatus(const std::string& s) {
    // Đối chiếu từng chuỗi trạng thái chuẩn
    if (s == "OK") {
        return Status::Available;
    }
    if (s == "NO_ROUTE") {
        return Status::NoRoute;
    }
    if (s == "MISSING") {
        return Status::Missing;
    }
    if (s == "SNAP_FAILED") {
        return Status::SnapFailed;
    }
    // Báo lỗi chuỗi trạng thái không xác định
    throw InvalidInput("unknown travel status: " + s);
}

// Chuyển enum Status sang chuỗi trạng thái JSON
const char* toString(Status s) noexcept {
    // Ánh xạ từng trạng thái chặng
    switch (s) {
        case Status::Available:  return "OK";
        case Status::NoRoute:    return "NO_ROUTE";
        case Status::Missing:    return "MISSING";
        case Status::SnapFailed: return "SNAP_FAILED";
    }
    // Giá trị dự phòng an toàn
    return "MISSING";
}

// --- Lớp Travel ---
// Tạo đối tượng Travel hợp lệ với số phút không âm
Travel Travel::available(Minute m) {
    // Kiểm tra thời gian di chuyển không âm
    if (m < 0) {
        throw InvalidInput("travel minutes must be >= 0");
    }
    return Travel(Status::Available, m);
}

// Đọc thời gian di chuyển (phút); chỉ hợp lệ khi trạng thái là Available
Minute Travel::minutes() const {
    // Chặn đọc số phút trên chặng không khả dụng
    if (status_ != Status::Available) {
        throw std::logic_error("Travel::minutes() on non-Available leg");
    }
    return minutes_;
}

}  // namespace sr
