// Dữ liệu giả lập (test double) cho kiểm thử N1/N5/N6; không dùng trong MC1, MC2.
#pragma once

#include "sr/manual/Types.h"

namespace sr::manual {

// Kho địa điểm và ma trận chặng giả lập gồm 3 điểm mẫu A, B, C
struct Sample final : IPlaces, ILegs {
    Place a{
        "A", "Food A", {10.772, 106.698}, tagBit(Tag::Food), 4.5, 40,
        PriceInfo{50000, 50000, 50000, Source::Verified, "2026-12-15"},
        Hours::Current, {{660, 735}}
    }; // Điểm mẫu A: ẩm thực, giá xác thực 50.000
    Place b{
        "B", "Photo B", {10.781, 106.701}, tagBit(Tag::Checkin), 4.3, 20,
        PriceInfo{0, 0, 0, Source::Verified, "2026-12-15"},
        Hours::Current, {{480, 1080}}
    }; // Điểm mẫu B: check-in miễn phí
    Place c{
        "C", "Food C", {10.785, 106.720}, tagBit(Tag::Food), 4.0, 40,
        PriceInfo{60000, 60000, 60000, Source::UserEstimate, ""},
        Hours::Current, {{600, 840}}
    }; // Điểm mẫu C: ẩm thực, giá ước lượng 60.000

    // Tìm địa điểm mẫu theo mã ID
    const Place* find(const std::string& id) const override {
        // Đối chiếu mã A, B, C; không khớp trả nullptr
        if (id == "A") {
            return &a;
        }
        if (id == "B") {
            return &b;
        }
        if (id == "C") {
            return &c;
        }
        return nullptr;
    }

    // Lọc danh sách con trỏ địa điểm mẫu nằm trong khung tọa độ box
    PlaceRefs range(Bounds box) const override {
        // Kiểm tra tính hợp lệ của khung tọa độ
        box.validate();

        // Duyệt tập mẫu và gom các điểm thuộc khung
        PlaceRefs out;
        for (auto p : {&a, &b, &c}) {
            if (box.contains(p->pos())) {
                out.push_back(p);
            }
        }
        return out;
    }

    // Tra cứu thời gian di chuyển giả lập giữa điểm đi f và điểm đến t
    Travel get(const std::string& f, const std::string& t) const override {
        // Trả thời gian di chuyển cố định cho các cặp chặng mẫu
        if (f == "START" && t == "A") {
            return Travel::available(18);
        }
        if (f == "START" && t == "B") {
            return Travel::available(12);
        }
        if (f == "A" && t == "B") {
            return Travel::available(10);
        }
        if (f == "B" && t == "A") {
            return Travel::available(25);
        }
        if (f == "B" && t == "C") {
            return Travel::available(8);
        }

        // Cặp chưa khai báo trả trạng thái thiếu dữ liệu
        return Travel::missing();
    }
};

// Khởi tạo bản nháp lịch trình mẫu gồm 2 điểm dừng A -> B
inline Draft sampleDraft() {
    // Điền thông tin chuyến đi mặc định
    Draft d;
    d.trip = {
        "Demo", "2026-12-20", "Campus", "WALK",
        {10.77, 106.69}, 640, 820, 15, 2, 250000
    };

    // Khai báo 2 điểm dừng ban đầu A và B
    d.stops[0] = {"A", 40, std::nullopt, ""};
    d.stops[1] = {"B", 20, std::nullopt, ""};
    d.count = 2;
    return d;
}

} // namespace sr::manual
