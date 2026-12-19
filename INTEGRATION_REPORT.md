# Phạm vi và trách nhiệm tích hợp

Bản làm việc riêng dựa trên bản sao N1 trong recheck21/src. Đã đối chiếu 144 đường dẫn và kích thước với [thư mục N1](https://drive.google.com/drive/folders/1aeRubUzoAYmFzP8oT9zuLGcRR3Ck6HTG). Đây là kiểm kê theo đường dẫn và kích thước, chưa xác nhận hash từng tệp từ Drive. Đối chiếu khung V2.5 và tài liệu thiết kế trong [thư mục nhóm](https://drive.google.com/drive/folders/1Jo2dk-_Z54j3ErOyu7nF0lfHR56FLhy6). Các đường dẫn h1, h2 và shared cũ được quy về core, gateway và web của N1.

## Tệp thay đổi hoặc bổ sung so với bản sao nguồn

- **N1** điều phối. CMakeLists.txt, core/cli/manual.cpp, core/include/sr/Utf8Args.h, core/include/sr/manual/Session.h, core/src/{Session,Planner,JsonIO,main}.cpp, gateway/{app,manual}.py, web/{index.html,app.js,editor.js,manual.css}. Mục tiêu là chạy độc lập, chuẩn hóa JSON, đường dẫn Unicode, chẩn đoán, phiên và giao diện. API bổ sung có mô tả trong CONTRACT.md.
- **N2** chặng. core/include/sr/manual/LoadedLegs.h và core/src/LoadedLegs.cpp thêm invalidate theo ID. Không sửa HashMap, Sorting, Graph, GraphIO hay Snapper. Thêm tests/{n2_manual.cpp,n2_graph.cpp,N2CsvFiles.h} lấy từ bài kiểm tra N2.
- **N3** giữ nguyên mã sản phẩm. Thêm tests/n3_range.cpp kiểm biên bằng nhau, thứ tự, chèn và gỡ. H2 tiếp tục dùng Algorithms.cpp và MinHeap.
- **N4** giữ nguyên mã sản phẩm. N1 gọi lại CatalogAdmin theo ngày, kiểm cập nhật, gỡ ID và lỗi không phá chỉ mục trong tests/manual_final.py. Thêm điểm cá nhân qua Web. Bản kiểm định có màn hình quản lý danh mục cá nhân gọi API. Xóa điểm khỏi lịch có nút riêng.
- **N5** core/include/sr/manual/{Editor,ManualStore}.h, core/src/N5Snapshot.h. Thêm truy vấn lịch sử và trường origin tùy chọn. Tệp v1 không có origin vẫn đọc được. tests/n5/{array.cpp,store.cpp,integration.cpp,history.cpp,isolated.cmake,concurrent.ps1} dùng lại kiểm thử cá nhân, điều chỉnh include và CMake.
- **N6** giữ nguyên mã sản phẩm. BoundedHeap, ScheduleValidator, ReplacementFinder và scoring được nối với Web hoặc kiểm qua oracle. Giữ kết quả xung đột để so sánh.
- **Chung** .env.example, .gitignore, .gitattributes, tests/{bench_final.cpp,manual_final.py,oracle.py,web_final.py}, tests/manual/{catalog.json,README.md}, README.md, AGENTS.md, CONTRACT.md, docs/DIAGRAMS.md, CHANGELOG_FIX.md, TEST_REPORT_FINAL.md, BENCHMARK_FINAL.csv, SYLLABUS_CHECK.md, INTEGRATION_REPORT.md, DEMO_GUIDE.md, REQUIREMENT_TRACEABILITY.md.

## Lưu ý cho trưởng nhóm

Dùng nguyên thư mục sau giải nén và build mới. Không trộn binary cũ. Không chạy hai Gateway trên cùng kho khi demo. Không ghi đè danh mục, lịch và nhật ký cá nhân. Kiểm tra trên bản sao trước khi đọc dữ liệu đang dùng. Chọn phiên bản có H2 nếu cần cả hai hướng. Web phục vụ một người. Không mở cổng ra mạng công cộng.

Nguồn chia sẻ có tên tệp .env. Không đọc giá trị và không đưa tệp này vào bản phát hành. Chủ sở hữu nên kiểm tra quyền truy cập, loại tệp khỏi khu vực chia sẻ và đổi khóa nếu từng có khóa thật bị lộ. Tài liệu học, hồ sơ D1 và D2 không được chỉnh sửa hoặc phân phối lại. Không cập nhật Drive hay GitHub.

Đây là đánh giá chức năng. Việc quy tác giả hoặc tỷ lệ mã tự viết cần dựa vào lịch sử phát triển của từng người. Tài liệu thiết kế cũ và kết quả kiểm thử mới không thay thế nhật ký sử dụng AI của nhóm.

## Bổ sung ở bản Audited

N1 và N4 nối Quản lý danh mục trong web/index.html, editor.js, manual.css. Các tệp web/app.js và places.js kiểm chế độ bản đồ, timeout. gateway/app.py, manual.py và core/src/Session.cpp chuyển lựa chọn H2, giới hạn dữ liệu snapshot và tránh yêu cầu lặp. CMakeLists.txt thêm audit_cases. Cập nhật tests/oracle.py, web_final.py, thêm audit_cases.py và gateway_restart.py. Đọc FINAL_AUDIT.md cùng BUG_REPORT.md để biết phạm vi kiểm chứng.
