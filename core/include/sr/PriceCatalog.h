// SmartRoute V2.3 - PriceCatalog.h
// Owner: N2. Bang gia rieng theo Place ID, luu bang HashMap<std::string, PriceEntry>.
#pragma once
#include <optional>
#include <string>
#include "sr/HashMap.h"
#include "sr/Place.h"

namespace sr {

struct PriceEntry {
    std::string service;  // dich vu da kiem tra, vd "Ve vao cong nguoi lon"
    PriceInfo price;      // da validate; checkedOn bat buoc "YYYY-MM-DD"
};

// So ngay tu 1970-01-01 cua "YYYY-MM-DD". Sai dinh dang/ngay -> InvalidInput.
int daysFromIso(const std::string& ymd);

class PriceCatalog {
public:
    static constexpr int kMaxAgeDays = 90;
    // prices.csv: header "place_id,service,min,expected,max,source,checked_on" (UTF-8).
    // Loi -> DataError "<tep>:<dong>: <ly do>". Trung place_id -> dong sau ghi de dong truoc.
    static PriceCatalog loadCsv(const std::string& path);

    void put(const std::string& placeId, PriceEntry e);       // validate, ghi de
    const PriceEntry* find(const std::string& placeId) const noexcept;
    std::size_t size() const noexcept;
    double loadFactor() const noexcept;

    // Quy tac chon gia CHOT (tai lieu 03 muc 09):
    //  1. Co entry va 0 <= tuoi (today - checkedOn) <= 90 (ngay tuong lai bo qua entry) ngay -> gia trong bang (thuong la VERIFIED).
    //  2. Co entry nhung qua han: neu fromInput co gia -> fromInput. Neu khong: expected == 0
    //     -> nullopt (UNKNOWN, khong duoc coi la mien phi); nguoc lai giu so tien, ha source xuong
    //     CategoryEstimate.
    //  3. Khong co entry -> fromInput (gia Google/nguoi dung tu JSON), co the nullopt.
    std::optional<PriceInfo> resolve(const std::string& placeId, const std::optional<PriceInfo>& fromInput,
                                     const std::string& todayYmd) const;

private:
    HashMap<std::string, PriceEntry> map_;
};

}  // namespace sr
