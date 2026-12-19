// SmartRoute V2.3 - Filter.h
// Owner: N6. Chi loc THUOC TINH CO DINH cua tung diem. Gio, gia, ngan sach, bua: do Route::evaluate xet.
#pragma once
#include <string>
#include <vector>
#include "sr/Place.h"
#include "sr/Request.h"

namespace sr {

enum class FilterReason { TooFar, RatingTooLow, RatingMissing, Irrelevant };
const char* toString(FilterReason r) noexcept;  // "TOO_FAR","RATING_TOO_LOW","RATING_MISSING","IRRELEVANT"

struct FilterResult {
    std::vector<const Place*> kept;                                // giu THU TU dau vao
    std::vector<std::pair<std::string, FilterReason>> rejected;    // (id, ly do dau tien)
};

// Thu tu xet moi diem (dung ngay o ly do dau tien):
// 1. TooFar:       haversineMeters(start, pos) > maxDistanceKm * 1000
// 2. RatingMissing: co minRating ma diem thieu rating
// 3. RatingTooLow: rating < minRating
// 4. Irrelevant:   (required | preferred | tag cua cac bua) != 0 va diem khong co tag nao trong do.
//    Neu ca ba deu rong -> moi diem deu lien quan.
// Khong nem ngoai le. Con tro trong ket qua muon tu dau vao.
FilterResult filterCandidates(const Request& r, const std::vector<const Place*>& places);

}  // namespace sr
