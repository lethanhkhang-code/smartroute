// [Owner: N1] Leg.h — Hợp đồng chung N1-N2-N3 cho kết quả tra cứu một chặng di chuyển có hướng
#pragma once

#include <string>
#include <utility>
#include <vector>

#include "sr/Common.h"
#include "sr/Coordinates.h"

namespace sr {

// --- Trạng thái chặng di chuyển ---
// Trạng thái tra cứu thời gian di chuyển của một chặng có hướng
enum class Status {
    Available,  // Có thời gian hợp lệ (JSON: "OK")
    NoRoute,    // Không tìm thấy đường đi (JSON: "NO_ROUTE")
    Missing,    // Chưa có dữ liệu chặng (JSON: "MISSING")
    SnapFailed  // Gắn tọa độ lên đồ thị thất bại (JSON: "SNAP_FAILED")
};

// Phân tích chuỗi trạng thái JSON ("OK", "NO_ROUTE", "MISSING", "SNAP_FAILED"); sai ném InvalidInput
Status parseTravelStatus(const std::string& s);

// Chuyển Status sang chuỗi trạng thái JSON tương ứng
const char* toString(Status s) noexcept;

// --- Kết quả tra cứu chặng ---
// Chỉ trạng thái Available mới có số phút hợp lệ; gọi minutes() khi khác Available ném std::logic_error
class Travel {
public:
    // Tạo chặng hợp lệ với số phút m; m < 0 ném InvalidInput
    static Travel available(Minute m);

    // Tạo chặng không có đường đi
    static Travel noRoute() noexcept { return Travel(Status::NoRoute, 0); }

    // Tạo chặng thiếu dữ liệu
    static Travel missing() noexcept { return Travel(Status::Missing, 0); }

    // Tạo chặng lỗi gắn tọa độ
    static Travel snapFailed() noexcept { return Travel(Status::SnapFailed, 0); }

    // Lấy trạng thái chặng
    Status status() const noexcept { return status_; }

    // Kiểm tra chặng có sẵn thời gian di chuyển
    bool ok() const noexcept { return status_ == Status::Available; }

    // Lấy thời gian di chuyển (phút); ném std::logic_error nếu !ok()
    Minute minutes() const;

private:
    // Khởi tạo nội bộ với cặp trạng thái và số phút
    Travel(Status s, Minute m) noexcept : status_(s), minutes_(m) {}

    Status status_;   // Trạng thái tra cứu chặng
    Minute minutes_;  // Thời gian di chuyển (phút, chỉ có nghĩa khi Available)
};

}  // namespace sr
