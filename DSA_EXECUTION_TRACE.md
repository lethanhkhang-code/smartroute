# Đường chạy có đo trong phiên Chrome

Đo trên bản sao biên dịch MSVC Release với hàm đếm ghi ở đầu hàm hoặc ngay trước lời gọi. Chạy tests/web_final.py ON trên kho trống. Tệp đo ở bản sao riêng. Các số là tổng toàn kịch bản, gồm tạo mẫu, thao tác thật, xác nhận lặp và mở lại. Một yêu cầu HTTP có thể tạo nhiều lệnh JSONL. Đây là bằng chứng về thực thi, không dùng làm benchmark.

Đường chung từ web/editor.js qua send → api trong web/app.js → POST /api/v1/manual → RequestHandler.do_POST trong gateway/app.py → manual.dispatch dưới RLock → exchange → manual_cli đọc stdin → Session::handle trong core/src/Session.cpp → phản hồi JSON theo dòng → Gateway → render hoặc search.

| Chủ | Cấu trúc hoặc lớp | Lời gọi và chức năng Web | Bằng chứng | Mức |
|---|---|---|---|---|
| N1 | Session | tạo, chỉnh, đọc trạng thái | 147 handle | USED |
| N1 | Planner | btn-sample → plan → Gateway.plan → compute → run_plan → Planner::plan | 4 lần, chọn phương án thứ 2 có ID khác | USED |
| N2 | HashMap | Tra theo mã → place.get → SessionPlaces::find → IndexedCatalog::find → byId.find | 434 lần tìm trong catalog, 847 lượt vào overload find trên các bảng | USED |
| N2 | LoadedLegs | fill → legs.missing, upsert → ScheduleValidator → LoadedLegs::get → rows_.find | 380 get, thay đổi chặng làm đổi giờ đến | USED |
| N2 | Merge Sort | catalog.demo/load → IndexedCatalog::restore → byLat.build → sr::mergeSort | 3 lần tại điểm gọi | USED |
| N3 | chỉ mục vùng | tìm và quản trị → place.top/range → filterPlaces → SessionPlaces::range → IndexedCatalog::range → SortedPlaceIndex::range → lower và upper → lọc kinh độ | 15 range, 15 lower, 15 upper. Kiểm vùng cũ và mới trên Web | USED |
| N4 | IndexedCatalog | change → place.update → CatalogAdmin::update → stageUpdate → commit → render và managePage | 25 lần đẩy slot khi dựng danh mục, test ghi lỗi và gỡ ID ở Core | USED |
| N5 | DynamicArray | slots của N4, keys của N3, data_ của Stack | các slot trên, 7 lượt vào erase gồm cả thao tác ngoài Stack. N3 n3_range kiểm thứ tự | USED |
| N5 | Stack | undo/redo → Session → ItineraryEditor::undo/redo → restore → top, push vào stack kia, pop → DynamicArray::erase → JSON → render | Undo 5, Redo 1, pop 6, push 28 gồm cả edit thử. Web kiểm nội dung trước/sau | USED |
| N5 | ManualStore | saveTrip → draft.save → ManualStore::save → FileLock → so revision, ghi hoặc nhận diện trùng → draft.list/open | 4 lượt vào save gồm một lần gửi lại. Cả hai hướng mở được | USED |
| N6 | BoundedHeap | Thêm/Thay → search → place.top hoặc alternatives → topPlaces → offer | 100 lượt offer. Đối chứng sort ở audit_cases | USED |
| N6 | ReplacementFinder | alternatives → listTop → topPlaces → previews → check trên bản sao. Gateway bổ sung chặng và hỏi lại khi có dữ liệu mới | 4 lượt listTop. Kiểm 8 trường hợp ở Core | USED |
| N6 | ScheduleValidator | check sau edit và trong previews | 113 lần, kiểm giờ đến, giá, xung đột | USED |
| N6 | Greedy và upperBound | Planner → runBranchAndBound → greedy, cận điểm khi chính sách cho phép | 4 lần gọi greedy trong Chrome. COST bỏ cận điểm. Một lệnh CLI BALANCED với 5 điểm food giống nhau, chặng 2 phút, 1–4 điểm, ngân sách 900000 cho 86 lượt upperBound | USED ở Core, PARTIAL trên Web |
| N2/N3 | GraphTravelProvider, Dijkstra, MinHeap | H2 khi cần đường đi, IT04/IT06 và kiểm tra Gateway offline | Có kiểm thử ngoài luồng Chrome dùng ma trận | PARTIAL |
| N1 | Trie, Gemini | suggest và parse/chat H2 | Gateway dùng dữ liệu thử hoặc mock, khóa thật chưa thử | PARTIAL |

UNUSED trong kịch bản Web mới có đường tương thích /draft, /save và nhật ký H2 riêng. Gateway checks vẫn gọi chúng. Không thấy BYPASSED ở MC1, MC2, R2. Chưa có bằng chứng trực tuyến cho gợi ý địa chỉ thật. Từ điển Python giữ phương án, ghép ID với tọa độ để lấy chặng. H1 đọc bookmark từ SQLite rồi tìm trong catalog qua C++. Việc xếp thứ tự tối đa k lựa chọn sau heap dùng chèn trong Validation.cpp. Đó là thứ tự trình bày của tập đã chọn.

Xem tests/audit_cases.py và tests/web_final.py để tái hiện hành vi. Bản phân phối đã bỏ bộ đếm.
