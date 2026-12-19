// SmartRoute V2.3 - Filter.cpp (Owner: N6)
#include "sr/Filter.h"
#include "sr/Geo.h"

namespace sr {

const char* toString(FilterReason r) noexcept {
    switch (r) {
        case FilterReason::TooFar: return "TOO_FAR";
        case FilterReason::RatingTooLow: return "RATING_TOO_LOW";
        case FilterReason::RatingMissing: return "RATING_MISSING";
        case FilterReason::Irrelevant: return "IRRELEVANT";
    }
    return "IRRELEVANT";
}

FilterResult filterCandidates(const Request& request, const std::vector<const Place*>& places) {
    const auto& f = request.fields();
    TagMask tags = f.required | f.preferred;
    for (const auto& meal : f.meals) tags |= tagBit(meal.tag);

    FilterResult out;
    for (const Place* p : places) {
        if (!p) continue;
        if (haversineMeters(f.start, p->pos()) > f.maxDistanceKm * 1000)
            out.rejected.emplace_back(p->id(), FilterReason::TooFar);
        else if (f.minRating && !p->rating())
            out.rejected.emplace_back(p->id(), FilterReason::RatingMissing);
        else if (f.minRating && *p->rating() < *f.minRating)
            out.rejected.emplace_back(p->id(), FilterReason::RatingTooLow);
        else if (tags && !(tags & p->tags()))
            out.rejected.emplace_back(p->id(), FilterReason::Irrelevant);
        else
            out.kept.push_back(p);
    }
    return out;
}

}  // namespace sr
