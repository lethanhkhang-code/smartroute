# Báo cáo kiểm tra SmartRoute V2.5

Máy Windows x64, Intel Core i7-13650HX, MSVC 19.51.36260, Ninja, C++17 Release, Python 3.14 cho CTest. Playwright Python 3.11 và Chrome headless cho Web. Dùng kho tạm, dữ liệu sinh hoặc fixture. Không dùng khóa thật cho loạt kiểm thử.

| Mục | Trạng thái | Kết quả |
|---|---|---|
| Baseline N1 | FAIL | 13/14 CTest. Integration lỗi IT02 prices và IT12 offline core ở đường dẫn có dấu. Business N1–N6 đạt |
| Chỉ H1 | PASS | 22/22 CTest. Không build smartroute, local_graph hoặc place_index |
| H1 và H2 | PASS | 28/28 CTest. Business 6/6, interface 6/6, contract 36/36, integration 14/14 theo bộ đếm script, gateway và bridge đạt |
| Bổ sung | PASS | Manual Cases 21 lệnh và mở lại. n2_manual, n2_graph 11 ca, n3_range, n5_array, n5_import, n5_store, n5_history, heap, top và manual_final |
| Bộ nhớ | PASS | MSVC AddressSanitizer /Od /Zi /fsanitize=address, 10/10 gồm manual_demo, manual_final, n2_manual, n2_graph, n3_range 4 test N5 và audit_cases. Không thấy chẩn đoán ASan trong phạm vi chạy |
| Ghi đồng thời | PASS | tests/n5/concurrent.ps1 trên Windows. Hai ID độc lập, cùng ghi được SAVED và ALREADY_SAVED. Thử lại sau chậm thay tệp và khởi động lại |
| Lưu | PASS | Không xác nhận, trùng, sai revision, ghi thất bại, tệp thiếu/hỏng, đổi tên, sao chép, gỡ và mở lại. Chặng tự nhập giữ sau khi mở lại |
| Oracle | PASS | Seed 251218, 400 bộ × 2 thứ tự. 267 có lời giải, 133 không có, 0 sai khác. COST chọn 240000 thay cho 300000 |
| Web | PASS | H1 bật/tắt H2, H2 mẫu sang H1, thay điểm, đổi 25 phút, mở lại, F5, Undo/Redo, vượt ngân sách, tên không dấu, 3 điểm trên sơ đồ. Kho tự nhập với rating 4.5 và chặng 17 phút sau restart CLI |
| Web lỗi và tải | PASS | 1366×768, 1920×1080, 768×1024 và 390×844 kiểm tra chiều ngang ở các màn hình đã đi qua. Trì hoãn 350 ms, nhấn xác nhận hai lần, gửi lại revision 0 được ALREADY_SAVED, giả lập 503 hiển thị lỗi. Không còn lỗi console ngoài lỗi mạng cố ý |
| Dịch vụ ngoài | NOT RUN | Gemini thật, địa chỉ và ma trận thực, bản đồ nền, traffic và kiểm chứng điều khoản dữ liệu từng nhà cung cấp |
| Ngoài phạm vi | NOT RUN | Máy Linux/macOS, thiết bị di động vật lý, kiểm rò rỉ riêng, mất điện thật, mọi biến thể lịch đã dùng và toàn bộ test cá nhân trên các nhánh khác |

PASS là đạt trong ca đã chạy. FAIL là đã chạy và sai. BLOCKED là có trở ngại ngăn thực hiện. NOT RUN là chưa chạy. Không có bài BLOCKED trong các bộ đã liệt kê. Không cộng số ca lồng nhau thành tổng độc lập.

## Phạm vi đối chứng

tests/oracle.py tự duyệt hoán vị và vị trí bữa của 5 ứng viên, tối đa 4 điểm, 1–3 người. Đối chiếu theo chính sách, điểm lượng tử, giá, thời gian, thứ tự ID và nhãn bữa. Các bộ ngẫu nhiên dùng nhóm food, tối đa hai bữa, ma trận đầy đủ. Khi không có phương án, đối chiếu trạng thái FALLBACK. Các ca định trước kiểm 13 lý do riêng, hòa hoàn toàn, đảo đầu vào, giới hạn một nút và 1 ms. Không suy rộng thành chứng minh mọi đầu vào.

## Đo hiệu năng

BENCHMARK_FINAL.csv chứa median micro giây của 5 lần, seed 251218. lookup100 là 100 ID có thật, range chọn dải 1% vĩ độ và 60% kinh độ. Top-K xét toàn vùng và so từng ID với sắp toàn bộ. Cập nhật một tọa độ bằng IndexedCatalog::update và kiểm consistent riêng. undo_redo500 là 500 cặp trên nháp một điểm, độc lập quy mô danh mục.

Đối chứng lần lượt sao chép vector, quét ID, quét vùng, sort con trỏ, cập nhật tuyến tính, đếm ID không rỗng và chép hai Draft. Các đối chứng bulk, update, audit, undo không duy trì đầy đủ bất biến tương ứng. Không diễn giải chênh lệch đó thành tăng tốc tương đương chức năng. Không đo I/O đĩa, HTTP hay mạng. Tại 100000 điểm, cập nhật hai chỉ mục mất 50.831 ms so với 2.660 ms khi chỉ sửa vector. Đây là chi phí bảo toàn trạng thái cũ khi lỗi.

## Chạy lại sau bước build trong README

```powershell
python -B tests/oracle.py build/smartroute.exe
python -B tests/gateway_restart.py build-h1/manual_cli.exe
cmake --build build --target bench_final
./build/bench_final.exe
./tests/n5/concurrent.ps1 -Build build
python -B tests/web_final.py build
python -B tests/web_final.py build-h1
```

Chạy ở thư mục gốc. Cần Chrome và gói Python playwright cho hai lệnh cuối. Dùng shell mới không đặt SR_H2=OFF cho bản ON, không đặt khóa thật và không dùng tùy chọn Python -O vì các test có assert. Với ASan dùng Developer PowerShell có runtime ASan và cấu hình Release riêng với CMAKE_CXX_FLAGS_RELEASE như trên, build các target liên quan và chạy CTest lọc `n5_|manual_demo|manual_final|audit_cases|n2_|n3_`.

## Kiểm định bổ sung

Debug ON không gắn bộ đếm đạt 28/28. R1 thử chặn tệp tạm bằng thư mục cùng tên, xác minh giá trị cũ rồi cập nhật, gỡ, mở lại và từ chối tái cấp. Hai tiến trình Gateway độc lập trong gateway_restart.py mở cùng kho lần lượt, mô phỏng timeout Maps, kiểm WALK, giữ chặng đã có, STALE và lưu lại cùng revision. Script này chạy riêng ngoài CTest.

Oracle có 200 bộ đầu như lần trước và thêm 200 bộ hai bữa. Phần đầu 154 có nghiệm, phần sau 113 có nghiệm. Phần sau gồm STRICT/FLEXIBLE, thiếu giá, giá người dùng nhập và thay đổi giá tối đa. Chạy thêm ba tình trạng chặng đầu. Chi tiết Web xem WEB_TEST_REPORT.md. Phạm vi chưa xác minh nêu trong FINAL_AUDIT.md.

## Kiểm tra phát hành 18/12/2026

Release Windows x64 với CRT tĩnh. Build mới OFF 22/22, ON 28/28. ASan 10/10 với CRT động phục vụ kiểm tra. Oracle 400 bộ, 267 có nghiệm và 0 sai khác. CSV đo lại trên Release. Debug và bộ đếm là bằng chứng của đợt Audited. Xem RELEASE_NOTES.md trên Drive để biết kết quả sau đóng gói.
