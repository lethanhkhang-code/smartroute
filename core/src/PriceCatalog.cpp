#include "sr/PriceCatalog.h"
#include "sr/N2Csv.h"
#include <utility>

namespace sr {
namespace {
int daysBeforeYear(int year) {
    // Dem so nam nhuan trong cac nam da ket thuc.
    const int past = year - 1;
    return past * 365 + past / 4 - past / 100 + past / 400;
}

void validatePrice(const PriceInfo& price) {
    price.validate();
    if (price.source < Source::Verified || price.source > Source::UserEstimate)
        throw InvalidInput("invalid price source");
    if (!price.checkedOn.empty()) daysFromIso(price.checkedOn);
}
}

int daysFromIso(const std::string& ymd) {
    if (ymd.size() != 10 || ymd[4] != '-' || ymd[7] != '-')
        throw InvalidInput("expected YYYY-MM-DD");
    for (std::size_t i = 0; i < ymd.size(); ++i) {
        if (i == 4 || i == 7) continue;
        if (ymd[i] < '0' || ymd[i] > '9') throw InvalidInput("invalid date");
    }
    const int year = std::stoi(ymd.substr(0, 4));
    const int month = std::stoi(ymd.substr(5, 2));
    const int day = std::stoi(ymd.substr(8, 2));
    int days[] = {0,31,28,31,30,31,30,31,31,30,31,30,31};
    if (year % 400 == 0 || (year % 4 == 0 && year % 100 != 0)) days[2] = 29;
    if (year == 0 || month < 1 || month > 12 || day < 1 || day > days[month])
        throw InvalidInput("invalid calendar date");
    int total = daysBeforeYear(year) - daysBeforeYear(1970);
    for (int i = 1; i < month; ++i) total += days[i];
    return total + day - 1;
}

PriceCatalog PriceCatalog::loadCsv(const std::string& path) {
    csv::Reader input(path, "place_id,service,min,expected,max,source,checked_on");
    PriceCatalog catalog;
    std::vector<std::string> row;
    while (input.next(row, 7)) {
        try {
            PriceInfo price{csv::integer(row[2]), csv::integer(row[3]), csv::integer(row[4]),
                            parseSource(row[5]), row[6]};
            catalog.put(row[0], {row[1], price});
        } catch (const InvalidInput& error) {
            input.fail(error.what());
        }
    }
    return catalog;
}

void PriceCatalog::put(const std::string& placeId, PriceEntry entry) {
    const char* spaces = " \t\r\n\f\v";
    if (placeId.empty() || placeId == kStartId || placeId.find_first_not_of(spaces) != 0 ||
        placeId.find_last_not_of(spaces) != placeId.size() - 1)
        throw InvalidInput("invalid place id");
    if (entry.service.find_first_not_of(spaces) == std::string::npos)
        throw InvalidInput("empty service");
    if (entry.price.checkedOn.empty()) throw InvalidInput("missing checked_on");
    validatePrice(entry.price);
    // Ban moi da duoc tao day du. Chuyen chuoi de tranh loi copy giua chung.
    if (!map_.insert(placeId, entry)) {
        *map_.find(placeId) = std::move(entry);
    }
}

const PriceEntry* PriceCatalog::find(const std::string& id) const noexcept { return map_.find(id); }
std::size_t PriceCatalog::size() const noexcept { return map_.size(); }
double PriceCatalog::loadFactor() const noexcept { return map_.loadFactor(); }

std::optional<PriceInfo> PriceCatalog::resolve(const std::string& placeId,
        const std::optional<PriceInfo>& fromInput, const std::string& todayYmd) const {
    const int today = daysFromIso(todayYmd);
    if (fromInput) validatePrice(*fromInput);
    const PriceEntry* entry = find(placeId);
    if (!entry) return fromInput;

    const int age = today - daysFromIso(entry->price.checkedOn);
    if (age < 0) return fromInput;
    if (age <= kMaxAgeDays) return entry->price;
    if (fromInput) return fromInput;

    // Gia mien phi het han khong con la bang chung ve gia 0 dong.
    if (entry->price.expected == 0) return std::nullopt;
    PriceInfo estimate = entry->price;
    estimate.source = Source::CategoryEstimate;
    return estimate;
}
} // namespace sr
