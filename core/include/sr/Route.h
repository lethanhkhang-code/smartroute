// SmartRoute V2.3 - Route.h
// Owner: N5 (evaluate cung N6). Route giu bat bien P1-P5: moi thoi diem tong phut, tien, ID deu hop le.
#pragma once
#include <string>
#include <vector>
#include "sr/Common.h"
#include "sr/Place.h"
#include "sr/Request.h"

namespace sr {

// Ly do NOI BO cua mot luot thu. Khong xuat truc tiep ra JSON (Planner tong hop thanh FallbackCode).
enum class Reason {
    Ok = 0,
    NotApplicable,     // gan bua cho noi khong co tag cua bua (khong bao cho nguoi dung)
    MealWindowMissed,  // co ca mo nhung khong nam trong khung bua
    Full,              // da du maxStops
    Duplicate,         // trung Place ID hoac bua da gan
    InvalidTravel,     // phut di < 0
    TimeTooShort,      // vuot quy thoi gian
    HoursUnknown,
    Closed,            // khong co ca du dai tu luc den
    WaitTooLong,       // co ca du dai nhung phai cho > maxWait
    PriceUnknown,
    PriceUnverified,   // STRICT ma gia khong VERIFIED
    OverBudget,
    Overflow
};
const char* toString(Reason r) noexcept;  // ten enum, vd "WaitTooLong" (chi de log)

struct Decision {
    Reason reason = Reason::Ok;
    Minute arrival = 0, wait = 0, start = 0, finish = 0;
    Money charge = 0;  // tien CA NHOM dem so voi ngan sach (STRICT: high*n, FLEXIBLE: expected*n)
};

struct RouteStop {
    Place place;       // BAN SAO tai thoi diem lap lich (MC2)
    Minute travel = 0; // phut di tu diem truoc
    Decision timing;
    std::string meal;  // "" neu la luot ghe thuong
};

class Route {
public:
    // Tu Request: limit=timeMinutes, budget, maxStops, departure, mode, maxWait, partySize.
    explicit Route(const Request& r);
    // Chi dung trong chan doan CLOSED. Gio UNKNOWN van bi tu choi.
    static Route diagnoseOpeningHours(const Request& r);
    // Constructor tho cho test. Nem InvalidInput neu people<1, limit<=0, budget<0, maxStops<=0,
    // departure ngoai [0,1439], maxWait<0, limit+departure tran int.
    Route(Minute limit, Money budget, int maxStops, Minute departure,
          BudgetMode mode = BudgetMode::Flexible, Minute maxWait = kDefaultMaxWait, int people = 1);

    // KHONG thay doi trang thai. Thu tu kiem tra co dinh (de ly do on dinh):
    // meal(NotApplicable, Duplicate) -> Full -> Duplicate -> InvalidTravel -> TimeTooShort (di+ghe)
    // -> HoursUnknown -> PriceUnknown -> PriceUnverified -> OverBudget -> Overflow
    // -> duyet tung ca: ca dau tien du dai: wait>maxWait ? WaitTooLong : (finish>tripEnd ? TimeTooShort : Ok)
    // -> het ca: MealWindowMissed (neu co bua va co ca mo khi bo khung bua) hoac Closed.
    // meal == nullptr: luot ghe thuong. meal != nullptr: giao ca mo voi meal->window.
    Decision evaluate(const Place& p, Minute travel, const MealRequirement* meal = nullptr) const;
    bool canAdd(const Place& p, Minute travel, const MealRequirement* meal = nullptr) const;
    // Chi ghi khi evaluate == Ok. Tra false va KHONG doi trang thai khi bi tu choi (T02-T04).
    bool tryAddStop(const Place& p, Minute travel, const MealRequirement* meal = nullptr);
    // Hoan tac luot cuoi (dung trong quay lui). Rong -> std::logic_error.
    void undoLast();

    // Du nhom bat buoc (tag) va du moi bua (moi bua mot luot rieng).
    bool covers(TagMask required, const std::vector<MealRequirement>& meals = {}) const;

    Money cost() const noexcept { return expected_; }        // tong expected ca nhom
    Money minCost() const noexcept { return low_; }          // tong min ca nhom
    Money maxCost() const noexcept { return high_; }         // tong max ca nhom
    Money budgetUsed() const noexcept { return used_; }      // so dem so voi ngan sach
    Money potentialExcess() const noexcept { return high_ > budget_ ? high_ - budget_ : 0; }
    bool hasEstimate() const noexcept;                       // co gia khong VERIFIED
    bool hasRegularHours() const noexcept;                   // co diem dung gio thuong
    Minute minutes() const noexcept { return total_; }       // tu departure den finish diem cuoi
    std::size_t size() const noexcept { return stops_.size(); }
    const std::vector<RouteStop>& stops() const noexcept { return stops_; }
    // "START" neu rong, nguoc lai ID diem cuoi. Planner dung lam "from".
    const std::string& lastId() const noexcept;
    Minute departure() const noexcept { return departure_; }
    int people() const noexcept { return people_; }
    BudgetMode mode() const noexcept { return mode_; }

private:
    bool ignoreOpeningHours_ = false;
    Minute limit_;
    int maxStops_;
    Minute departure_, maxWait_;
    int people_;
    Money budget_;
    BudgetMode mode_;
    Minute total_ = 0;
    Money low_ = 0, expected_ = 0, high_ = 0, used_ = 0;
    std::vector<RouteStop> stops_;
};

}  // namespace sr
