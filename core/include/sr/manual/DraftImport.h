#pragma once
#include "sr/manual/Types.h"
namespace sr::manual {
struct DraftImport {
    std::string planId, sourceRouteId;
    Draft draft;
    std::vector<Place> places;
    std::vector<LegInput> legs;
};
void validateImport(const DraftImport& data, const IPlaces& local);
}
