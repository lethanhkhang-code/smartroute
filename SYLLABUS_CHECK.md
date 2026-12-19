# Đối chiếu DSA và OOP

Mốc chương theo [Kmin DASA230179](https://challenge.kmin.edu.vn/#ch00/group-project-requirement-final-v2) và minbook-complete.pdf. Đối chiếu thiết kế với tài liệu H1/DSA và H1/OOP của nhóm. Kết quả dưới đây đánh giá đường chạy cục bộ.

| Chức năng | Thuật toán | Cấu trúc | File chính trong core | Chương | Hướng | Đối chiếu | Chưa xác minh |
|---|---|---|---|---|---|---|---|
| MC1 | Băm, duyệt bucket | HashMap, chuỗi liên kết | include/sr/HashMap.tpp, src/IndexedCatalog.cpp | 6,8 | H1 | PASS | Phân bố ID thật |
| MC2 xây chỉ mục | Merge Sort | DynamicArray, PointKey | include/sr/Sorting.h, src/SortedPlaceIndex.cpp | 5,10–12 | H1 | PASS | Tải thật |
| MC2 vùng | Binary Search hai biên, lọc kinh độ | SortedPlaceIndex | src/SortedPlaceIndex.cpp, src/PlaceQuery.cpp | 9,16 | H1 | PASS | Map tiles thật |
| MC2 xếp hạng | Sift up/down, giữ k tốt nhất | BoundedHeap | src/BoundedHeap.cpp | 14 | H1 | PASS | Phân bố giá thật |
| R1 | Cập nhật trên bản sao rồi đổi trạng thái | slots, byId, byLat, retired | src/IndexedCatalog.cpp, src/CatalogAdmin.cpp | 5,8,9,16 | H1 | PASS | Mất điện vật lý |
| R2 | LIFO snapshot | hai Stack trên DynamicArray | src/Editor.cpp, include/sr/manual/Stack.h | 5,7 | H1 | PASS | Phiên cực dài |
| R3 | Duyệt thứ tự đã chọn | Draft, LoadedLegs | src/Validation.cpp, src/LoadedLegs.cpp | 1–3,5,8 | H1 | PASS, logic ứng dụng | Nguồn giờ thực |
| Thay điểm | Lọc, Top-K, thử từng bản sao | SessionPlaces, BoundedHeap | src/Validation.cpp | 5,9,14 | H1 dùng chung | PASS | Chặng trực tuyến |
| Đề xuất | Greedy, quay lui và cận, Dijkstra khi dùng graph | Route, Graph, MinHeap | src/Planner.cpp, src/Graph.cpp, src/MinHeap.cpp | Mở rộng được nhóm cho phép | H2 | PASS mẫu | AI và mạng thật |
| Gợi ý tiền tố | Trie | nút tiền tố | cli/place_index.cpp | 15 | H2 | PASS Gateway | Chưa chạy với danh mục thật |

## Điểm vấn đáp

- Chương 16 và mục 5.4 của yêu cầu nhóm. Băm ID nhanh nhưng không cung cấp thứ tự vĩ độ. Nếu chỉ sắp theo vĩ độ, tìm một ID riêng có thể phải quét cả mảng. Hai chỉ mục chung slot giải quyết hai truy vấn, đổi lại cần thêm bộ nhớ và cập nhật đồng bộ. Đổi tọa độ phải gỡ khóa cũ trước khi chèn khóa mới. Chỉ đổi trạng thái sau khi ghi thành công.
- Trung bình tìm ID O(1), xấu nhất O(n). Bulk O(n log n). Truy vấn vùng O(log n + b) với b điểm trong dải vĩ độ, có thể bằng n. Từ m kết quả, heap O(m log k) và O(k) cho heap. Danh sách lọc vẫn tốn O(m). Đầu ra cuối có chi phí sắp k phần tử. Đường MC2 trả con trỏ mượn từ slot, không giữ qua cập nhật.
- Editor giữ Draft giới hạn 20 điểm. Một chỉnh sửa sao chép O(s) cho s điểm, push khấu hao theo số bản, bộ nhớ lịch sử tăng theo số lần sửa. Trace A,B → đổi B thành C → Undo trả A,B và đẩy A,C sang Redo. Edit thất bại hoặc không đổi giữ Redo. Edit mới hợp lệ xóa Redo.
- Đối chiếu oop-complete.pdf theo tài liệu H1/OOP, tr. 333–340 và 462–465 về vòng đời, sao chép sâu, tr. 1078–1082 về interface và override. Stack sở hữu mảng. FileLock nhả khóa khi ra khỏi phạm vi. IPlaces và ILegs truyền qua tham chiếu const để đổi nguồn mà giữ quy tắc kiểm tra.
- C++17 dùng optional phân biệt thiếu với số 0, unique_ptr để đổi trạng thái an toàn, thư viện JSON để đọc biên. Windows cần CommandLineToArgvW để tránh mất ký tự. RLock và luồng đọc pipe thuộc lớp giao tiếp. Không tính chúng là cấu trúc DSA tự cài. Hàm đệ quy trong Planner thuộc H2. Không nối Planner, local_graph hay Trie vào bản H1.

## Kiểm tra đường gọi gián tiếp

Kmin mục 6.4 loại đồ thị, đường ngắn nhất, greedy, DP và backtracking trong H1. Danh sách nguồn sr_core trong CMake không có Graph, Algorithms, Planner, Greedy hoặc place_index. Gateway vẫn có thể import module Python dùng chung. Trong H1, fill dùng legs.missing và travel, chỉ truy cập _get_json cho bike/car nếu có cấu hình. Khi thiếu dữ liệu trả về trạng thái thiếu. Kiểm thử gateway_restart thay distance_matrix bằng hàm báo lỗi ngay nếu bị gọi, chạy cả WALK và timeout xe máy. Chrome theo dõi yêu cầu ngoài manual trong lượt A. Các bước này PASS. Không dùng Trie ở H1. Bản đồ sự kiện thật và điều khoản nguồn trực tuyến UNVERIFIED.

Độ phức tạp vùng nêu trên tính cho kho chính. SessionPlaces còn hợp nhất tối đa 20 điểm nhập bằng duyệt và chèn, O(e × (b+e)) với e điểm bổ sung. Sao chép trạng thái R1 và dịch mảng có chi phí tuyến tính ở mức trung bình. Ghi đĩa tính riêng. Tư cách tự cài theo mục 6.2 cần lịch sử nhóm.
