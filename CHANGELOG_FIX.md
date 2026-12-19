# Những lỗi và thay đổi theo nhóm chức năng

| Trước khi tích hợp | Xử lý | Kiểm tra |
|---|---|---|
| Điểm vào Web thiên về gợi ý, H1 phụ thuộc khởi động H2 | web/index.html, editor.js, manual.css, app.js và CMake tách hai hướng. sr_auto chỉ có khi bật H2 | Chrome ON/OFF |
| Windows lỗi đường dẫn Unicode, IT02 và IT12 thất bại | Utf8Args.h, manual.cpp và main.cpp đọc đối số rộng và chuyển UTF-8 | integration và đường dẫn có dấu |
| Phiên Web không duy trì đúng hai stack khi chỉnh nhiều bước | gateway/manual.py giữ tiến trình CLI, đọc phản hồi theo thứ tự, có khóa và thời hạn. Editor.h truy vấn khả năng hoàn tác | manual_final và Chrome |
| SET_TRIP xóa cả chặng khi chỉ đổi tên hoặc ngân sách | Session.cpp so thuộc tính. LoadedLegs vô hiệu hóa theo đầu mút khi đổi tọa độ. Đổi phương tiện, ngày hoặc giờ thì xóa chặng phụ thuộc. Undo/Redo cũng áp dụng quy tắc này | manual_final |
| Giờ mở cửa theo sai ngày, mất chặng nhập tay sau khởi động lại | Chọn lại ngày danh mục. Chỉ khôi phục phút tự nhập nếu khớp hai tọa độ. Dữ liệu di chuyển từ dịch vụ không được chép vào danh sách chặng nhập tay | Chrome và manual_final |
| JSON số thực có thể bị cắt phần lẻ, thiếu lệnh và trạng thái trả về | Session.cpp kiểm kiểu trước khi áp dụng, JsonIO.cpp chặn số nguyên vượt miền. Bổ sung legs.clear, draft.remove, session.state và alias cũ | manual_demo, manual_final |
| Chẩn đoán chưa xét đủ cạnh giữa | Planner.cpp kiểm tra tập điểm có thể tới khi loại từng nhóm cạnh lỗi. Chỉ quy nguyên nhân khi chính tập lạc quan cũng không đủ. Giữ ưu tiên COST và kiểm giới hạn | oracle.py |
| Lẫn khung bữa với giờ mở, hai cách lưu, nguy cơ tạo mã mới khi thử lại | gateway/app.py, manual.py, Session.cpp, ManualStore.h và N5Snapshot.h. Giữ giờ thật và origin riêng, nhập trước khi sửa hoặc lưu. Kiểm ID, revision và yêu cầu lặp | gateway, bridge, manual_final, Chrome |
| Thay điểm chưa nối đủ vào cả hai luồng | alternatives dùng chung. Xem trước trên bản sao, sau xác nhận mới REPLACE. Không ép người dùng nhận ứng viên đầu tiên | manual_demo, Chrome, n5_import |
| Biểu tượng trang trả 404, rating lẻ bị form từ chối | Biểu tượng nội tuyến và cho nhập rating 4.5 | Chrome |

Không coi phản ví dụ COST là lỗi đã tái hiện trên bản gốc. Đây là kiểm thử hồi quy để giữ quy tắc chọn giá.
