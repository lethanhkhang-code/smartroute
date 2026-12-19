// Bộ kiểm thử hợp đồng giao diện và nghiệp vụ theo từng vai trò N1..N6.

#include "Fakes.h"

#include <iostream>
#include <limits>
#include <map>
#include <random>
#include <type_traits>

#include "sr/Sorting.h"
#include "sr/manual/Session.h"
#include "sr/manual/SessionPlaces.h"

using namespace sr;
using namespace sr::manual;

// Macro khẳng định điều kiện kiểm thử, ném logic_error nếu sai
#define CHECK(x) do { if (!(x)) throw std::logic_error(#x); } while (false)

// Chạy bộ test giao diện hoặc nghiệp vụ (--business) cho vai trò N1..N6
int main(int argc, char** argv) {
    // Thiếu tham số vai trò trả mã lỗi cú pháp 2
    if (argc < 2) {
        return 2;
    }

    // Đọc tên vai trò và cờ kích hoạt kiểm thử nghiệp vụ
    const std::string n = argv[1];
    bool business = argc > 2 && std::string(argv[2]) == "--business";

    // Chuẩn bị dữ liệu giả lập, bản nháp chuẩn và khung tọa độ thử
    Sample s;
    auto d = sampleDraft();
    d.validateShape();
    Bounds box{10.772, 106.698, 10.785, 106.710};

    try {
        if (n == "N1") {
            // --- Kiểm thử vai trò N1: Session, Draft, LoadedLegs, SessionPlaces ---
            if (business) {
                // Kiểm tra phản hồi lệnh health qua Session
                Session sess{"."};
                CHECK(sess.handle(R"({"op":"health"})").find("OK") != std::string::npos);
            }

            // Kiểm tra biên giờ kết thúc vượt 1440 và bằng giờ xuất phát
            auto bad = d;
            bad.trip.deadline = 1441;
            try {
                bad.validateShape();
                return 1;
            } catch (const InvalidInput&) {
            }
            bad.trip.deadline = bad.trip.departure;
            try {
                bad.validateShape();
                return 1;
            } catch (const InvalidInput&) {
            }

            // Kiểm tra kiểm định ngày năm không nhuận, năm nhuận và mã điểm rỗng
            bad = d;
            bad.trip.date = "2026-02-29";
            try {
                bad.validateShape();
                return 1;
            } catch (const InvalidInput&) {
            }
            bad.trip.date = "2028-02-29";
            bad.validateShape();
            bad.stops[0].id = "  ";
            try {
                bad.validateShape();
                return 1;
            } catch (const InvalidInput&) {
            }

            // Kiểm tra nạp chặng cơ bản và trạng thái thiếu dữ liệu
            LoadedLegs legs;
            legs.load({
                {"START", "A", Travel::available(0)},
                {"A", "B", Travel::noRoute()}
            });
            CHECK(legs.get("START", "A").minutes() == 0);
            CHECK(legs.get("B", "A").status() == Status::Missing);

            // Kiểm tra từ chối tự nối và mã chứa khoảng trắng, bảo toàn dữ liệu cũ
            try {
                legs.load({{"B", "B", Travel::available(2)}});
                return 1;
            } catch (const InvalidInput&) {
            }
            CHECK(legs.get("A", "B").status() == Status::NoRoute);
            try {
                legs.load({{" A", "B", Travel::available(1)}});
                return 1;
            } catch (const InvalidInput&) {
            }
            CHECK(legs.get("A", "B").status() == Status::NoRoute);

            // Kiểm tra ghi đè trùng cặp, upsert bổ sung và tính nguyên tử khi lỗi
            legs.load({
                {"B", "A", Travel::available(8)},
                {"B", "A", Travel::available(9)}
            });
            CHECK(legs.get("B", "A").minutes() == 9);
            legs.upsert({{"START", "B", Travel::available(12)}});
            CHECK(legs.get("B", "A").minutes() == 9 && legs.get("START", "B").minutes() == 12);
            try {
                legs.upsert({
                    {"B", "A", Travel::available(1)},
                    {"A", "A", Travel::available(1)}
                });
                return 1;
            } catch (const InvalidInput&) {
            }
            CHECK(legs.get("B", "A").minutes() == 9);

            // Kiểm tra xóa toàn bộ chặng đã nạp
            legs.clear();
            CHECK(legs.get("START", "A").status() == Status::Missing);

            // Kiểm tra giới hạn tối đa số điểm dừng và phân tích chuỗi trạng thái
            d.count = 21;
            try {
                d.validateShape();
                return 1;
            } catch (const InvalidInput&) {
            }
            CHECK(parseTravelStatus("MISSING") == Status::Missing);

            // Kiểm tra cấm khởi tạo SessionPlaces từ đối tượng tạm (rvalue)
            using Extras = std::vector<Place>;
            static_assert(!std::is_constructible_v<SessionPlaces, Sample&, Extras&&>);
            static_assert(!std::is_constructible_v<SessionPlaces, Sample&, const Extras&&>);
            static_assert(!std::is_constructible_v<SessionPlaces, Sample&&, Extras&>);

            // Kiểm tra tra cứu nền và lớp phủ địa điểm bổ sung trong SessionPlaces
            const std::vector<Place> none;
            SessionPlaces v(s, none);
            CHECK(v.find("A") == &s.a && !v.retired("A"));
            CHECK(v.find("missing") == nullptr);
            const std::vector<Place> imported{s.a};
            SessionPlaces view(s, imported);
            CHECK(view.find("A") == &imported.front() && view.find("B") == &s.b);
        } else if (n == "N2") {
            // --- Kiểm thử vai trò N2: HashMap và mergeSort ---
            // Kiểm tra biên khởi tạo HashMap và con trỏ rỗng của mergeSort
            HashMap<std::string, int, ConstantHash<std::string>> h(2);
            try {
                HashMap<std::string, int> invalid(1, std::numeric_limits<double>::infinity());
                return 1;
            } catch (const InvalidInput&) {
            }
            auto less = [](int a, int b) { return a < b; };
            mergeSort(static_cast<int*>(nullptr), 0, less);
            try {
                mergeSort(static_cast<int*>(nullptr), 1, less);
                return 1;
            } catch (const InvalidInput&) {
            }
            CHECK(h.size() == 0 && h.bucketCount() == 2);

            // Kiểm tra va chạm băm cực đại, xóa khóa và hệ số tải
            HashMap<std::string, int, ConstantHash<std::string>> probe(2);
            for (int j = 0; j < 100; ++j) {
                CHECK(probe.insert(std::to_string(j), j));
            }
            CHECK(probe.erase("44") && !probe.contains("44") && probe.maxBucketLength() == 99);
            CHECK(*probe.find("99") == 99 && probe.loadFactor() <= 0.75);

            // Kiểm tra sao chép sâu, gán sao chép và cô lập bộ nhớ
            auto copy = probe;
            copy.insertOrAssign("99", -1);
            CHECK(*probe.find("99") == 99);
            h = copy;
            copy.clear();
            CHECK(h.size() == 99 && *h.find("99") == -1);

            // Kiểm tra khởi tạo di chuyển, gán di chuyển và tái sử dụng sau move
            auto moved = std::move(h);
            CHECK(h.size() == 0 && h.insert("reuse", 7));
            h = std::move(moved);
            CHECK(!h.contains("reuse") && moved.insert("again", 8));

            // Kiểm tra rehash bảo toàn tải và duyệt đủ phần tử qua forEach
            h.rehash(1);
            CHECK(h.loadFactor() <= 0.75 && h.maxBucketLength() == 99);
            std::size_t seen = 0;
            h.forEach([&](const auto& key, int value) {
                CHECK(*h.find(key) == value);
                ++seen;
            });
            CHECK(seen == 99);
            h.clear();

            // Kiểm thử ngẫu nhiên 60.000 thao tác đối chiếu oracle (chỉ dùng trong test)
            std::mt19937 rng(2502);
            HashMap<std::string, int> actual(2);
            std::map<std::string, int> oracle;
            for (int i = 0; i < 60000; ++i) {
                auto key = std::to_string(rng() % 4096);
                switch (rng() % 4) {
                    case 0:
                        CHECK(actual.insert(key, i) == oracle.emplace(key, i).second);
                        break;
                    case 1:
                        actual.insertOrAssign(key, i);
                        oracle[key] = i;
                        break;
                    case 2:
                        CHECK(actual.erase(key) == (oracle.erase(key) != 0));
                        break;
                    default:
                        break;
                }
                auto it = oracle.find(key);
                auto p = actual.find(key);
                CHECK((p != nullptr) == (it != oracle.end()));
                CHECK(!p || *p == it->second);
                CHECK(actual.size() == oracle.size() && actual.loadFactor() <= 0.75);
            }
            for (const auto& e : oracle) {
                CHECK(actual.find(e.first) && *actual.find(e.first) == e.second);
            }

            if (business) {
                // Kiểm tra không ghi đè khóa trùng và tính ổn định của mergeSort
                CHECK(h.insert("A", 1));
                CHECK(h.insert("B", 2));
                CHECK(!h.insert("A", 4));
                CHECK(h.find("A") && *h.find("A") == 1 && h.loadFactor() <= 0.75);
                PointKey a[] = {{1, 0, "Z"}, {1, 0, "A"}, {0, 0, "C"}};
                mergeSort(a, 3, [](const auto& x, const auto& y) { return x.lat < y.lat; });
                CHECK(a[0].id == "C" && a[1].id == "Z");
            }
        } else if (n == "N3") {
            // --- Kiểm thử vai trò N3: Bounds và SortedPlaceIndex ---
            // Kiểm tra khung tọa độ và chỉ mục mảng sắp rỗng ban đầu
            box.validate();
            CHECK(box.contains(s.a.pos()) && !box.contains(s.c.pos()));
            SortedPlaceIndex ix;
            CHECK(ix.size() == 0);

            if (business) {
                // Xây dựng chỉ mục tọa độ và truy vấn vùng box
                PointKey k[] = {
                    {10.785, 106.720, "C", 2},
                    {10.781, 106.701, "B", 1},
                    {10.772, 106.698, "A", 0}
                };
                ix.build(k, 3);
                CHECK((ix.range(box) == std::vector<std::size_t>{0, 1}));
            }
        } else if (n == "N4") {
            // --- Kiểm thử vai trò N4: IndexedCatalog và selectPlaces ---
            // Kiểm tra trạng thái mặc định của kho và cấu hình phân trang
            IndexedCatalog cat;
            CHECK(cat.size() == 0 && s.b.price()->expected == 0);
            CHECK(kPageSize == 10 && PlaceFilter{}.page == 1);

            if (business) {
                // Kiểm tra lọc phân trang, nạp kho, truy vấn vùng và xóa nhất quán
                auto pg = selectPlaces(s, PlaceFilter{box}, nullptr);
                CHECK(pg.items == s.range(box) && pg.total == 2);
                cat.load({s.a, s.b, s.c});
                CHECK((cat.find("A") && cat.range(box) == PlaceRefs{cat.find("A"), cat.find("B")}));
                CHECK(cat.remove("A") && !cat.find("A") && cat.consistent());
            }
        } else if (n == "N5") {
            // --- Kiểm thử vai trò N5: ItineraryEditor và Stack ---
            // Kiểm tra sao chép độc lập bản nháp, ngăn xếp rỗng và SaveResult mặc định
            ItineraryEditor ed{d};
            d.stops[0].id = "X";
            CHECK(ed.current().stops[0].id == "A");
            Stack<int> st;
            CHECK(st.empty());
            CHECK(SaveResult{}.revision == 0);

            if (business) {
                // Kiểm tra thao tác di chuyển điểm dừng cùng undo/redo
                Edit x{};
                x.action = Action::Move;
                x.to = 1;
                ed.apply(x);
                CHECK(ed.current().stops[0].id == "B" && ed.undo() && ed.current().stops[0].id == "A" && ed.redo());
            }
        } else if (n == "N6") {
            // --- Kiểm thử vai trò N6: BoundedHeap, ScheduleValidator, ReplacementFinder ---
            // Kiểm tra chặng mẫu và các trường hợp biên của BoundedHeap
            CHECK(s.get("B", "A").minutes() == 25 && !s.get("C", "A").ok());
            BoundedHeap heap(2, TopOrder::RatingDesc);
            CHECK(heap.size() == 0);
            try {
                BoundedHeap invalid(0, TopOrder::PriceAsc);
                return 1;
            } catch (const InvalidInput&) {
            }
            try {
                BoundedHeap invalid(11, TopOrder::RatingDesc);
                return 1;
            } catch (const InvalidInput&) {
            }
            try {
                heap.popWorst();
                return 1;
            } catch (const InvalidInput&) {
            }

            if (business) {
                // Kiểm định lịch trình hợp lệ và phát hiện xung đột khi đảo thứ tự
                ScheduleValidator v;
                auto r = v.check(d, s, s);
                CHECK(r.verdict == Verdict::Ok && r.finish == 730 && r.knownCost == 100000);
                std::swap(d.stops[0], d.stops[1]);
                CHECK(v.check(d, s, s).verdict == Verdict::Conflict);

                // Tìm phương án thay thế theo giá tăng dần và kiểm định lại sau thay
                ReplacementFinder rf;
                auto opts = rf.list(
                    d, 1,
                    PlaceFilter{{10.77, 106.69, 10.79, 106.73}, Tag::Food},
                    Order::PriceAsc, s, s
                );
                CHECK(opts.size() == 1 && opts[0].id == "C");
                d.stops[1].id = "C";
                r = v.check(d, s, s);
                CHECK(r.finish == 720 && r.knownCost == 120000);
            }
        } else {
            // Vai trò không hợp lệ trả mã lỗi cú pháp 2
            return 2;
        }

        // Báo đạt kiểm thử cho vai trò và chế độ tương ứng
        std::cout << "PASS " << n << (business ? " business" : " interface") << "\n";
        return 0;
    } catch (const NotImplemented& x) {
        // Báo phần chưa cài (TODO) với mã thoát 3
        std::cerr << "TODO " << x.what() << "\n";
        return 3;
    } catch (const std::exception& x) {
        // Báo lỗi kiểm thử thất bại với mã thoát 1
        std::cerr << "FAIL " << x.what() << "\n";
        return 1;
    }
}
