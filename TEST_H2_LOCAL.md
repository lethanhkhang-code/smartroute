# SmartRoute V2.5 – kiểm thử H2 cục bộ

Bản thử chạy tại http://127.0.0.1:8002/. Chạy START_H2_LOCAL.bat khi cần mở lại. Bản này đọc biến cấu hình từ bản demo cùng máy và dùng kho lịch riêng. Khi máy chủ khởi động lại, lịch đã lưu vẫn ở kho riêng, phiên chat và bản nháp chưa lưu có thể mất.

## Phạm vi

Các thay đổi H2 nằm trong gateway/activities.py, app.py, llm.py, maps.py và manual.py. Phần nạp chặng bổ sung trong manual.py áp dụng cho bản sao lịch H2. Đối chiếu theo byte với Release25 cho 106 tệp core và 2 tệp bridge, cùng 7 tệp web đối chiếu bản demo đang dùng. Tất cả khớp trước khi mở máy chủ thử nghiệm.

## Kiểm thử

| Nhóm | Kết quả |
|---|---|
| CMake Release SR_H2=OFF | CTest 22/22 |
| CMake Release SR_H2=ON | CTest 28/28 |
| Chrome, khóa trống, kho tạm | Đạt khi tắt và bật H2, gồm chỉnh sửa, lưu, lỗi kết nối và chuyển H2 sang H1 khi bật H2 |
| tests/h2_scenarios.py | 44 kiểm tra đạt. API bên ngoài được mô phỏng, bộ lập lịch C++ chạy thật |
| Chat qua HTTP, cổng 8002 | 6 lượt trả HTTP 200, gồm 1 câu hỏi bổ sung, 1 lần xem lại, 4 lần lập hoặc cập nhật lịch |

## Lần chạy với dịch vụ thật

- Xe máy từ ngã tư Thủ Đức, 6 giờ và 500.000đ. Fafilm Cinema ở 6 Thái Văn Lung → Quán ăn Bác Hiền → Công viên Bến Thành. Tổng 287 phút. Một chặng thiếu số mét đường bộ, nên chi phí nhiên liệu chưa đủ dữ liệu.
- Đổi quán ăn sang Lẩu Bò Quang Khải, giữ rạp và công viên. Tổng 337 phút. Hỏi xem lại nhận cùng plan_id.
- Câu hỏi chung về đi chơi nhận yêu cầu bổ sung điểm xuất phát. Sau khi bổ sung dữ liệu, tuyến đi bộ từ Dinh Độc Lập qua The Old Compass đến Phố đi bộ Nguyễn Huệ mất 123 phút gồm thời gian ghé. Hai chặng dài 927 và 491 m.
- Ô tô từ chợ Bến Thành qua Bảo tàng Thành phố đến Quán ăn Bảy Vạn. Tổng 170 phút.

## Giả định và giới hạn

- Goong hỗ trợ tra cứu địa điểm và chặng xe máy. TomTom hỗ trợ đi bộ và ô tô. Ma trận dùng thời điểm khởi hành chung. Khi thiếu dữ liệu, Gateway có thể dùng ước tính tốc độ và trả cảnh báo. Chế độ ô tô có thể dùng Goong khi TomTom không trả đủ dữ liệu.
- Tối đa 12 ứng viên cho tìm kiếm trực tuyến, mặc định 15 km theo khoảng cách địa lý từ nơi xuất phát. Hợp đồng đầu vào mẫu vẫn cho phép 15 ứng viên.
- Giá theo loại cho từng người. Phí gửi xe mặc định một xe máy 5.000đ hoặc ô tô 20.000đ mỗi lần ghé. Cộng 4 hoặc 7 phút gửi xe vào chặng đến. Nhiên liệu tính 600đ/km hoặc 2.000đ/km khi đủ khoảng cách. Phần dự phòng 10% và chi phí đi lại là tư vấn riêng, không nằm trong tổng chi phí điểm ghé mà Core dùng để quyết định lịch.
- Khi có dữ liệu giờ dạng periods, chương trình đọc theo ngày và xử lý qua đêm. Nếu thiếu dùng 08:00–22:00 kèm cảnh báo. Chưa tích hợp suất chiếu. Chưa có bảng giá xác minh tại từng cơ sở. Gateway có thể đọc core/data/h2_prices.json theo mã Goong với min, expected, max, source VERIFIED và checked_on trong 90 ngày. Không dùng giá ước tính để xác nhận ngân sách nghiêm ngặt.
- Cảnh báo Open-Meteo cho lịch ngoài trời quanh TP.HCM khi dự báo mưa từ 60%. Dữ liệu cấp thành phố. Ngưỡng được kiểm thử bằng dữ liệu mô phỏng.
- Sở thích và yêu cầu chỉnh sửa có hiệu lực trong phiên. Khi xem lại qua chat, máy chủ dùng phương án chính gần nhất mà nó đã trả. Thao tác đổi phương án trên giao diện chưa gửi lựa chọn đó về phiên chat.
