// N6. Chi doc thu tu co san.
#pragma once
#include "sr/manual/BoundedHeap.h"
#include "sr/manual/Types.h"
namespace sr::manual {
// Khong giu trang thai. Moi diem co mot dong, dung thu tu nhap.
class ScheduleValidator {
public:
    Report check(const Draft& draft, const IPlaces& places, const ILegs& legs) const;
};
enum class Order { RatingDesc, PriceAsc, TravelAsc };
struct Option { std::string id; Report preview; };
// Chi xem truoc tren ban sao, khong giu con tro sau truy van.
class ReplacementFinder {
public:
    // filter.tag bat buoc (thieu -> InvalidInput). Ham tu dat excludeSelected=true,
    // goi selectPlaces(...) lay dung 1 trang, roi preview va sap trong trang theo order.
    std::vector<Option> list(const Draft& draft, std::size_t index,
        const PlaceFilter& filter, Order order,
        const IPlaces& places, const ILegs& legs) const;
    // TOP: bat buoc tag, tu loai ID da chon. order la thu tu hien thi trong top.
    std::vector<Option> listTop(const Draft& draft, std::size_t index,
        const TopQuery& query, Order order, const IPlaces& places, const ILegs& legs) const;
};
}
