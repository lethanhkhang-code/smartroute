# Kiểm thử Web

Chrome headless điều khiển bằng Playwright, HTTP localhost, Gateway và binary C++ thật. Dữ liệu mẫu và kho tạm. Kịch bản chạy từ tests/web_final.py. Tắt khóa mạng. H1 OFF dùng thư mục build thiếu binary H2.

| Ca | Kết quả | Bằng chứng và giới hạn |
|---|---|---|
| A | PASS | Tạo H1, tìm bep moc, chọn Top 5 ba lần, thấy vượt 140000 đồng. MOVE bằng nút và kéo thả, giá, xóa, Undo, thay, Redo, lưu, F5 và mở lại. So ID trên dữ liệu sơ đồ với danh sách |
| B | PASS mẫu | Chọn next, plan_id thay đổi, thay điểm, chỉnh 25 phút, lưu, mở từ thư viện. So toàn bộ report trước và sau |
| C | PASS cục bộ | Tạo điểm rating 4.5, tra mã, sửa vĩ độ 11.1, kiểm vùng bắc 11 rồi biên 11.1. Kiểm dữ liệu bản đồ. Nhập 17 phút và khởi động lại CLI. Không gọi places, suggest, plan, chat, parse trong lượt A |
| D | PASS theo tầng | Trình duyệt kiểm form ngân sách âm, 0 người, bấm lưu hai lần, retry revision 0, 503, giả lập mạng chậm và timeout tăng tốc. CLI và Gateway kiểm phút thập phân, giờ sai, trùng, 20/21 điểm và thiếu chặng |
| E | PASS giới hạn | Kiểm tràn ngang và kích thước hộp thời lượng ở 1366×768, 1920×1080, 768×1024 và 390×844. Thao tác click thực, so trạng thái và theo dõi console. 503 do test tạo đã được loại khỏi bộ đếm lỗi |

Các thao tác sửa giá và giờ trong màn hình quản trị, gỡ điểm, đổi tên, nhân bản, xóa lịch chưa được chạy hết trên trình duyệt. Thao tác tệp có test C++ riêng. Chưa kiểm từng pixel, mọi nút ở mọi khổ, màn hình cảm ứng vật lý hoặc sự kiện trên Goong thật. Chạy ngoại tuyến dùng khóa trống và fixture, không ngắt mạng của máy. Lỗi dịch vụ được mô phỏng tại biên. Thời hạn fetch cho manual 30 giây, API khác 90 giây. Test thay đồng hồ 30 giây bằng 15 ms với phản hồi chậm.
