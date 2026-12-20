// Bộ test hợp đồng cho từng module H2 (chạy tất cả hoặc lọc theo mã thành viên, vd: contract_tests N2).
// Trạng thái: PASS | FAIL | TODO (chưa cài đặt); không tự ý đổi hợp đồng test của thành viên khác.

#include <cstdio>
#include <fstream>
#include <limits>
#include <sstream>

#include "TestKit.h"
#include "sr/Algorithms.h"
#include "sr/FileLock.h"
#include "sr/Filter.h"
#include "sr/Geo.h"
#include "sr/Graph.h"
#include "sr/GraphIO.h"
#include "sr/GraphTravelProvider.h"
#include "sr/Greedy.h"
#include "sr/HashMap.h"
#include "sr/JsonIO.h"
#include "sr/MinHeap.h"
#include "sr/Place.h"
#include "sr/PlanComparator.h"
#include "sr/Planner.h"
#include "sr/PriceCatalog.h"
#include "sr/Repository.h"
#include "sr/Request.h"
#include "sr/Route.h"
#include "sr/SaveService.h"
#include "sr/Scoring.h"
#include "sr/Snapper.h"
#include "sr/Sorting.h"
#include "sr/Travel.h"

using namespace sr;

namespace {

// --- Hằng số và hàm dựng dữ liệu mẫu dùng chung ---

const Coordinates kHere{10.77, 106.69};            // Tọa độ gốc dùng chung cho các ca kiểm thử
constexpr double kMetersPerDegLat = 111195.0802;   // Số mét trên 1 độ vĩ tuyến (pi / 180 * 6371008.8)

// Tạo bản ghi giá đã xác minh (VERIFIED).
PriceInfo verified(Money lo, Money ex, Money hi) {
    return PriceInfo{lo, ex, hi, Source::Verified, "2026-12-14"};
}

// Tạo bản ghi giá cố định (min = expected = max = v).
PriceInfo flat(Money v) {
    return verified(v, v, v);
}

// Dựng nhanh đối tượng Place với các giá trị mặc định hợp lệ.
Place mk(const std::string& id, TagMask tags, Minute visit, Windows w, std::optional<PriceInfo> price = flat(10000),
         std::optional<double> rating = 4.0, Hours h = Hours::Current, Coordinates pos = kHere) {
    return Place(id, "Name " + id, pos, tags, rating, visit, price, h, std::move(w));
}

const TagMask F = tagBit(Tag::Food);     // Mặt nạ bit nhãn ẩm thực
const TagMask C = tagBit(Tag::Checkin);  // Mặt nạ bit nhãn check-in
const Windows kAllDay{{0, 1440}};        // Khung giờ mở cửa trọn ngày

// Tạo bộ trường RequestFields cơ sở hợp lệ cho các ca test.
RequestFields baseFields() {
    RequestFields f;
    f.startLabel = "Diem mau";
    f.start = kHere;
    f.departureAt = "2026-12-15T10:00:00+07:00";
    f.departure = 600;
    f.timeMinutes = 180;
    f.budget = 250000;
    f.maxDistanceKm = 3.0;
    return f;
}

// Kiểm tra haversineMeters đã được cài đặt (trả NaN -> báo TODO).
void requireHaversine() {
    if (std::isnan(haversineMeters(kHere, kHere))) {
        throw NotImplemented("haversineMeters (N6)");
    }
}

}  // namespace

// --- Nhóm test N1 ---

TEST("N1", "50 candidates are considered and 51 are rejected") {
    std::vector<Place> storage;
    storage.reserve(51);
    MatrixProvider matrix;
    for (int i = 0; i < 51; ++i) {
        const auto id = "candidate_" + std::to_string(i);
        storage.push_back(mk(id, F, 10, kAllDay, flat(10000), i == 49 ? 5.0 : 1.0));
        matrix.put(kStartId, id, Travel::available(1));
    }
    std::vector<const Place*> candidates;
    for (int i = 0; i < 50; ++i) candidates.push_back(&storage[i]);
    auto fields = baseFields();
    fields.minStops = fields.maxStops = 1;
    fields.policy = PolicyKind::Rating;
    const auto policy = makePolicy(fields.policy);
    const Planner planner(matrix, *policy);
    const auto outcome = planner.plan(Request(fields), candidates);
    CHECK(outcome.kind == PlanOutcome::Kind::Ok);
    CHECK(outcome.stats.exhaustive);
    CHECK(outcome.route->stops().front().place.id() == "candidate_49");
    CHECK(kMaxPoints == 51);
    candidates.push_back(&storage[50]);
    bool rejected = false;
    try { planner.plan(Request(fields), candidates); }
    catch (const InvalidInput&) { rejected = true; }
    CHECK(rejected);
}

// Kiểm tra phân tích và chuyển chuỗi 8 nhãn chuẩn; nhãn sai chữ hoa -> InvalidInput.
TEST("N1", "Tag: parse/toString 8 tag, tag la -> InvalidInput") {
    CHECK(parseTag("food") == Tag::Food);
    CHECK(parseTag("checkin") == Tag::Checkin);
    CHECK_EQ(std::string(toString(Tag::Entertainment)), std::string("entertainment"));
    CHECK_THROWS(parseTag("Food"), InvalidInput);
}

// Kiểm tra ánh xạ trạng thái chặng T50/T51 và bảng MatrixProvider một chiều (T11).
TEST("N1", "T50/T51 anh xa trang thai chang; minutes() chi khi Available") {
    // Xác thực phân tích chuỗi trạng thái chặng
    CHECK(parseTravelStatus("OK") == Status::Available);
    CHECK(parseTravelStatus("NO_ROUTE") == Status::NoRoute);
    CHECK(parseTravelStatus("MISSING") == Status::Missing);
    CHECK(parseTravelStatus("SNAP_FAILED") == Status::SnapFailed);
    CHECK_THROWS(parseTravelStatus("unexpected"), InvalidInput);

    // Xác thực minutes() chỉ cho phép khi Available và không âm
    CHECK_EQ(Travel::available(0).minutes(), 0);
    CHECK_THROWS(Travel::noRoute().minutes(), std::logic_error);
    CHECK_THROWS(Travel::available(-1), InvalidInput);

    // Xác thực MatrixProvider không tự suy ra chiều ngược
    MatrixProvider m;
    m.put("START", "A", Travel::available(18));
    CHECK(m.get("A", "START").status() == Status::Missing);
    CHECK_EQ(m.name(), std::string("matrix"));
}

// Kiểm tra chuyển đổi phút trong ngày và xuất chuỗi ISO qua đêm/năm.
TEST("N1", "JsonIO: minuteOfDay / isoAtMinute (qua dem)") {
    CHECK_EQ(minuteOfDay("2026-12-15T10:50:00+07:00"), 650);
    CHECK_EQ(isoAtMinute("2026-12-15T10:00:00+07:00", 650), std::string("2026-12-15T10:50:00+07:00"));
    CHECK_EQ(isoAtMinute("2026-12-31T22:00:00+07:00", 1455), std::string("2027-01-01T00:15:00+07:00"));
    CHECK_THROWS(minuteOfDay("10:50"), InvalidInput);
}

// Kiểm tra đọc JSON đầu vào chuẩn V2.3 và ném lỗi khi dữ liệu vi phạm lược đồ.
TEST("N1", "JsonIO: doc sample (V2.3) va bao loi theo duong dan") {
    // Khởi tạo mẫu JSON chuẩn gồm request, places và travel_minutes
    const std::string json = R"({"request":{"start_label":"Diem mau","start_lat":10.77,"start_lng":106.69,
      "departure_at":"2026-12-14T17:00:00+07:00","time_minutes":50,"budget":50000,"budget_mode":"STRICT",
      "budget_scope":"WHOLE_GROUP","party_size":1,"min_stops":1,"max_stops":2,"min_rating":4,
      "max_distance_km":3.5,"policy":"cost","required_interests":["food","checkin"],"preferred_interests":[],
      "meal_windows":[],"max_wait_minutes":15},
     "places":[{"id":"A","name":"Quan A","tags":["food"],"rating":4.5,"lat":10.771,"lng":106.692,"visit_minutes":20,
       "hours_source":"CURRENT","windows":[[600,1320]],"price":{"min":40000,"expected":40000,"max":40000,"source":"VERIFIED","checked_on":"2026-12-14"}},
      {"id":"B","name":"Diem B","tags":["checkin"],"rating":4,"lat":10.772,"lng":106.693,"visit_minutes":10,
       "hours_source":"CURRENT","windows":[[1060,1070]],"price":null}],
     "travel_minutes":[{"from":"START","to":"A","status":"OK","minutes":18},{"from":"START","to":"B","status":"NO_ROUTE"}]})";

    // Phân tích đầu vào và kiểm chứng các trường chính
    std::istringstream in(json);
    CoreInput ci = parseCoreInput(in, ProviderKind::Matrix);
    CHECK_EQ(ci.request->departure(), 1020);
    CHECK(ci.request->policy() == PolicyKind::Cost);
    CHECK_EQ(static_cast<int>(ci.request->required()), static_cast<int>(F | C));
    CHECK_EQ(ci.places.size(), std::size_t{2});
    CHECK(!ci.places.find("B")->price().has_value());
    CHECK_EQ(ci.matrix.get("START", "A").minutes(), 18);
    CHECK(ci.matrix.get("START", "B").status() == Status::NoRoute);

    // Kiểm tra JSON sai ràng buộc ném InvalidInput
    std::istringstream bad(R"({"request":{"max_stops":5}})");
    CHECK_THROWS(parseCoreInput(bad, ProviderKind::Matrix), InvalidInput);
}

// Kiểm tra T17/T52: Greedy chọn A nhưng quay lui tìm phương án tối ưu B -> C.
TEST("N1", "T17/T52 Greedy chon A nhung quay lui tra B -> C (54 phut, 1.600.000)") {
    requireHaversine();

    // Tạo danh mục 3 địa điểm A, B, C và ma trận thời gian đều 2 phút
    PlaceCatalog cat;
    cat.add(std::make_unique<Place>(mk("A", C, 28, kAllDay, flat(10000), 5.0)));
    cat.add(std::make_unique<Place>(mk("B", C, 25, kAllDay, flat(10000), 4.0)));
    cat.add(std::make_unique<Place>(mk("C", C, 25, kAllDay, flat(10000), 4.0)));
    MatrixProvider m;
    for (const char* a : {"START", "A", "B", "C"}) {
        for (const char* b : {"A", "B", "C"}) {
            if (std::string(a) != b) {
                m.put(a, b, Travel::available(2));
            }
        }
    }

    // Chạy Planner với quỹ 55 phút, tối đa 2 điểm theo RATING
    RequestFields f = baseFields();
    f.timeMinutes = 55;
    f.maxStops = 2;
    f.policy = PolicyKind::Rating;
    Request r(f);
    RatingPolicy pol;
    PlanOutcome o = Planner(m, pol).plan(r, cat.all());

    // Xác thực kết quả tối ưu B -> C (54 phút, q = 1.600.000)
    CHECK(o.kind == PlanOutcome::Kind::Ok);
    CHECK(o.stats.greedyFound);
    CHECK(o.key.ids == (std::vector<std::string>{"B", "C"}));
    CHECK_EQ(o.key.totalMin, 54);
    CHECK_EQ(o.key.q, 1600000LL);
}

// Kiểm tra T33: quay lui sắp xếp B trước A để kịp khung đóng cửa của B.
TEST("N1", "T33 quay lui tim B -> A, ket thuc 17h50") {
    requireHaversine();

    // Tạo điểm A mở cả ngày và B đóng sớm lúc 1040 phút
    PlaceCatalog cat;
    cat.add(std::make_unique<Place>(mk("A", F, 30, kAllDay)));
    cat.add(std::make_unique<Place>(mk("B", C, 10, Windows{{0, 1040}})));
    MatrixProvider m;
    for (const char* a : {"START", "A", "B"}) {
        for (const char* b : {"A", "B"}) {
            if (std::string(a) != b) {
                m.put(a, b, Travel::available(5));
            }
        }
    }

    // Lập lịch xuất phát 17h00 trong 60 phút, bắt buộc đủ cả F và C
    RequestFields f = baseFields();
    f.departureAt = "2026-12-15T17:00:00+07:00";
    f.departure = 1020;
    f.timeMinutes = 60;
    f.required = F | C;
    BalancedPolicy pol;
    PlanOutcome o = Planner(m, pol).plan(Request(f), cat.all());

    // Xác thực thứ tự B -> A kết thúc đúng 1070 (17h50)
    CHECK(o.kind == PlanOutcome::Kind::Ok);
    CHECK(o.key.ids == (std::vector<std::string>{"B", "A"}));
    CHECK_EQ(o.route->stops().back().timing.finish, 1070);
}

// Kiểm tra T45 (thiếu nhãn bắt buộc) và T38 (chờ quá lâu gợi ý rời giờ đi 10h50).
TEST("N1", "T45 REQUIRED_MISSING va T38 WAIT_TOO_LONG goi y 10h50") {
    requireHaversine();

    // Tạo một quán Cafe mở từ 11h00 (660), cách START 10 phút
    PlaceCatalog cat;
    cat.add(std::make_unique<Place>(mk("Cafe", F, 20, Windows{{660, 1320}})));
    MatrixProvider m;
    m.put("START", "Cafe", Travel::available(10));
    RatingPolicy pol;

    // Kịch bản thiếu nhãn Checkin -> Fallback RequiredMissing
    RequestFields f = baseFields();
    f.required = F | C;
    PlanOutcome a = Planner(m, pol).plan(Request(f), cat.all());
    CHECK(a.kind == PlanOutcome::Kind::Fallback && a.reason == FallbackCode::RequiredMissing);

    // Kịch bản chỉ cần Food -> Fallback WaitTooLong kèm giờ gợi ý 650 (10h50)
    f.required = F;
    PlanOutcome b = Planner(m, pol).plan(Request(f), cat.all());
    CHECK(b.kind == PlanOutcome::Kind::Fallback && b.reason == FallbackCode::WaitTooLong);
    CHECK(b.suggestedDeparture.has_value() && *b.suggestedDeparture == 650);
}

// --- Nhóm test N2 ---

// Kiểm tra T08: va chạm 3 khóa cùng bucket, insert không ghi đè, insertOrAssign và erase.
TEST("N2", "T08 HashMap: 3 khoa chung mot bucket, cap nhat A, xoa B") {
    HashMap<std::string, int, ConstantHash<std::string>> h(1);

    // Chèn 3 khóa trùng hash và kiểm tra insert không ghi đè khóa đã có
    CHECK(h.insert("A", 1) && h.insert("B", 2) && h.insert("C", 3));
    CHECK(!h.insert("A", 9));
    CHECK_EQ(*h.find("A"), 1);

    // Cập nhật khóa A, xóa khóa B và kiểm tra số liệu bucket/loadFactor
    h.insertOrAssign("A", 10);
    CHECK(h.erase("B") && !h.erase("B"));
    CHECK_EQ(h.size(), std::size_t{2});
    CHECK_EQ(*h.find("A"), 10);
    CHECK(h.find("B") == nullptr && *h.find("C") == 3);
    CHECK_EQ(h.maxBucketLength(), std::size_t{2});
    CHECK(h.loadFactor() <= 0.75);
}

// Kiểm tra rehash tự động bảo toàn 1000 khóa OsmId 64-bit và chặn rehash(0).
TEST("N2", "HashMap: rehash giu du lieu, OsmId 64 bit") {
    HashMap<std::int64_t, int> h(2);

    // Chèn 1000 khóa 64-bit kích hoạt mở rộng nhiều lần
    for (int i = 0; i < 1000; ++i) {
        CHECK(h.insert(9000000000LL + i, i));
    }
    CHECK_EQ(h.size(), std::size_t{1000});
    CHECK(h.loadFactor() <= 0.75);

    // Tra cứu lại đủ 1000 khóa và kiểm tra lỗi rehash(0)
    for (int i = 0; i < 1000; ++i) {
        CHECK_EQ(*h.find(9000000000LL + i), i);
    }
    CHECK_THROWS(h.rehash(0), InvalidInput);
}

// Kiểm tra T09: tính ổn định và đúng thứ tự của mergeSort trên mảng nhỏ và lớn.
TEST("N2", "T09 mergeSort on dinh") {
    std::vector<std::pair<int, int>> v{{5, 2}, {5, 1}, {2, 3}};

    // Sắp xếp theo phần tử đầu: giữ nguyên thứ tự gốc {5, 2} trước {5, 1}
    auto byFirst = v;
    mergeSort(byFirst, [](const auto& a, const auto& b) { return a.first < b.first; });
    CHECK(byFirst == (std::vector<std::pair<int, int>>{{2, 3}, {5, 2}, {5, 1}}));

    // Sắp xếp từ điển đầy đủ theo cặp
    mergeSort(v, [](const auto& a, const auto& b) { return a < b; });
    CHECK(v == (std::vector<std::pair<int, int>>{{2, 3}, {5, 1}, {5, 2}}));

    // Kiểm chứng thứ tự tăng dần trên 5000 phần tử
    std::vector<int> big;
    for (int i = 0; i < 5000; ++i) {
        big.push_back((i * 7919) % 5003);
    }
    mergeSort(big, [](int a, int b) { return a < b; });
    for (std::size_t i = 1; i < big.size(); ++i) {
        CHECK(big[i - 1] <= big[i]);
    }
}

// Kiểm tra T11: đồ thị có hướng, hỗ trợ cạnh song song và chặn tham số sai.
TEST("N2", "T11 Graph co huong, canh song song, tham so sai") {
    Graph g;

    // Thêm đỉnh và kiểm tra chống trùng OsmId
    VertexId a = g.addVertex(101, kHere);
    VertexId b = g.addVertex(202, Coordinates(10.771, 106.69));
    CHECK(a == 0 && b == 1);
    CHECK_THROWS(g.addVertex(101, kHere), InvalidInput);

    // Thêm cạnh có hướng và cạnh song song giữa a -> b
    EdgeId e0 = g.addEdge(a, b, 18000);
    EdgeId e1 = g.addEdge(b, a, 5000);
    EdgeId e2 = g.addEdge(a, b, 17000);
    CHECK(e0 == 0 && e1 == 1 && e2 == 2);

    // Kiểm tra danh sách kề, trọng số, tìm đỉnh và bậc vào/ra
    CHECK_EQ(g.getNeighbors(a).size(), std::size_t{2});
    CHECK_EQ(g.getNeighbors(b).size(), std::size_t{1});
    CHECK_EQ(g.edge(e1).weight, 5000);
    CHECK(g.findVertex(202) == std::optional<VertexId>(1) && !g.findVertex(303));
    CHECK(g.inDegree(b) == 2 && g.outDegree(b) == 1);

    // Kiểm tra đỉnh không tồn tại và trọng số âm -> InvalidInput
    CHECK_THROWS(g.addEdge(a, 7, 1), InvalidInput);
    CHECK_THROWS(g.addEdge(a, b, -1), InvalidInput);
}

// Kiểm tra đọc đồ thị từ CSV và thông điệp lỗi DataError kèm <tệp>:<dòng>.
TEST("N2", "GraphIO: doc CSV, loi bao <tep>:<dong>") {
    const std::string n = "sr_test_nodes.csv";
    const std::string e = "sr_test_edges.csv";

    // Tự động dọn tệp CSV tạm sau khi kết thúc test
    struct Cleanup {
        std::string a;
        std::string b;
        ~Cleanup() {
            std::remove(a.c_str());
            std::remove(b.c_str());
        }
    } cleanup{n, e};

    // Ghi dữ liệu CSV hợp lệ và kiểm tra trọng số quy đổi sang mm
    {
        std::ofstream(n) << "id,lat,lng\n1,10.77,106.69\n2,10.7703,106.69\n";
    }
    {
        std::ofstream(e) << "edge_id,from,to,length_m\n0,1,2,33.4\n1,2,1,33.4\n";
    }
    Graph g = loadGraphCsv(n, e);
    CHECK(g.getVertexCount() == 2 && g.getEdgeCount() == 2);
    CHECK_EQ(g.edge(0).weight, 33400);

    // Ghi cạnh tham chiếu đỉnh không tồn tại và kiểm tra vị trí lỗi sr_test_edges.csv:2
    {
        std::ofstream(e) << "edge_id,from,to,length_m\n0,1,9,10\n";
    }
    bool ok = false;
    try {
        loadGraphCsv(n, e);
    } catch (const NotImplemented&) {
        throw;
    } catch (const DataError& x) {
        ok = std::string(x.what()).find("sr_test_edges.csv:2") != std::string::npos;
    }
    CHECK(ok);
}

// Kiểm tra Snapper bỏ qua nút cụt (inDegree == 0), chọn nút kế tiếp và báo ngoài tầm.
TEST("N2", "Snapper: bo nut khong co canh vao, chon nut ke tiep; ngoai tam -> that bai") {
    requireHaversine();

    // Tạo đồ thị 3 nút cách nhau 10 m, trong đó v0 không có cạnh vào
    Graph g;
    const double d = 10.0 / kMetersPerDegLat;
    VertexId v0 = g.addVertex(1, Coordinates(10.77, 106.69));
    VertexId v1 = g.addVertex(2, Coordinates(10.77 + d, 106.69));
    VertexId v2 = g.addVertex(3, Coordinates(10.77 + 2 * d, 106.69));
    g.addEdge(v0, v1, 10000);
    g.addEdge(v1, v2, 10000);
    g.addEdge(v2, v1, 10000);

    // Gắn điểm tại v0 phải bỏ v0 và chọn v1 (~10 m)
    Snapper s(g, SnapOptions{3, 150.0});
    SnapResult r = s.snap(Coordinates(10.77, 106.69));
    CHECK(r.ok && r.vertex == v1);
    CHECK_NEAR(static_cast<double>(r.connector), 10000.0, 600.0);

    // Gắn điểm cách ~1 km -> NO_VERTEX_IN_RANGE; k = 6 -> InvalidInput
    SnapResult far = s.snap(Coordinates(10.78, 106.69));
    CHECK(!far.ok && far.reason == "NO_VERTEX_IN_RANGE");
    CHECK_THROWS(Snapper(g, SnapOptions{6, 150.0}), InvalidInput);
}

// Kiểm tra T28: daysFromIso và quy tắc giải quyết giá theo hạn kiểm tra trong PriceCatalog.
TEST("N2", "T28 PriceCatalog: tra dung ID, quy tac qua han") {
    // Kiểm tra quy đổi ngày ISO sang số ngày tính từ epoch
    CHECK_EQ(daysFromIso("1970-01-02"), 1);
    CHECK_EQ(daysFromIso("2026-12-15") - daysFromIso("2026-09-16"), 90);
    CHECK_THROWS(daysFromIso("2026-13-01"), InvalidInput);

    // Nạp 3 mục giá: còn hạn, quá hạn có phí và quá hạn miễn phí
    PriceCatalog pc;
    pc.put("fresh", PriceEntry{"Ve", PriceInfo{50000, 50000, 50000, Source::Verified, "2026-12-01"}});
    pc.put("oldPaid", PriceEntry{"Ve", PriceInfo{40000, 50000, 60000, Source::Verified, "2026-01-01"}});
    pc.put("oldFree", PriceEntry{"Vao cong", PriceInfo{0, 0, 0, Source::Verified, "2026-01-01"}});
    const PriceInfo google{30000, 45000, 60000, Source::GoogleRange, ""};

    // Xác thực thứ tự ưu tiên giải quyết giá theo nguồn và độ mới
    CHECK(pc.resolve("fresh", google, "2026-12-15")->source == Source::Verified);
    auto paid = pc.resolve("oldPaid", std::nullopt, "2026-12-15");
    CHECK(paid && paid->source == Source::CategoryEstimate && paid->expected == 50000);
    CHECK(!pc.resolve("oldFree", std::nullopt, "2026-12-15").has_value());
    CHECK(pc.resolve("oldFree", google, "2026-12-15")->source == Source::GoogleRange);
    CHECK(pc.resolve("none", google, "2026-12-15")->expected == 45000);
    CHECK(!pc.resolve("none", std::nullopt, "2026-12-15").has_value());
}

// --- Nhóm test N3 ---

// Kiểm tra T10: MinHeap lấy dần theo (dist, vertex), bộ đếm thao tác và ngoại lệ khi rỗng.
TEST("N3", "T10 MinHeap: 15,4,9,4 -> 4,4,9,15; rong -> out_of_range") {
    MinHeap h;

    // Kiểm tra đọc/xóa trên heap rỗng ném std::out_of_range
    CHECK_THROWS(h.top(), std::out_of_range);
    CHECK_THROWS(h.pop(), std::out_of_range);

    // Đẩy 4 phần tử và lấy ra theo thứ tự tăng dần
    for (Millimeter d : {15, 4, 9, 4}) {
        h.push({static_cast<VertexId>(d), d});
    }
    std::vector<Millimeter> out;
    while (!h.empty()) {
        out.push_back(h.pop().dist);
    }
    CHECK(out == (std::vector<Millimeter>{4, 4, 9, 15}));
    CHECK(h.pushCount() == 4 && h.popCount() == 4);

    // Bằng khoảng cách phải ưu tiên đỉnh có VertexId nhỏ hơn
    h.push({7, 3});
    h.push({2, 3});
    CHECK_EQ(h.top().vertex, 2);
}

// Kiểm tra T12: Dijkstra tìm đường ngắn hơn qua đỉnh trung gian và bỏ qua bản ghi cũ.
TEST("N3", "T12 Dijkstra A->C->B = 7, bo ban ghi cu cua B") {
    Graph g;
    VertexId A = g.addVertex(1, kHere);
    VertexId B = g.addVertex(2, kHere);
    VertexId Cc = g.addVertex(3, kHere);
    g.addEdge(A, B, 10);
    g.addEdge(A, Cc, 3);
    g.addEdge(Cc, B, 4);

    // Chạy Dijkstra từ A và kiểm tra khoảng cách, staleSkips, đường đi đỉnh/cạnh
    ShortestPaths sp = dijkstra(g, A);
    CHECK_EQ(sp.dist[B], 7);
    CHECK_EQ(sp.staleSkips, std::size_t{1});
    CHECK(buildPath(A, B, sp) == (std::vector<VertexId>{A, Cc, B}));
    CHECK_EQ(pathLength(g, buildEdgePath(g, A, B, sp)), sp.dist[B]);
    CHECK(sp.parent[A] == kNoVertex && sp.parentEdge[A] == kNoEdge);
}

// Kiểm tra T11/T13: đồ thị có hướng, nguồn = đích, đỉnh cô lập, chỉ số sai và chu trình cha.
TEST("N3", "T11/T13 chieu di, nguon = dich, dich co lap, chi so sai, chuoi cha hong") {
    Graph g;
    VertexId A = g.addVertex(1, kHere);
    VertexId B = g.addVertex(2, kHere);
    VertexId Iso = g.addVertex(3, kHere);
    g.addEdge(A, B, 18);
    g.addEdge(B, A, 5);

    // Kiểm tra trọng số hai chiều khác nhau
    CHECK_EQ(dijkstra(g, A).dist[B], 18);
    CHECK_EQ(dijkstra(g, B).dist[A], 5);

    // Kiểm tra trường hợp nguồn == đích và đỉnh cô lập
    ShortestPaths sp = dijkstra(g, A);
    CHECK(buildPath(A, A, sp) == std::vector<VertexId>{A});
    CHECK(buildPath(A, Iso, sp).empty() && sp.dist[Iso] == kInfDist && sp.parent[Iso] == kNoVertex);

    // Kiểm tra chỉ số sai và phát hiện chu trình trong mảng cha -> DataError
    CHECK_THROWS(buildPath(A, 99, sp), InvalidInput);
    CHECK_THROWS(dijkstra(g, -1), InvalidInput);
    ShortestPaths broken = sp;
    broken.dist[Iso] = 1;
    broken.parent[Iso] = Iso;
    CHECK_THROWS(buildPath(A, Iso, broken), DataError);
}

// Kiểm tra T42/T43: GraphTravelProvider tính phút, dùng chung nút gốc Dijkstra và xuất hình học.
TEST("N3", "T42/T43 GraphTravelProvider: 2 doan 30 m -> 1 phut; Dijkstra moi nguon 1 lan") {
    requireHaversine();

    // Tạo đường thẳng 3 nút hai chiều, mỗi đoạn 30 m
    Graph g;
    const double d = 30.0 / kMetersPerDegLat;
    Coordinates p0(10.77, 106.69);
    Coordinates p1(10.77 + d, 106.69);
    Coordinates p2(10.77 + 2 * d, 106.69);
    VertexId v0 = g.addVertex(1, p0);
    VertexId v1 = g.addVertex(2, p1);
    VertexId v2 = g.addVertex(3, p2);
    for (auto [u, v] : {std::pair{v0, v1}, {v1, v0}, {v1, v2}, {v2, v1}}) {
        g.addEdge(u, v, 30000);
    }

    // Chuẩn bị 4 điểm (P và Q cùng nút v2, FAR ngoài tầm)
    Snapper s(g);
    GraphTravelProvider gp(g, s, 5000);
    gp.prepare({{"START", p0}, {"P", p2}, {"Q", p2}, {"FAR", Coordinates(10.80, 106.69)}});

    // Xác thực thời gian di chuyển, trạng thái lỗi và số lượt chạy Dijkstra
    CHECK_EQ(gp.get("START", "P").minutes(), 1);
    CHECK_EQ(gp.get("P", "START").minutes(), 1);
    CHECK_EQ(gp.get("P", "Q").minutes(), 0);
    CHECK(gp.get("START", "FAR").status() == Status::SnapFailed);
    CHECK(gp.get("START", "UNKNOWN").status() == Status::Missing);
    CHECK_EQ(gp.stats().dijkstraRuns, 2);

    // Xác thực hình học tuyến và tên nguồn
    LegGeometry geo = gp.geometry("START", "P");
    CHECK(geo.points.size() == 3 && geo.edges.size() == 2);
    CHECK_EQ(gp.name(), std::string("graph"));
}

// --- Nhóm test N4 ---

// Kiểm tra T01: biên tọa độ hợp lệ và từ chối NaN hoặc vượt biên kinh/vĩ độ.
TEST("N4", "T01 Coordinates: bien hop le, NaN/ngoai mien bi tu choi") {
    Coordinates ok(90.0, -180.0);
    CHECK(ok.lat() == 90.0);
    CHECK_THROWS(Coordinates(90.0001, 0), InvalidInput);
    CHECK_THROWS(Coordinates(std::numeric_limits<double>::quiet_NaN(), 0), InvalidInput);
}

// Kiểm tra MC1: các bất biến khởi tạo Place (sao, ID cấm, nhãn, giá, khung giờ).
TEST("N4", "MC1 Place: sao 5.5, gia sai, gio sai bi tu choi") {
    CHECK_THROWS(mk("X", F, 10, kAllDay, flat(1), 5.5), InvalidInput);
    CHECK_THROWS(mk("START", F, 10, kAllDay), InvalidInput);
    CHECK_THROWS(mk("X", 0, 10, kAllDay), InvalidInput);
    CHECK_THROWS(mk("X", F, 10, kAllDay, PriceInfo{20000, 10000, 50000, Source::Verified, ""}), InvalidInput);
    CHECK_THROWS(mk("X", F, 10, kAllDay, PriceInfo{0, 0, 0, Source::GoogleRange, ""}), InvalidInput);
    CHECK_THROWS(mk("X", F, 10, Windows{{600, 900}, {800, 1000}}), InvalidInput);
    CHECK_THROWS(mk("X", F, 10, kAllDay, flat(1), 4.0, Hours::Unknown), InvalidInput);

    // Địa điểm miễn phí không có xếp hạng sao vẫn hợp lệ
    Place free = mk("Park", C, 10, kAllDay, flat(0), std::nullopt);
    CHECK(free.price()->expected == 0 && !free.rating());
}

// Kiểm tra T05/MC2: xóa địa điểm khỏi catalog không làm hỏng bản sao đã chốt trong Route.
TEST("N4", "T05 MC2 xoa Place khoi catalog, ban sao trong Route van doc duoc") {
    PlaceCatalog cat;
    cat.add(std::make_unique<Place>(mk("A", F, 20, kAllDay)));
    CHECK_THROWS(cat.add(std::make_unique<Place>(mk("A", F, 20, kAllDay))), InvalidInput);

    // Thêm vào Route rồi xóa bản gốc trong catalog
    Route r(120, 100000, 2, 600);
    CHECK(r.tryAddStop(*cat.find("A"), 5));
    CHECK(cat.remove("A") && !cat.remove("A") && cat.find("A") == nullptr);
    CHECK_EQ(r.stops()[0].place.id(), std::string("A"));
}

// Kiểm tra T39/T55/T58: bất biến Request, chuẩn hóa ngân sách nhóm và bản sao withDeparture.
TEST("N4", "T39/T55/T58 Request: min/max stops, so nguoi, ngan sach nhom") {
    // Kiểm tra biên số điểm dừng minStops/maxStops
    RequestFields f = baseFields();
    f.minStops = 2;
    f.maxStops = 2;
    CHECK_EQ(Request(f).maxStops(), 2);

    f.minStops = 0;
    CHECK_THROWS(Request(f), InvalidInput);

    f.minStops = 3;
    f.maxStops = 2;
    CHECK_THROWS(Request(f), InvalidInput);

    f.minStops = 1;
    f.maxStops = 5;
    CHECK_THROWS(Request(f), InvalidInput);

    // Kiểm tra số người và chuẩn hóa ngân sách (kể cả tràn số)
    f = baseFields();
    f.partySize = 0;
    CHECK_THROWS(Request(f), InvalidInput);
    CHECK_EQ(normalizeBudget(100000, 4, BudgetScope::PerPerson), 400000);
    CHECK_EQ(normalizeBudget(500000, 4, BudgetScope::WholeGroup), 500000);
    CHECK_THROWS(normalizeBudget(std::numeric_limits<Money>::max(), 2, BudgetScope::PerPerson), InvalidInput);

    // Kiểm tra phân tích policy, chống giao required/preferred và withDeparture
    CHECK(parsePolicy("cost") == PolicyKind::Cost);
    f = baseFields();
    f.required = F;
    f.preferred = F;
    CHECK_THROWS(Request(f), InvalidInput);

    f = baseFields();
    Request later = Request(f).withDeparture(650, "2026-12-15T10:50:00+07:00");
    CHECK_EQ(later.departure(), 650);
}

// --- Nhóm test N5 ---

// Kiểm tra T02-T04: từ chối giữ nguyên trạng thái, chấp nhận đúng biên và chặn trùng/đầy.
TEST("N5", "T02/T03/T04 tu choi khong doi trang thai; dung gioi han thi nhan") {
    Route r(60, 50000, 2, 600);

    // Thêm điểm A, từ chối vượt 1 đồng và vượt 1 phút (không đổi trạng thái)
    CHECK(r.tryAddStop(mk("A", F, 20, kAllDay, flat(40000)), 5));
    CHECK(!r.tryAddStop(mk("B", C, 10, kAllDay, flat(10001)), 5));
    CHECK(r.minutes() == 25 && r.budgetUsed() == 40000 && r.size() == 1);
    CHECK(!r.tryAddStop(mk("B", C, 31, kAllDay, flat(10000)), 5));

    // Chấp nhận đúng biên 60 phút và 50.000 đồng
    CHECK(r.tryAddStop(mk("B", C, 30, kAllDay, flat(10000)), 5));
    CHECK(r.minutes() == 60 && r.budgetUsed() == 50000);

    // Chặn trùng địa điểm và đầy maxStops
    Route d(180, 200000, 1, 600);
    CHECK(d.tryAddStop(mk("A", F, 20, kAllDay), 1) && !d.tryAddStop(mk("A", F, 20, kAllDay), 1));
    CHECK(d.evaluate(mk("Z", F, 20, kAllDay), 1).reason == Reason::Full);
}

// Kiểm tra T23-T26: đóng cửa trước khi xong, hai ca mở, xuyên đêm và biên chờ 15/16 phút.
TEST("N5", "T23-T26 ca mo cua: dong truoc khi xong, hai ca, qua dem, cho 15/16 phut") {
    // T23: đến khi còn 10 phút nhưng cần tham quan 20 phút -> Closed
    Route r(240, 0, 2, 1070);
    CHECK(r.evaluate(mk("A", F, 20, Windows{{600, 1080}}, flat(0)), 0).reason == Reason::Closed);

    // T24: ca 1 không đủ, sang ca 2 phải chờ quá maxWait -> WaitTooLong
    Route s(240, 0, 2, 710);
    CHECK(s.evaluate(mk("A", F, 20, Windows{{480, 720}, {840, 1260}}, flat(0)), 0).reason == Reason::WaitTooLong);

    // T25: tham quan xuyên qua nửa đêm (finish = 1455)
    Route night(60, 0, 1, 1430);
    CHECK(night.tryAddStop(mk("N", F, 20, Windows{{1320, 1560}}, flat(0)), 5));
    CHECK_EQ(night.stops()[0].timing.finish, 1455);

    // T26: biên chờ 15 phút (nhận), thiếu 1 phút quỹ (TimeTooShort), chờ 16 phút (WaitTooLong)
    Route t(35, 0, 1, 1020);
    Route u(34, 0, 1, 1020);
    CHECK(t.canAdd(mk("A", F, 20, Windows{{1035, 1200}}, flat(0)), 0));
    CHECK(u.evaluate(mk("A", F, 20, Windows{{1035, 1200}}, flat(0)), 0).reason == Reason::TimeTooShort);
    CHECK(t.evaluate(mk("A", F, 20, Windows{{1036, 1200}}, flat(0)), 0).reason == Reason::WaitTooLong);
}

// Kiểm tra T30-T32 chế độ STRICT/FLEXIBLE và T56 nhân chi phí theo nhóm 4 người.
TEST("N5", "T30-T32 STRICT/FLEXIBLE, T56 nhom 4 nguoi") {
    Place x = mk("X", F, 10, kAllDay, verified(50000, 70000, 90000));
    Place y = mk("Y", F, 10, kAllDay, verified(30000, 45000, 65000));
    Place z = mk("Z", F, 10, kAllDay, verified(80000, 100000, 120000));

    // So sánh ngân sách STRICT (tính theo high) và FLEXIBLE (tính theo expected)
    Route hard(180, 250000, 4, 600, BudgetMode::Strict);
    Route soft(180, 250000, 4, 600, BudgetMode::Flexible);
    CHECK(hard.tryAddStop(x, 0) && hard.tryAddStop(y, 0) && !hard.tryAddStop(z, 0) && hard.budgetUsed() == 155000);
    CHECK(soft.tryAddStop(x, 0) && soft.tryAddStop(y, 0) && soft.tryAddStop(z, 0));
    CHECK(soft.cost() == 215000 && soft.minCost() == 160000 && soft.maxCost() == 275000 && soft.potentialExcess() == 25000);

    // Chế độ STRICT từ chối giá ước lượng CategoryEstimate nhưng nhận đúng biên Verified
    Place est = mk("E", F, 10, kAllDay, PriceInfo{250000, 250000, 250000, Source::CategoryEstimate, ""});
    Route ex(180, 250000, 4, 600, BudgetMode::Strict);
    CHECK(ex.evaluate(est, 0).reason == Reason::PriceUnverified);
    CHECK(ex.tryAddStop(mk("T", F, 10, kAllDay, verified(100000, 150000, 250000)), 0) && ex.budgetUsed() == 250000);

    // Nhóm 4 người nhân đơn giá theo số thành viên
    Route group(180, 500000, 4, 600, BudgetMode::Flexible, 15, 4);
    CHECK(group.tryAddStop(mk("P", F, 10, kAllDay, flat(100000)), 0));
    CHECK(!group.tryAddStop(mk("Q", C, 10, kAllDay, flat(50000)), 0) && group.budgetUsed() == 400000);
}

// Kiểm tra T59-T61 ràng buộc bữa trua, bao phủ covers() và hoàn tác undoLast().
TEST("N5", "T59-T61 bua trua; covers; undoLast tra lai dung trang thai") {
    MealRequirement lunch{"LUNCH", Tag::Food, {660, 840}};
    MealRequirement dinner{"DINNER", Tag::Food, {1020, 1260}};
    Place a = mk("A", F, 20, Windows{{600, 1320}});

    // T59: lỡ khung bữa trưa -> MealWindowMissed
    Route after(120, 50000, 2, 900);
    CHECK(after.evaluate(a, 0, &lunch).reason == Reason::MealWindowMissed);

    // T60: sát biên cuối khung bữa trưa (finish = 840)
    Route edge(120, 50000, 2, 820);
    CHECK(edge.tryAddStop(a, 0, &lunch) && edge.stops()[0].timing.finish == 840);

    // T61: đến sớm hơn khung bữa 10 phút -> chờ 10 phút; kiểm tra covers và NotApplicable
    Route early(120, 50000, 2, 650);
    CHECK(early.tryAddStop(a, 0, &lunch) && early.stops()[0].timing.wait == 10);
    CHECK(early.covers(F, {lunch}) && !early.covers(F, {lunch, dinner}));
    CHECK(early.evaluate(mk("K", C, 10, kAllDay), 0, &dinner).reason == Reason::NotApplicable);

    // Kiểm tra hoàn tác undoLast khôi phục chính xác trạng thái và chặn gọi khi rỗng
    Route r(120, 100000, 3, 600);
    CHECK(r.tryAddStop(a, 5) && r.tryAddStop(mk("B", C, 10, kAllDay, flat(20000)), 3));
    r.undoLast();
    CHECK(r.size() == 1 && r.minutes() == 25 && r.budgetUsed() == 10000 && r.lastId() == "A");
    r.undoLast();
    CHECK(r.size() == 0 && r.minutes() == 0 && r.cost() == 0 && r.lastId() == "START");
    CHECK_THROWS(r.undoLast(), std::logic_error);
}

// Kiểm tra T35: thứ tự so sánh phương án của PlanComparator theo từng chính sách.
TEST("N5", "T35 PlanComparator") {
    for (PolicyKind p : {PolicyKind::Rating, PolicyKind::Balanced, PolicyKind::Cost}) {
        PlanKey a{100, 90, 25, {"A", "B"}, {"", ""}};
        CHECK(!PlanComparator::isBetter(a, a, p));
        CHECK(PlanComparator::isBetter(a, {100, 90, 25, {"A", "C"}, {"", ""}}, p));
        CHECK(PlanComparator::isBetter(a, {100, 91, 25, {"A", "A"}, {"", ""}}, p));
        CHECK(PlanComparator::isBetter(a, {99, 80, 25, {"A", "A"}, {"", ""}}, p));
        CHECK(PlanComparator::isBetter(a, {99, 80, 20, {"B"}, {""}}, p) == (p != PolicyKind::Cost));
    }

    // Hòa mọi tiêu chí chính: phá hòa từ điển theo danh sách gán bữa
    CHECK(PlanComparator::isBetter({1, 1, 1, {"A", "B"}, {"", "LUNCH"}},
                                   {1, 1, 1, {"A", "B"}, {"LUNCH", ""}},
                                   PolicyKind::Balanced));
}

// Kiểm tra T63: SaveService kết hợp FakeRouteRepository cho các nhánh Saved/AlreadySaved/IdConflict/SaveFailed.
TEST("N5", "T63 FakeRouteRepository + SaveService") {
    FakeRouteRepository repo;
    SaveService svc(repo);
    const std::string id(64, 'a');
    const std::string id2(64, 'b');

    // Kiểm tra lưu mới, trùng hoàn toàn, xung đột nội dung và giả lập lỗi I/O
    CHECK(svc.save(id, "{\"x\":1}") == SaveStatus::Saved);
    CHECK(svc.save(id, "{\"x\":1}") == SaveStatus::AlreadySaved);
    CHECK(svc.save(id, "{\"x\":2}") == SaveStatus::IdConflict);
    repo.failNextSave = true;
    CHECK(svc.save(id2, "{}") == SaveStatus::SaveFailed);
    CHECK_EQ(repo.count(), std::size_t{1});
    CHECK_THROWS(svc.save("ABC", "{}"), InvalidInput);
}

// Kiểm tra T07/T63: JsonRouteRepository ghi bền vững, bỏ dòng hỏng và trả SaveFailed khi thư mục không tồn tại.
TEST("N5", "T07/T63 JsonRouteRepository: mo lai doc dung, bo dong hong") {
    const std::string path = "sr_test_history.jsonl";

    // Dọn tệp lịch sử và tệp khóa sau khi chạy xong
    struct Cleanup {
        std::string p;
        ~Cleanup() {
            for (auto s : {p, p + ".lock"}) {
                std::remove(s.c_str());
            }
        }
    } cleanup{path};

    std::remove(path.c_str());
    const std::string id1(64, '1');
    const std::string id2(64, '2');

    // Ghi 2 bản ghi mới và 1 bản ghi trùng
    {
        JsonRouteRepository repo(path);
        CHECK(repo.save({id1, "2026-12-15T03:00:00Z", "{\"a\":1}"}) == SaveStatus::Saved);
        CHECK(repo.save({id2, "2026-12-15T03:00:01Z", "{\"a\":2}"}) == SaveStatus::Saved);
        CHECK(repo.save({id1, "2026-12-15T03:00:02Z", "{\"a\":1}"}) == SaveStatus::AlreadySaved);
    }

    // Chèn thêm 1 dòng JSON hỏng rồi mở lại để kiểm tra khả năng bỏ qua dòng hỏng
    {
        std::ofstream(path, std::ios::app) << "{khong phai json\n";
    }
    JsonRouteRepository again(path);
    CHECK_EQ(again.count(), std::size_t{2});
    CHECK_EQ(again.corruptLines(), std::size_t{1});
    CHECK(again.loadAll()[1].payload == "{\"a\":2}");

    // Đường dẫn thư mục không tồn tại phải trả SaveFailed (không ném ngoại lệ)
    JsonRouteRepository badDir("khong_ton_tai/x/history.jsonl");
    CHECK(badDir.save({id1, "2026-12-15T03:00:00Z", "{}"}) == SaveStatus::SaveFailed);
}

// Kiểm tra FileLock lấy và nhả khóa tuần tự nhiều lần qua RAII.
TEST("N5", "FileLock: lay va nha khoa nhieu lan") {
    const std::string p = "sr_test.lock";

    // Dọn tệp khóa tạm sau test
    struct Cleanup {
        std::string p;
        ~Cleanup() {
            std::remove(p.c_str());
        }
    } cleanup{p};

    {
        FileLock a(p);
    }
    {
        FileLock b(p);
    }
}

// --- Nhóm test N6 ---

// Kiểm tra công thức Haversine: chuẩn 1 độ vĩ, tính đối xứng, khoảng cách 0 và isNear.
TEST("N6", "Haversine: 1 do vi = 111195 m, doi xung, 0 khi trung") {
    requireHaversine();
    CHECK_NEAR(haversineMeters(Coordinates(0, 0), Coordinates(1, 0)), kMetersPerDegLat, 0.5);
    Coordinates a(10.7769, 106.6953);
    Coordinates b(10.7725, 106.6980);
    CHECK_NEAR(haversineMeters(a, b), haversineMeters(b, a), 1e-9);
    CHECK_EQ(haversineMeters(a, a), 0.0);
    CHECK(Coordinates(0, 0).isNear(Coordinates(0.00001, 0), 2.0));
}

// Kiểm tra T36: 3 chính sách chấm điểm thuộc (0, 1], biên thiếu giá và lượng tử hóa quantize.
TEST("N6", "T36 ba policy trong (0,1], quantize") {
    RatingPolicy r;
    CostPolicy c;
    BalancedPolicy b;

    // Kiểm tra mọi policy cho điểm hữu hạn nằm trong (0, 1] trên các điểm biên
    for (const ScoringPolicy* p : std::vector<const ScoringPolicy*>{&r, &c, &b}) {
        for (const Place& x : {mk("A", F, 10, kAllDay, flat(0), 0.0),
                               mk("B", F, 10, kAllDay, flat(9000000000000LL), std::nullopt),
                               mk("C", F, 10, kAllDay, flat(50000), 5.0)}) {
            double s = p->score(x);
            CHECK(std::isfinite(s) && s > 0 && s <= 1);
        }
    }

    // Kiểm tra giá trị cụ thể từng policy, lỗi thiếu giá và hàm quantize
    CHECK_EQ(r.score(mk("A", F, 10, kAllDay, flat(0), std::nullopt)), 0.05);
    CHECK_EQ(c.score(mk("A", F, 10, kAllDay, flat(0))), 1.0);
    CHECK_EQ(b.score(mk("A", F, 10, kAllDay, flat(50000), 5.0)), 0.75);
    CHECK_THROWS(c.score(mk("U", F, 10, kAllDay, std::nullopt)), InvalidInput);
    CHECK_EQ(quantize(0.8), 800000LL);
    CHECK_EQ(quantize(1e-9), 1LL);
    CHECK_THROWS(quantize(0.0), InvalidInput);
    CHECK_THROWS(quantize(1.1), InvalidInput);
    CHECK_EQ(makePolicy(PolicyKind::Cost)->name(), std::string("COST"));
}

// Kiểm tra bộ lọc ứng viên giữ đúng thứ tự đầu vào và gắn đúng mã lý do loại.
TEST("N6", "Filter: thu tu ly do va giu thu tu dau vao") {
    requireHaversine();

    // Tạo 4 địa điểm bị loại theo 4 lý do và 1 địa điểm đạt chuẩn
    const double km2 = 2000.0 / kMetersPerDegLat;
    Place farP = mk("Far", F, 10, kAllDay, flat(1), 5.0, Hours::Current, Coordinates(10.77 + km2, 106.69));
    Place noRate = mk("NoRate", F, 10, kAllDay, flat(1), std::nullopt);
    Place low = mk("Low", F, 10, kAllDay, flat(1), 3.9);
    Place shop = mk("Shop", tagBit(Tag::Shopping), 10, kAllDay, flat(1), 4.5);
    Place good = mk("Good", F, 10, kAllDay, flat(1), 4.0);

    // Chạy lọc và xác nhận danh sách giữ/loại cùng thứ tự lý do
    RequestFields f = baseFields();
    f.maxDistanceKm = 1.0;
    f.minRating = 4.0;
    f.required = F;
    FilterResult r = filterCandidates(Request(f), {&farP, &noRate, &low, &shop, &good});
    CHECK(r.kept.size() == 1 && r.kept[0] == &good);
    CHECK(r.rejected.size() == 4);
    CHECK(r.rejected[0].second == FilterReason::TooFar && r.rejected[1].second == FilterReason::RatingMissing);
    CHECK(r.rejected[2].second == FilterReason::RatingTooLow && r.rejected[3].second == FilterReason::Irrelevant);
}

// Kiểm tra hàm chặn trên upperBound và Greedy kịch bản T17 chọn điểm A.
TEST("N6", "upperBound va Greedy T17 chon A") {
    // Kiểm tra tính toán cận trên theo số bước còn lại
    CHECK_EQ(upperBound(100, {5, 9, 1}, 2), 114LL);
    CHECK_EQ(upperBound(100, {5, 9, 1}, 0), 100LL);
    CHECK_EQ(upperBound(100, {5, 9, 1}, 7), 115LL);

    // Dựng bộ ứng viên A, B, C cùng điểm lượng tử q và ma trận 2 phút
    std::vector<Place> ps{mk("A", C, 28, kAllDay, flat(10000), 5.0),
                          mk("B", C, 25, kAllDay, flat(10000), 4.0),
                          mk("C", C, 25, kAllDay, flat(10000), 4.0)};
    std::vector<const Place*> cands{&ps[0], &ps[1], &ps[2]};
    std::vector<long long> q{1000000, 800000, 800000};
    MatrixProvider m;
    for (const char* a : {"START", "A", "B", "C"}) {
        for (const char* b : {"A", "B", "C"}) {
            if (std::string(a) != b) {
                m.put(a, b, Travel::available(2));
            }
        }
    }

    // Chạy Greedy và xác thực phương án chọn A (30 phút)
    RequestFields f = baseFields();
    f.timeMinutes = 55;
    f.maxStops = 2;
    f.policy = PolicyKind::Rating;
    Request r(f);
    auto g = greedy(SearchContext{r, cands, q, m, PolicyKind::Rating});
    CHECK(g.has_value() && g->key.ids == std::vector<std::string>{"A"} && g->key.totalMin == 30);
}

// --- Điểm vào chương trình ---

// Khởi chạy toàn bộ ca kiểm thử hợp đồng đã đăng ký.
int main(int argc, char** argv) {
    return tk::runAll(argc, argv);
}

// --- Bổ sung kiểm thử V2.3.1 (N4, N5) ---

// Kiểm tra nới khung giờ bữa ăn vẫn giữ đủ hai yêu cầu gán bữa riêng biệt.
TEST("N4", "V231 relaxed meal hours preserve two assignments") {
    auto f = baseFields();
    f.maxStops = 2;
    f.meals = {{"LUNCH", Tag::Food, {660, 840}}, {"DINNER", Tag::Food, {1080, 1200}}};

    // Nới khung giờ bữa ăn và kiểm tra thông tin 2 bữa được bảo toàn
    const auto relaxed = Request(f).withoutMealWindows();
    CHECK(relaxed.meals().size() == 2 && relaxed.meals()[1].meal == "DINNER");
    CHECK(relaxed.meals()[0].window.open == 0 && relaxed.meals()[1].window.close > 1440);

    // Gán mới 1 bữa thì covers() phải trả false vì vẫn thiếu bữa thứ hai
    Route r(relaxed);
    CHECK(r.tryAddStop(mk("A", F, 10, kAllDay), 0, &relaxed.meals()[0]));
    CHECK(!r.covers(0, relaxed.meals()));
}

// Kiểm tra chế độ chẩn đoán CLOSED chỉ nới giờ mở cửa trên bản Route chẩn đoán.
TEST("N5", "V231 closed diagnosis alone does not change normal route") {
    Request req(baseFields());
    auto p = mk("A", F, 10, Windows{});

    // Route thường từ chối Closed; bản diagnoseOpeningHours chấp nhận mà không ảnh hưởng Route thường
    CHECK(Route(req).evaluate(p, 0).reason == Reason::Closed);
    CHECK(Route::diagnoseOpeningHours(req).canAdd(p, 0));
    CHECK(!Route(req).canAdd(p, 0));
}
