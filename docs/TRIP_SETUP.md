# Thiết lập lộ trình nhiều điểm

1. Chọn **Tự tạo lịch trình**, nhập thông tin chuyến và chọn điểm xuất phát.
2. Có thể chọn **Điểm đến cuối chuyến** bằng ô tìm kiếm hoặc nút **Chọn điểm đến trên bản đồ**. Để trống nếu muốn kết thúc ở điểm ghé cuối. Điểm đến được giữ ở cuối khi đổi thứ tự các điểm ghé, được tính cả chặng di chuyển và giờ đến; không tính thành một điểm tham quan, không tự cộng phí hay thời gian ghé.
3. Trong **Các điểm muốn ghé**, gõ tên quán kèm khu vực. Tìm trên Trie của dữ liệu đã tra/đã lưu trước; nếu không có, tra API. Bấm **Thêm vào lộ trình**.
3. Hoặc chọn **Ghim điểm ghé trên bản đồ** và bấm bản đồ để thêm nhiều điểm liên tiếp. Chọn **Ghim điểm xuất phát** để đổi mục tiêu của thao tác bấm.
4. Có thể đổi tên điểm ghim, chọn loại địa điểm, nhập thời gian ghé, ghi chú; dùng ↑ ↓ để đổi thứ tự. Tối đa 20 điểm.
5. Xem tuyến dự kiến và mở từng chặng để xem khoảng cách, thời gian và hướng dẫn khi nhà cung cấp có dữ liệu. Đổi phương tiện hoặc thứ tự để tính lại. Nét đứt thể hiện chặng thiếu đường phố, không dùng làm hướng dẫn rẽ.
6. Bấm **Tạo lịch trình**, kiểm tra cảnh báo rồi **Lưu lịch**. Ghi chú chuyến và từng điểm được lưu trong bản nháp; ghi chú từng điểm có thể sửa, hoàn tác và làm lại.

Giờ mở cửa, giá chưa xác nhận sẽ giữ trạng thái chưa biết. Có thể nhập và xác nhận trong phần mở rộng của mỗi điểm. Không bật dữ liệu mô phỏng khi dùng các điểm tự chọn.

Trong lịch đã tạo, **Thêm điểm → Tìm kiếm** tự tra API khi danh mục không có kết quả. Chọn địa điểm, xác nhận thông tin để thêm thẳng vào lịch. **Ghim trên bản đồ** cũng hỗ trợ thêm/thay điểm.

Bản đồ thật và dữ liệu đường đi cần cấu hình dịch vụ. Khi ngoại tuyến chỉ có dữ liệu đã lưu và sơ đồ. Liên kết chỉ đường từng chặng mở ứng dụng bản đồ ngoài; hệ thống chưa theo dõi GPS hoặc tự tính lại theo vị trí thực tế.

## Kiểm tra

- `python -B tests/trip_builder_contract.py build-ui-restore/manual_cli.exe`: tạo nhiều điểm, ghi chú, hoàn tác/làm lại, lưu/mở và lỗi không đổi trạng thái.
- `python -B tests/origin_search.py`: Trie không dấu, điểm đã lưu và dự phòng API.
- `python -B tests/destination_routes.py build-destination/smartroute.exe`: điểm đến cố định, chặng cuối, giờ đến, tối ưu có điểm đến, lưu/mở, hoàn tác và chuyển từ gợi ý sang lịch thủ công.
- Đã kiểm tra Chrome với kho tạm, khóa trống, dữ liệu đường đi mô phỏng: thêm nhiều điểm, đổi thứ tự, xem đường, lưu/mở ghi chú và thêm tiếp vào lịch có sẵn; kiểm tra bố cục rộng 390px.

Trong **Gợi ý lịch trình** cũng có ô tìm điểm đến và nút chọn bản đồ. Điểm đã chọn áp dụng cho yêu cầu tiếp theo. Có thể bỏ chọn hoặc đổi điểm đến; phương án mới phải đủ thời gian để tới điểm đó. Bản đồ ký hiệu **Đ** ở cuối tuyến; lớp giao thông cũng theo chặng cuối.

Khởi động lại `START_SMARTROUTE.bat` sau khi cập nhật. Trình khởi động ưu tiên bộ thực thi trong `build-destination`, tiếp đến `build-ui-restore` khi đủ bốn chương trình, nếu không sẽ dùng `core/bin`.
