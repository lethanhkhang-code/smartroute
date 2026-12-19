// N6. Khoang cach tren mat cau, don vi met.
#include "sr/Geo.h"
#include <cmath>

namespace sr {
double haversineMeters(const Coordinates& a, const Coordinates& b) noexcept {
    constexpr double rad = 3.14159265358979323846 / 180.0;
    const double x = std::sin((b.lat() - a.lat()) * rad / 2);
    const double y = std::sin((b.lng() - a.lng()) * rad / 2);
    double h = x*x + std::cos(a.lat()*rad) * std::cos(b.lat()*rad) * y*y;
    // Sai so lam tron tai hai diem doi cuc co the lam h vuot 1.
    if (h > 1) h = 1;
    if (h < 0) h = 0;
    return 2 * kEarthRadiusMeters * std::asin(std::sqrt(h));
}
} // namespace sr
