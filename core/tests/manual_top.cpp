// [N6] Kiểm thử riêng BoundedHeap và truy vấn topPlaces trước khi ghép N4.

#include "Fakes.h"

#include <iostream>

#include "sr/manual/SessionPlaces.h"
#include "sr/manual/Validation.h"

using namespace sr;
using namespace sr::manual;

// Macro khẳng định điều kiện kiểm thử, ném logic_error nếu sai
#define CHECK(x) do { if (!(x)) throw std::logic_error(#x); } while (false)

// Chạy kiểm thử theo chế độ "heap" (BoundedHeap) hoặc "top" (topPlaces)
int main(int argc, char** argv) {
    try {
        // Yêu cầu đúng 1 tham số chế độ kiểm thử
        if (argc != 2) {
            return 2;
        }

        // Đọc tên chế độ cần chạy
        const std::string mode(argv[1]);

        if (mode == "heap") {
            // --- Kiểm thử BoundedHeap: xếp hạng, hòa điểm theo ID và giá trị thiếu ---
            BoundedHeap h(2, TopOrder::RatingDesc);
            Sample s;
            Place z{"Z", "Unknown", s.a.pos(), s.a.tags(), {}, 10, {}, Hours::Unknown, {}};
            Place b{"B", "Tie B", s.a.pos(), s.a.tags(), 4.5, 10, {}, Hours::Unknown, {}};
            Place c{"C", "Tie C", s.a.pos(), s.a.tags(), 4.5, 10, {}, Hours::Unknown, {}};

            // Nạp điểm thiếu rating và 3 điểm đồng hạng 4.5; giữ lại A và B (ID nhỏ hơn)
            for (auto p : {&z, &b, &s.a, &c}) {
                h.offer({p});
            }
            CHECK(h.size() == 2 && h.popWorst().place == &b && h.popWorst().place == &s.a);

            // Kiểm tra chế độ PriceAsc: điểm thiếu giá xếp sau, giữ lại B rẻ nhất
            BoundedHeap cheap(1, TopOrder::PriceAsc);
            for (auto p : {&z, &s.b, &s.c}) {
                cheap.offer({p});
            }
            CHECK(cheap.popWorst().place == &s.b);
        } else if (mode == "top") {
            // --- Kiểm thử topPlaces: nhất quán SessionPlaces, cắt k, lọc thẻ và lỗi trang ---
            Sample s;
            TopQuery q;
            q.filter.box = {10.77, 106.69, 10.79, 106.73};

            // Kiểm tra đồng nhất thứ tự và con trỏ ghi đè giữa selectPlaces và topPlaces
            std::vector<Place> extra{s.c, s.a};
            SessionPlaces view(s, extra);
            CHECK((selectPlaces(view, q.filter, nullptr).items == PlaceRefs{&extra[1], &s.b, &extra[0]}));
            CHECK((topPlaces(view, q, nullptr).items == PlaceRefs{&extra[1], &s.b, &extra[0]}));

            // Kiểm tra Top-1 theo RatingDesc vẫn giữ tổng số ứng viên (total == 3)
            q.k = 1;
            auto result = topPlaces(s, q, nullptr);
            CHECK(result.total == 3 && result.items == PlaceRefs{&s.a});

            // Kiểm tra Top-1 theo PriceAsc chọn điểm miễn phí B
            q.rank = TopOrder::PriceAsc;
            CHECK(topPlaces(s, q, nullptr).items == PlaceRefs{&s.b});

            // Kiểm tra lọc theo thẻ Food kết hợp loại trừ điểm đã có trong bản nháp
            q.filter.tag = Tag::Food;
            q.filter.excludeSelected = true;
            auto draft = sampleDraft();
            CHECK(topPlaces(s, q, &draft).items == PlaceRefs{&s.c});

            // Kiểm tra từ chối yêu cầu page != 1 ở truy vấn topPlaces
            q.filter.page = 2;
            try {
                topPlaces(s, q, &draft);
                return 1;
            } catch (const InvalidInput&) {
            }
        } else {
            // Chế độ không hợp lệ trả mã lỗi 2
            return 2;
        }

        // Báo đạt kiểm thử cho chế độ hiện tại
        std::cout << "PASS " << mode << std::endl;
        return 0;
    } catch (const NotImplemented& e) {
        // Báo phần chưa cài (TODO) với mã thoát 3
        std::cerr << "TODO " << e.what() << std::endl;
        return 3;
    } catch (const std::exception& e) {
        // Báo lỗi kiểm thử thất bại với mã thoát 1
        std::cerr << "FAIL " << e.what() << std::endl;
        return 1;
    }
}
