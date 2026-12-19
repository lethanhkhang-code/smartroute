// SmartRoute V2.3 - Coordinates.cpp (Owner: N4) - DA CAI DAT (N4 review)
#include "sr/Coordinates.h"
#include <cmath>
#include "sr/Common.h"
#include "sr/Geo.h"

namespace sr {

Coordinates::Coordinates(double lat, double lng) : lat_(lat), lng_(lng) {
    if (!std::isfinite(lat) || !std::isfinite(lng) || lat < -90.0 || lat > 90.0 || lng < -180.0 || lng > 180.0)
        throw InvalidInput("invalid coordinates");
}

bool Coordinates::isNear(const Coordinates& o, double toleranceMeters) const {
    if (!std::isfinite(toleranceMeters) || toleranceMeters < 0) throw InvalidInput("tolerance");
    if (*this == o) return true;
    const double distance = haversineMeters(*this, o);
    if (!std::isfinite(distance)) throw DataError("Geo distance unavailable");
    return distance <= toleranceMeters;
}

}  // namespace sr
