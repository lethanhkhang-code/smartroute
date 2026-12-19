// [Owner: N4] Coordinates.h — Tọa độ địa lý WGS84 dùng chung (Place, Geo, Graph/Snapper, Travel)
#pragma once

namespace sr {

// Tọa độ địa lý bất biến luôn hợp lệ sau khi khởi tạo
class Coordinates {
public:
    // Khởi tạo tọa độ (biên hợp lệ như lat = 90 được phép); sai miền hoặc NaN/Inf ném InvalidInput
    Coordinates(double lat, double lng);

    // Lấy vĩ độ (độ)
    double lat() const noexcept { return lat_; }

    // Lấy kinh độ (độ)
    double lng() const noexcept { return lng_; }

    // So sánh bằng chính xác theo giá trị (không dung sai)
    bool operator==(const Coordinates& o) const noexcept { return lat_ == o.lat_ && lng_ == o.lng_; }

    // So sánh khác chính xác theo giá trị
    bool operator!=(const Coordinates& o) const noexcept { return !(*this == o); }

    // Kiểm tra khoảng cách Haversine <= toleranceMeters (gọi sr::haversineMeters)
    bool isNear(const Coordinates& o, double toleranceMeters) const;

private:
    double lat_;  // Vĩ độ trong đoạn [-90, 90]
    double lng_;  // Kinh độ trong đoạn [-180, 180]
};

}  // namespace sr
