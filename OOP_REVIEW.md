# Kiểm tra OOP và vấn đáp

Đối chiếu oop-complete.pdf, phần lifetime và RAII, copy và assignment, interface ảo. Dùng trích xuất cục bộ và mục tham chiếu của docs/H1/OOP.md trong khung nhóm.

| Chủ | Đánh giá và giới hạn | Câu hỏi vấn đáp |
|---|---|---|
| N1 | Session sở hữu kho, trạng thái, bảng chặng và editor. SessionPlaces mượn hai nguồn qua tham chiếu, ưu tiên điểm tạm. Dispatcher gánh cả kiểm JSON, nghiệp vụ, snapshot và xuất kết quả. Nên biết ranh giới từng nhánh. | Nếu đổi ngày, vì sao phải chọn lại catalog trước khi kiểm tra? |
| N2 | HashMap sở hữu các node, sao chép từng chuỗi và giải phóng theo bucket. LoadedLegs giấu quy tắc mã hóa cặp có hướng. n2_manual thử va chạm, copy và rollback. | Tại sao ghép ID có tiền tố độ dài? Khi nào con trỏ find hết hiệu lực? |
| N3 | Chỉ mục sở hữu PointKey và chỉ số slot. ITravelTimeProvider cho phép thay MatrixProvider bằng GraphTravelProvider. Các hàm ảo giúp Planner truy vấn theo cùng giao diện. | Hãy trace hai biên khi ba điểm cùng vĩ độ, và điều kiện để dùng Dijkstra trong H2. |
| N4 | Place kiểm bất biến tại constructor. IndexedCatalog sở hữu State bằng unique_ptr. Stage trên bản sao, ghi thành công mới swap. Các PlaceRefs phải kết thúc vòng đời sử dụng trước khi thay State. | Sau khi swap, con trỏ đến Place cũ còn dùng được bao lâu? |
| N5 | DynamicArray sở hữu mảng, sao chép sâu, tự gán và chuyển quyền sở hữu. Stack dùng composition. Editor lưu Draft theo giá trị. FileLock nhả khóa theo scope khi trả về hoặc ném lỗi. ManualStore dùng revision và tệp tạm. | Vì sao push phần tử vào stack đích trước khi pop? Điều gì xảy ra khi cấp phát thất bại? |
| N6 | ScheduleValidator phụ thuộc IPlaces và ILegs thông qua tham chiếu. ScoringPolicy có Rating, Cost và Balanced. Điều kiện chọn chiến lược được cô lập ở makePolicy. BoundedHeap mượn con trỏ trong phạm vi truy vấn. | Khi giá thiếu hoặc bằng 0 thì heap và validator xử lý khác nhau thế nào? |

## Trace bộ nhớ

Thêm A,B → thay B bằng X. Draft hiện tại giữ ID A,X. Đỉnh Undo giữ bản sao A,B. Undo sao chép đỉnh vào biến tạm, đẩy A,X vào Redo, xóa đỉnh Undo rồi chuyển bản tạm vào draft_. Các chuỗi thuộc bản sao của chúng. Không có con trỏ Place trong lịch sử. Khi thêm một phần tử tham chiếu chính mảng lúc đầy, DynamicArray giữ giá trị trước grow. Khi xóa giữa, bản tạm giữ trạng thái ban đầu nếu việc chép thất bại.

Đối chiếu n5_array với 50000 thao tác ngẫu nhiên, thử Stack 100000 phần tử, lỗi bad_alloc và bộ đếm Item sống. n2_manual và n2_graph kiểm vòng đời và gán. ASan 10 test không ghi nhận lỗi truy cập ngoài vùng, giải phóng lặp hay dùng sau giải phóng. Rò rỉ toàn chương trình và chế độ kiểm tra stack sau return chuyên biệt chưa đo. Các phép thử không chứng minh mọi tình huống ngoại lệ.

Mức khó khi vấn đáp tập trung ở template HashMap, chuyển quyền DynamicArray, khóa tệp Windows, luồng đọc JSONL và quay lui H2. Nên trace bằng dữ liệu 3 điểm, giải thích rõ phần tự cài và phần thư viện. Lambda so sánh và RAII ở biên có mục đích cụ thể. Dùng kế thừa cho các nguồn dữ liệu thay thế được, dùng thành phần sở hữu cho kho, lịch và lịch sử.
