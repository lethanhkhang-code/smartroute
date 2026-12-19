# Kiểm định SmartRoute V2.5

## Quyết định bàn giao

**Đủ điều kiện demo cục bộ theo kịch bản đã chạy và bàn giao nội bộ để nhóm duyệt.** H1 chạy riêng khi SR_H2=OFF. H2 dùng lịch mẫu đã có nhiều lựa chọn. Chưa xác minh dịch vụ thật, hồ sơ cá nhân và khả năng từng thành viên tự giải thích mã. Bản kiểm định cục bộ không thay thế quyết định nghiệm thu của giảng viên.

Phạm vi dựa trên ZIP Integrated có SHA-256 87467ba1e1c9deb6532a395b6a8c4e720a9ca6156683142a60c40d02b360e7d7, bản sao nguồn N1 trước tích hợp, Master Prompt và tài liệu nhóm. Đối chiếu theo bản đã lưu cục bộ của thiết kế, phân công, giáo trình và trang Kmin. Không xác nhận thay đổi mới trên Drive sau lần lấy nguồn. Trọng tâm review thủ công là module do nhóm viết và các đường tích hợp. Thư viện vendor không được kiểm toán từng dòng.

## Ma trận bằng chứng

| Yêu cầu | Tệp | Hàm/lớp | Đường Web | Thuật toán | Test | Trạng thái | Giới hạn |
|---|---|---|---|---|---|---|---|
| Hai hướng | web/index.html, editor.js | setup, enterPlan | Trang chủ | chọn chế độ | web_final | PASS | H2 cần bản ON |
| Điều phối N1 | gateway/manual.py, Session.cpp | dispatch, handle | thao tác → manual | JSONL tuần tự | gateway_restart | PASS | một phiên |
| MC1 N2 | IndexedCatalog.cpp, HashMap.tpp | find | quản lý → tra mã | băm | audit_cases, Chrome | PASS | xấu nhất tuyến tính |
| MC2 N2/N3 | SortedPlaceIndex.cpp, Sorting.h | build, lower, upper | tra vùng | Merge Sort, Binary Search | n3_range, Chrome | PASS | vùng tiles thật chưa chạy |
| MC2 N6 | BoundedHeap.cpp | topPlaces, offer | tìm Top 5/10 | heap giới hạn | audit_cases, top | PASS | k=1 ở Core |
| R1 N4 | CatalogAdmin.cpp, IndexedCatalog.cpp | stageUpdate, commit | quản lý → tọa độ | đồng bộ hai chỉ mục | Chrome, audit_cases | PASS | ghi thất bại thử tại Core |
| R2 N5 | Editor.cpp, Stack.h | restore | hoàn tác, làm lại | LIFO | web_final, n5_array | PASS | mất lịch sử khi đóng phiên |
| R3 N6 | Validation.cpp | check | Kiểm tra | duyệt tuần tự | manual_final | PASS | cần đủ chặng |
| Thay điểm | Validation.cpp | listTop, previews | cả hai → thay | Top-K rồi thử trên bản sao | audit_cases, Chrome | PASS | H2 mẫu |
| Đề xuất | Planner.cpp, Scoring.cpp | plan, score | Gợi ý → Lịch mẫu | Greedy và cận | oracle, Chrome | PASS | 5 ứng viên trong bộ ngẫu nhiên |
| Đường đi | Algorithms.cpp, GraphTravelProvider.cpp | dijkstra | H2 chọn nguồn | MinHeap | IT04/06 | PARTIAL | kiểm Core, chưa đo bản đồ thật |
| Lưu | ManualStore.cpp | save | xác nhận lưu | khóa và revision | concurrent, restart | PASS | chưa thử mất điện |
| AI và Maps | gateway/llm.py, maps.py | parse_request, distance_matrix | chat | nhà cung cấp | gateway_checks | NOT RUN thật | chỉ mock |

## Lỗi đã sửa và phần tồn tại

Bổ sung quản trị R1 và kéo thả, mở lựa chọn mẫu H2, chuyển ứng viên dự phòng sang phiên, phục hồi đúng chặng mẫu, xử lý windows null, kiểm soát truy vấn vùng, bổ sung timeout và giảm kiểm tra lặp. [Báo cáo lỗi](BUG_REPORT.md) ghi vị trí, tái hiện, trước và sau. Còn chi phí cập nhật lớn, Session dài, hạn chế thời gian dịch vụ và các cảnh báo MSVC nêu trong báo cáo. Chưa phát hiện P0/P1 tái hiện được trong bộ cuối. Không suy ra mọi M01–M113 đều đạt.

## Theo thành viên

| Chủ | DSA thực chạy | OOP và điểm vấn đáp |
|---|---|---|
| N1 | Session, Planner, điều phối | Trách nhiệm dispatcher, vòng đời tiến trình, kết quả đến muộn |
| N2 | HashMap, Merge Sort, LoadedLegs | Quyền sở hữu node, copy, hủy, băm khóa chặng |
| N3 | Hai biên và chỉ mục. Graph thuộc H2 | Slot, con trỏ mượn, provider đa hình |
| N4 | Tra ID và vùng sau cập nhật | Bất biến Place, sao chép State, commit |
| N5 | DynamicArray, hai Stack, lưu | Deep copy, move, khóa và xử lý ngoại lệ |
| N6 | Heap, validator, preview, greedy | Strategy điểm và tham chiếu interface, hòa hạng |

H1 chọn lịch thủ công và chỉ dùng phút có hướng từ bảng chặng. Thuật toán đồ thị, tìm kiếm tối ưu và AI thuộc H2. Xem [trace có số đo](DSA_EXECUTION_TRACE.md), [OOP](OOP_REVIEW.md) và [đối chiếu chương học](SYLLABUS_CHECK.md). Khi vấn đáp cần tự trace ID sau thay tọa độ, snapshot của hai stack, điều kiện loại ứng viên, cận riêng COST và trường hợp thiếu giá.

## QA và điều kiện trước nộp

Release OFF 22/22, ON 28/28, Debug ON 28/28. ASan 10/10. Oracle 400 bộ × 2 thứ tự, 0 sai khác. Xem [QA](TEST_REPORT_FINAL.md), [Web](WEB_TEST_REPORT.md) và [benchmark](BENCHMARK_FINAL.csv). Trước nộp, nhóm cần kiểm tra dịch vụ nếu định biểu diễn trực tuyến, đối chiếu hồ sơ phân công, ghi nhận sử dụng AI, tự chạy demo và giải thích các module chéo. Sử dụng demo có nhãn mô phỏng khi trình bày ngoại tuyến.
