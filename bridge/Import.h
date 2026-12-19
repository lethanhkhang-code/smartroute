// [Owner: N1] Import.h — Cầu nối nhập Route (H2) sang manual::Draft (H1); chỉ biên dịch khi bật SR_H2
// Gọi sau khi đã xác nhận bản xem trước (preview) hợp lệ.
#pragma once

#include "sr/Route.h"
#include "sr/manual/Types.h"

namespace sr::bridge {

// Chuyển đổi Route (H2) sang bản nháp manual::Draft (H1); không khớp hoặc quá hạn ném InvalidInput
inline manual::Draft importRoute(const Route& route, manual::Trip trip) {
    // Kiểm tra hợp lệ thông tin chuyến đi đích
    trip.validate();
    // Chặn lộ trình vượt hạn kết thúc hoặc vắt qua nửa đêm
    if (route.minutes() > trip.deadline - trip.departure) {
        throw InvalidInput("import exceeds deadline or crosses midnight");
    }
    // Kiểm tra số điểm dừng, giờ khởi hành và số người khớp nhau
    if (!route.size() || route.size() > manual::kCapacity ||
        route.departure() != trip.departure || route.people() != trip.people) {
        throw InvalidInput("import mismatch");
    }
    // Sao chép thông tin chuyến đi và từng điểm dừng sang bản nháp
    manual::Draft out;
    out.trip = std::move(trip);
    for (const auto& s : route.stops()) {
        out.stops[out.count++] = {s.place.id(), s.place.visit(), std::nullopt, s.meal};
    }
    // Xác thực cấu trúc bản nháp kết quả
    out.validateShape();
    return out;
}

}  // namespace sr::bridge
