# Các phát hiện so với Final Integrated

Vị trí theo file và hàm để tránh thay đổi số dòng giữa bản gốc và bản sửa. Phần trước sửa gồm cả kiểm tra điều kiện trực tiếp trong code. Không tính các kết quả suy từ mã nguồn là chạy thực tế.

| Mức và vị trí | Cách tái hiện và tình trạng cũ | Sửa và kết quả sau sửa |
|---|---|---|
| P1 web/index.html, editor.js managePage | Tạo lịch cá nhân rồi tìm chức năng quản lý theo ID. Chỉ có API cho thao tác 08 trong thiết kế | Thêm Quản lý danh mục, tra ID, vùng, phân trang, tọa độ, giá, ca giờ và gỡ. Chrome PASS sửa, tra mã, loại khỏi vùng cũ, tìm đúng biên mới. Gỡ và khôi phục sau lỗi đạt ở Core |
| P1 gateway/app.py Gateway.sample và plan | Hai điểm bắt buộc duy nhất, nhánh sinh lựa chọn bỏ qua payload có places nên không thể chọn phương án khác | Bổ sung hai điểm mô phỏng và ma trận có hướng, cho sample qua cùng hàm compute. Chrome PASS chọn phương án thứ hai |
| P1 gateway/manual.py import_plan và Session.cpp draft.import/save | Lịch H2 trên kho cá nhân rỗng chỉ chuyển các điểm đã chọn, bộ lọc loại hết chúng | Chuyển ứng viên còn lại vào SessionPlaces tạm, giới hạn 20, kiểm ID. Khi lưu chỉ lấy điểm nhập đang chọn. Web mẫu PASS, nguồn trực tuyến thật UNVERIFIED |
| P1 Session.cpp draft.save | Chặng mô phỏng nhập từ H2 chỉ có trong RAM, mở lại có thể dùng công thức mẫu khác ma trận | Lưu chặng mô phỏng kèm đầu mút, phục hồi khi khớp tọa độ. Chrome so toàn report sau chỉnh, lưu và mở lại PASS |
| P1 Session.cpp validateFields | windows null cùng hours_source UNKNOWN bị kiểm như mảng bắt buộc | Cho phép null có điều kiện, giữ [] cho đóng cả ngày. audit_cases PASS |
| P1 web/places.js refreshRegion, app.js drawRouteCanvas và drawOnGoongMap | Bật vùng ở H2 rồi sang H1 có thể còn timer và marker gọi places. Chờ TOP trong lúc đổi vùng có thể hiện kết quả cũ | Hủy chế độ browse khi đổi hướng, dùng place.get cho điểm H1, kiểm lại bounds khi nhận kết quả. Chrome offline PASS, sự kiện bản đồ thật UNVERIFIED |
| P1 gateway/app.py finish | Khung giờ mặc định 08–22 của tìm kiếm mạng dễ bị hiểu là giờ xác thực | Thêm cảnh báo giả định trong phản hồi H2. Chưa kiểm nhà cung cấp thật |
| P2 web/app.js api | fetch thiếu hạn chờ, giữ pending nếu phản hồi treo | AbortController, báo cần đồng bộ khi quá hạn. Chrome PASS khi rút ngắn timer và giả lập 503 |
| P2 gateway/manual.py dispatch | alternatives và session.state bị hỏi lại khi fill không thêm chặng | fill trả cờ, chỉ đọc lại khi có cập nhật. Chrome, test cache và directed legs PASS |
| P2 editor.js render | Chỉ có nút di chuyển | Kéo thả dùng chung MOVE của C++, giữ nút trên điện thoại. Chrome PASS kéo đầu xuống cuối và Undo |
| P3 tài liệu tích hợp | Bảng cũ chỉ ghi R1 qua API, benchmark cũ và phạm vi một bữa | Cập nhật tài liệu, hai bữa và số đo mới |

## Tồn tại

- P2 Session::handle dài và có nhiều nhánh. Các bộ test đã bao phủ các đường chính. Việc tách hoàn toàn dispatcher có rủi ro đổi thứ tự kiểm trạng thái.
- P2 Khi hai cửa sổ cùng mở một phiên, có thể nhận STALE và cần tải lại. Mô hình triển khai là một người, một lịch hiện hành.
- P2 Kiểm tra chặng qua mạng vẫn tuần tự. Thời gian thực với dịch vụ ngoài chưa đo. Giờ của điểm do dịch vụ trả có thể chỉ là giả định.
- P3 MSVC báo C4267 trong core/cli/local_graph.cpp khi chuyển chỉ số. Đầu vào giới hạn 256 điểm. D9025 ở các target test do bật lại assert trong Release.
- Chưa kiểm từng dòng của 113 ca thiết kế, chưa xác minh lịch sử tự viết của mọi thành viên. Không phát hiện P0 đang tái hiện trong các đường đã chạy.
