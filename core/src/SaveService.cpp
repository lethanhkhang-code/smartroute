// SmartRoute V2.3 - SaveService.cpp (Owner: N5) - DA CAI DAT (N5 review)
#include "sr/SaveService.h"
#include <ctime>
#include "N5Payload.h"

namespace sr {

namespace {
std::string utcNow() {
    std::time_t t = std::time(nullptr);
    std::tm tm{};
#ifdef _WIN32
    if (gmtime_s(&tm, &t) != 0) throw DataError("UTC conversion");
#else
    if (!gmtime_r(&t, &tm)) throw DataError("UTC conversion");
#endif
    char buf[32];
    if (!std::strftime(buf, sizeof buf, "%Y-%m-%dT%H:%M:%SZ", &tm)) throw DataError("UTC format");
    return buf;
}
}  // namespace

SaveStatus SaveService::save(const std::string& routeId, const std::string& canonicalPayload) {
    if (!isValidRouteId(routeId)) throw InvalidInput("route_id: need 64 lowercase hex");
    if (!history::validPayload(canonicalPayload)) throw InvalidInput("invalid payload_canonical");
    try {
        return repo_.save(SavedRoute{routeId, utcNow(), canonicalPayload});
    } catch (const DataError&) {
        return SaveStatus::SaveFailed;
    }
}

}  // namespace sr

