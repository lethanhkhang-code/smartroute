# Ma trận yêu cầu, triển khai và bằng chứng

Mỗi dòng chỉ ghi phần có bằng chứng. Chi tiết đầu vào và giới hạn xem TEST_REPORT_FINAL.md. Mã M trong M_cases.csv là ca thiết kế. Không suy ra đã nghiệm thu riêng toàn bộ M01–M113 từ CTest.

| Yêu cầu | Module | Đường thao tác | Bằng chứng |
|---|---|---|---|
| 1–3 bảo toàn | Bản sao N1 và CMake | Thư mục riêng | Baseline, INTEGRATION_REPORT |
| 4 lối vào | index.html, editor.js, app.py | Trang chủ, hai lựa chọn và thư viện | web_final ON/OFF |
| 5.1 Trip | Types, Session | Form tạo và cập nhật | web_final, manual_final |
| 5.2 tìm tên, vùng, tag và giá | TextNormalizer, PlaceQuery, SortedPlaceIndex, BoundedHeap | Thêm điểm, chọn loại, Top 5/10 | web_final tìm không dấu, n3_range, top. Vùng bản đồ thật NOT RUN |
| 5.3 chỉnh điểm | ItineraryEditor | Nút trên từng điểm và sửa chuyến | manual_final, manual_demo, n5_store, web_final |
| 5.4 kiểm tra | ScheduleValidator | Tổng quan và từng dòng | manual_final, business_N6 |
| 5.5 chặng | LoadedLegs, Gateway.fill | Nhập chặng hoặc mô phỏng | manual_final, web_final. API thật NOT RUN |
| 6 thay thế | ReplacementFinder, alternatives | Thay thế ở H1 và trên phương án H2 | manual_demo, n5_import, web_final. Kiểm vị trí đầu, giữa, cuối bằng Core |
| 7 Undo/Redo | Session, Stack, gateway/manual.py | Hai nút, F5 | manual_final và web_final |
| 8 đề xuất | Planner, GraphTravelProvider, Scoring, Route | Lịch mẫu, chỉnh, thay thế và lưu | oracle, gateway, integration, Chrome. AI thật NOT RUN |
| 9.1 lỗi chặng | Planner | Lý do FALLBACK của H2 | oracle.py |
| 9.2 giữ chặng | LoadedLegs, Session | Đổi thông tin chuyến | manual_final |
| 9.3–9.4 kiểu và lệnh | Session, JsonIO | Form gửi JSON, thư viện | manual_final, manual_demo, gateway. legs.clear thuộc API |
| 9.5 khung bữa | import_plan, origin | Ghi chú khi chuyển từ H2 | gateway, web_final |
| 10 lưu | ManualStore, FileLock | Xác nhận lưu, mở, đổi tên, sao chép, xóa | n5_store, concurrent.ps1, gateway, web_final. Kiểm đúng nội dung tệp qua Core |
| 11–12 MC1, MC2, R1–R3 | SYLLABUS_CHECK | Tìm, thêm, sửa lịch và kiểm | n2_manual, n3_range, manual_final, bench_final. Sửa tọa độ qua Quản lý danh mục, kiểm lại ID và vùng trên Chrome |
| 13 OOP | IPlaces, ILegs, Editor, FileLock | Dùng chung hai hướng | n5_array, n5_import, ASan |
| 14 responsive | manual.css, style.css | Trang chủ và tìm kiếm | web_final, kiểm độ rộng, chưa kiểm mọi màn hình |
| 15 QA | tests, core/tests | Script riêng | TEST_REPORT_FINAL và BENCHMARK_FINAL |
| 16–20 bàn giao | CMake, tài liệu, ZIP | Giải nén, build theo README | Bản cục bộ, không tự cập nhật Drive |

## Phần cần kiểm thêm

- Kiểm tra tích hợp bản đồ thật, bookmark trực tuyến, vùng bản đồ thay đổi trong khi chờ kết quả, thời hạn và quyền lưu dữ liệu. Không dùng kết quả offline để xác nhận dịch vụ ngoài.
- Danh mục người dùng và lịch là dữ liệu riêng. Khi di chuyển môi trường cần giữ cả kho. Không có cơ chế hợp nhất hai phiên chỉnh đồng thời. Khi phiên CLI chết cần mở lại bản lưu.
- Đối chiếu quyền tác giả, hồ sơ cá nhân, D1/D2 và các ca chưa chạy riêng trước khi nộp.
