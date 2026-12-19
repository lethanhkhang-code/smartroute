// SmartRoute V2.3 - Geo.h
// Owner: N6 (nguoi duy nhat sua). N2 (Snapper), N4 (Coordinates::isNear), N6 (Filter) goi.
#pragma once
#include "sr/Coordinates.h"

namespace sr {

constexpr double kEarthRadiusMeters = 6371008.8;  // ban kinh trung binh IUGG

// Khoang cach duong tron lon (met), cong thuc Haversine. Doi xung, >= 0, a==b -> 0.
// Khong nem ngoai le (Coordinates luon hop le). Sai so cho phep trong test: 0.5 m.
double haversineMeters(const Coordinates& a, const Coordinates& b) noexcept;

}  // namespace sr
