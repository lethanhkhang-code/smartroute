# SmartRoute · Bản tích hợp N1–N6

Ứng dụng lập lịch tự động bằng Gemini, Goong và lõi C++17. Bạn có thể so sánh các phương án, sửa bản sao thủ công và lưu lịch trình trên máy. Mã nguồn, thư viện JSON, dữ liệu mẫu và kiểm thử nằm trong thư mục này.

## Chọn phương tiện

Chọn **Xe máy**, **Ô tô** hoặc **Đi bộ** cạnh ô tìm điểm xuất phát. Trong tab **Lộ trình**, đổi phương tiện để tính lại các phương án. Trong tab **Trò chuyện**, lựa chọn áp dụng cho yêu cầu tiếp theo.

Xe máy và ô tô dùng thời gian từ Goong khi có dữ liệu. Đi bộ dùng đồ thị cục bộ với tốc độ ước tính 5 km/h. Khi Goong giới hạn lượt tìm kiếm, ứng dụng thử tra tiền tố trong Trie với các địa điểm còn hạn, rồi kiểm tra bán kính. Ngoại tuyến, xe máy được ước tính theo 25 km/h và ô tô theo 30 km/h. Đường nối minh họa chỉ thể hiện thứ tự ghé điểm.

## Giao thông TomTom

Đặt `TOMTOM_API_KEY` trong `.env` và khởi động lại máy chủ. Bấm **Giao thông trên tuyến** trên bản đồ Goong, bấm lại để tắt. Lớp này mặc định tắt để tiết kiệm lượt tải. Chỉ phần ảnh giao thông nằm dọc đường đi thực tế của lộ trình đang chọn được hiển thị; đường ngoài tuyến không được phủ màu. Khi đổi phương án, điểm ghé hoặc thứ tự, lớp giao thông đổi theo tuyến mới. Chặng chỉ có nét nối minh họa không hiển thị giao thông.

Ứng dụng chỉ tải các ô ảnh chạm tuyến trong vùng nhìn hiện tại qua máy chủ nội bộ, tôn trọng thời hạn bộ nhớ đệm của TomTom; ảnh được cắt theo một dải hẹp quanh đường đi để hiển thị màu rõ ràng. Khi chưa có tuyến, không tải ô giao thông. Đây là cách hiển thị tình trạng lưu thông, không phải số đo mật độ xe của riêng từng làn đường.

Màu xanh, vàng, đỏ và đỏ sẫm cho biết tốc độ giảm dần so với khi đường thông thoáng. Đường không có màu có thể thiếu dữ liệu. Đây là lớp hiển thị, chưa thay đổi thời gian dự kiến hoặc thứ tự ghé điểm. Sơ đồ Canvas ngoại tuyến không hỗ trợ lớp này.

## Chạy trên Windows

Mở PowerShell trong thư mục dự án. Cần Python 3.10 trở lên có SQLite. Các chương trình Windows đã có sẵn trong `core/bin`.

```powershell
python -B gateway/app.py
```

Mở [SmartRoute](http://127.0.0.1:8000). Nhấn **Xem lộ trình mẫu** để chạy thử mà không cần khóa. Dừng bằng Ctrl+C.

Khi chuyển sang máy mới, sao chép `.env.example` thành `.env` nếu chưa có file cấu hình. Điền `GEMINI_API_KEY`, `GEMINI_MODEL`, `GOONG_API_KEY` và `GOONG_API_MAPTILES`. Biến môi trường có ưu tiên cao hơn file. Khởi động lại sau khi thay đổi. Khóa bản đồ dùng trong trình duyệt cần được giới hạn miền trong tài khoản Goong. Khóa Gemini và Goong REST chỉ dùng ở Gateway.

Không gửi kèm `.env`, cache, lịch sử hay bản nháp cá nhân khi chia sẻ mã nguồn.

## Thử trên web

1. Gõ tên địa điểm trong ô xuất phát. Chọn một gợi ý, bấm lên bản đồ hoặc ghi vị trí trong chat. Điểm chọn được ưu tiên cho yêu cầu tiếp theo.
2. Thử “Từ chợ Bến Thành lúc 9 giờ, tìm một quán cà phê trong 2 giờ, ngân sách 150k”. Khi tìm quán cụ thể, nhập tên, món và khu vực.
3. Chọn **Trước** hoặc **Tiếp** để xem tối đa bốn phương án nếu đủ điều kiện. Chọn **Điều chỉnh** để tính lại. Xóa khỏi danh sách đang xem không xóa lịch sử đã lưu.
4. Chọn **Sửa bản sao** để thay đổi thứ tự, số phút ghé, xóa một điểm hoặc hoàn tác. Xem kết quả kiểm tra trước khi lưu. **Lịch sử** hiển thị các bản ghi và bản nháp gần đây.
5. Bản nháp chỉ hỗ trợ lịch trong ngày, không ép khung giờ bữa ăn như bộ lập lịch tự động. Giờ mở cửa, thời lượng ghé và chi phí theo nhóm địa điểm là ước tính. Goong có thể không cung cấp đánh giá khách hàng.

## Biên dịch và chạy kiểm thử

Cần CMake 3.20+, Ninja, trình biên dịch C++17 và Python 3.10+. Đã kiểm tra với MinGW UCRT64. Chạy lệnh sau từ thư mục chứa CMakeLists.txt. Dừng Gateway trước khi cài đè file thực thi.

```powershell
cmake -S . -B build -G Ninja
cmake --build build -j 4
ctest --test-dir build --output-on-failure
cmake --install build --prefix .
```

Bước cuối cập nhật `core/bin`. Đặt `CORE_EXE` để chọn bản thực thi khác trong thư mục cùng chứa manual_cli và local_graph. Không cần tải nlohmann/json khi biên dịch. Giấy phép MIT nằm trong `core/vendor/nlohmann`.

## Kiểm tra thủ công qua CLI

```powershell
python -B tests/manual_cases.py core/bin/manual_cli.exe
python -B tests/integration.py --strict
python -B tests/gateway_checks.py
```

`core/bin/manual_cli.exe` nhận một lệnh JSON mỗi dòng, giữ phiên tới khi đóng stdin. Tham số đầu tiên là thư mục dữ liệu. Chạy `{"op":"health"}` hoặc xem 21 lệnh và kết quả tham chiếu trong `tests/manual`. Mỗi lần chạy kiểm thử dùng thư mục tạm. Có thể mở bản nháp đã lưu bằng `{"op":"draft.open","draft_id":"D000001"}` rồi chạy `{"op":"check"}`. Nếu thiếu dữ liệu chặng, nạp lại bằng legs.load.

## Thành phần

| Thư mục | Nhiệm vụ |
|---|---|
| web | Bản đồ, tìm điểm xuất phát, chat, so sánh tuyến, chỉnh sửa và lịch sử |
| gateway | HTTP cục bộ, phiên, Gemini, Goong, cache SQLite, gọi C++ và chuyển bản sao |
| core/include/sr và core/src | Planner, Graph, HashMap, MergeSort, Dijkstra, MinHeap, chỉ mục địa điểm, Top-K, bộ sửa và lưu |
| core/cli | Trình sửa theo phiên và đồ thị cục bộ |
| bridge | Chuyển từ tuyến tự động sang bản nháp C++ |
| core/tests và tests | Kiểm thử hợp đồng, tích hợp, mô phỏng API, dữ liệu mẫu |

Mã tích hợp từ phần N1, các gói N2, N4, N5, N6, mã N3 và khung SmartRoute V2.5. Các file của thành viên được dùng trực tiếp trong bản build này.

## Dữ liệu và giới hạn

Gemini trả thêm `categories`, một mảng nhu cầu tìm kiếm độc lập, ví dụ
`[{"tag":"food","dish":"phở","venue":"","area":""},{"tag":"cafe","dish":"","venue":"","area":""}]`.
Gateway tìm từng mục, gộp địa điểm trùng và chuyển các tag bắt buộc vào bộ lập lịch.
Lịch tự động hỗ trợ tối đa 4 nhu cầu/điểm ghé. Mỗi món/quán được tìm riêng,
kể cả khi cùng tag. Core yêu cầu mỗi nhu cầu có một điểm riêng trong tuyến;
một quán trùng kết quả tìm kiếm không được tính thay cho hai điểm ghé.
Với nhiều nhu cầu, mặc định ưu tiên tổng quãng đường ngắn nhất trong tối đa
50 ứng viên đã lọc, đồng thời giữ ràng buộc thời gian và ngân sách. Nếu thiếu
km đường bộ cho bất kỳ chặng khả dụng nào, cả lượt tìm dùng khoảng cách
tọa độ và hiển thị rõ là ước tính. Chỉ kết quả duyệt hoàn tất mới công bố tối ưu.
Bản đồ mặc định hiện phương án đầu tiên, ghim S, 1, 2… và nối từng chặng;
đường phố thiếu dữ liệu được biểu diễn bằng nét đứt minh họa.
Chạy kiểm thử tách truy vấn không cần mạng bằng `python -B tests/search_categories.py`.
Kiểm tra ràng buộc cùng tag và đối chiếu tối ưu với vét cạn bằng
`python -B tests/multi_intent_routes.py build-ui-restore/smartroute.exe`.

Tìm lịch trực tuyến yêu cầu tối đa 50 địa điểm, chia lượt tìm theo các mục
`categories`. Mỗi kết quả phải lấy được chi tiết có mã địa điểm, tên, địa chỉ
và tọa độ hợp lệ. Các trường Goong trả thêm được giữ trong `provider_details`;
`data_quality` ghi rõ giá/giờ mở cửa đang ước tính và đánh giá chưa có dữ liệu.
Phản hồi lập lịch có `search_results` và `search_summary` để đọc danh sách
và số lượng thực nhận. Nếu chưa đủ 30 điểm phù hợp sẽ có cảnh báo; không
bảo đảm nhà cung cấp luôn trả đủ số lượng yêu cầu. Bộ lập lịch C++ nhận
tối đa 50 ứng viên phù hợp, chọn tối đa 4 điểm dừng; số nút duyệt giới hạn
8 triệu mỗi lượt và thời gian tìm kiếm vẫn giới hạn 5 giây mỗi lần gọi.
Ma trận đầy đủ 51 điểm kể cả START có thể cần 2.550 chặng có hướng.
Cache chi tiết cũ được nâng cấp
khi địa điểm được lấy lại; tối đa 4 lượt lấy chi tiết chạy đồng thời.

- `core/data/cache.sqlite3` lưu kết quả tra cứu và dữ liệu chặng. Trie trong RAM được dựng lại từ tên địa điểm còn hạn. Tìm tiền tố không phân biệt dấu và hoa thường, tối đa 8 gợi ý. Không có kết quả thì mới tra Goong sau 400 ms. Cache tra cứu 24 giờ, ma trận và chỉ đường 15 phút. Dùng `SR_CACHE` để chọn vị trí khác hoặc `:memory:` để chỉ lưu trong phiên. Chỉ lưu dữ liệu được phép theo điều khoản dịch vụ.
- Ma trận Goong được ưu tiên. Nếu không lấy được một hàng, chương trình dùng MergeSort để giữ tối đa bốn cạnh gần nhất cho mỗi điểm trong tập ứng viên, chạy Dijkstra với MinHeap và ước tính phút. Nếu đồ thị bị ngắt, dùng Haversine. Đây là ước tính theo khoảng cách địa lý. Với dữ liệu đường bộ CSV có thể dùng chế độ graph riêng của lõi C++.
- Khi mất mạng, gợi ý đã lưu, dữ liệu mẫu và CLI vẫn dùng được. Chat mới cần Gemini. Bản đồ nền cần Goong và thư viện trình duyệt. Sơ đồ cục bộ thay thế khi bản đồ không tải được.
- Lịch sử lưu trong `core/data/history.jsonl`, bản nháp trong `core/data/manual`. Đây là ứng dụng cục bộ cho một người dùng, không triển khai trực tiếp ra Internet.

## Tra cứu và lưu quán

Gõ tên quán trên thanh tra cứu ở bản đồ. Trie tìm tiền tố không dấu trong dữ liệu trên máy trước khi gọi Goong. Bấm vào tên, ghim hoặc điểm dừng để xem địa chỉ, tọa độ và các thông tin lịch trình có sẵn. Dùng **Lưu địa điểm** để giữ lại sau khi cache hết hạn. Dữ liệu lưu chủ động nằm ở bảng bookmarks trong cùng SQLite, dùng **Bỏ lưu** để xóa khỏi danh sách.

**Trong vùng** dùng tiến trình place_index và SortedPlaceIndex của N3. Mỗi lần dữ liệu thay đổi, C++ sắp xếp lại theo (lat, id). Mỗi lần di chuyển bản đồ, hai phép tìm nhị phân lấy dải vĩ độ, rồi kiểm tra kinh độ. Chi phí truy vấn O(log N + M), với M là số điểm trong dải vĩ độ. Web hiện tối đa 80 điểm. Chức năng này chỉ lọc điểm đã có tọa độ trên máy.

**Đã lưu → Thêm từ Google Maps** nhận liên kết chia sẻ và tên tự đặt. Nếu cấu hình GOOGLE_PLACES_API_KEY trong .env và bật Places API (New), nút Tra Google Places gọi Text Search. Chỉ giữ mã địa điểm, liên kết và tên người dùng đặt. Kết quả Google mở trên Google Maps, không vẽ lên nền Goong. Liên kết Google không tham gia lọc vùng.
