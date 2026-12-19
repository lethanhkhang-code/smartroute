// test_import.cpp — Kiểm thử cầu nối importRoute giữa H2 (Route) và H1 (manual::Draft)
#include "Import.h"

#include <sstream>

#include "sr/JsonIO.h"

using namespace sr;

// Chạy bộ ca kiểm thử cầu nối importRoute và xuất lịch sử rỗng
int main() {
    // --- Kiểm thử xuất kết quả lịch sử rỗng ---
    std::ostringstream output;
    writeHistoryResult(output, {});
    if (output.str() != "{\"status\":\"OK\",\"items\":[]}\n") {
        return 6;
    }

    // --- Dựng yêu cầu và lộ trình H2 hợp lệ ---
    RequestFields f;
    f.departure = 640;
    f.timeMinutes = 180;
    f.partySize = 2;
    f.budget = 250000;
    f.maxDistanceKm = 3;
    f.startLabel = "START";
    f.departureAt = "2026-12-20T10:40:00+07:00";

    Route route{Request(f)};
    Place a{
        "A",
        "Lunch",
        {10, 106},
        tagBit(Tag::Food),
        4.5,
        40,
        PriceInfo{50000, 50000, 50000, Source::Verified, "2026-12-15"},
        Hours::Current,
        {{660, 735}}
    };
    MealRequirement lunch{"LUNCH", Tag::Food, {660, 840}};

    // Thử thêm điểm dừng kèm yêu cầu bữa trưa
    if (!route.tryAddStop(a, 18, &lunch)) {
        return 1;
    }

    // --- Kiểm thử import thành công và độc lập dữ liệu ---
    manual::Trip t;
    t.title = "Import";
    t.date = "2026-12-20";
    t.startLabel = f.startLabel;
    t.start = f.start;
    t.transport = "WALK";
    t.people = 2;
    t.departure = 640;
    t.deadline = 820;
    t.budget = 250000;

    // Nhập lộ trình sang bản nháp H1 và đối chiếu các trường
    auto d = bridge::importRoute(route, t);
    if (d.count != 1 || d.stops[0].meal != "LUNCH" || d.stops[0].id != "A" || d.stops[0].visit != 40) {
        return 2;
    }

    // Sửa bản nháp không được làm thay đổi Route gốc
    d.stops[0].id = "X";
    if (route.lastId() != "A") {
        return 3;
    }

    // --- Kiểm thử từ chối lộ trình vượt hạn / qua nửa đêm ---
    Route late(180, 250000, 4, 1430, BudgetMode::Flexible, 15, 2);
    Place p{
        "X",
        "Late",
        {10, 106},
        tagBit(Tag::Food),
        4.0,
        20,
        a.price(),
        Hours::Current,
        {{1400, 1500}}
    };
    if (!late.tryAddStop(p, 0)) {
        return 4;
    }

    // Đặt khung giờ đích hẹp hơn thời lượng lộ trình
    t.departure = 1430;
    t.deadline = 1440;
    try {
        (void)bridge::importRoute(late, t);
    } catch (const InvalidInput&) {
        // Bắt đúng ngoại lệ vượt hạn -> đạt
        return 0;
    }
    return 5;
}
