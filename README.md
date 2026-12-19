# SmartRoute V2.5 · Source chính thức

Xem [kết luận và bảng đối chiếu](FINAL_AUDIT.md). Trong H1 tạo lịch cá nhân để dùng Quản lý danh mục. Nhập mã để tìm chính xác hoặc bỏ trống mã và nhập biên tọa độ để tra vùng. Với H2 chọn Lịch mẫu rồi chuyển phương án trước khi thay điểm.

Từ trang chủ, chọn **Tự tạo lịch trình** để tự xếp tối đa 20 điểm, **Gợi ý lịch trình** để Core đề xuất tối đa 4 điểm hoặc mở thư viện lịch. H1 chạy độc lập. Trong H2, chọn thay điểm, chỉnh hoặc lưu để chuyển phương án qua trình sửa H1.

## Chạy trên Windows

Cần Visual Studio với C++17, CMake từ 3.20, Ninja và Python từ 3.10. Trong Developer PowerShell x64, chuyển tới thư mục chứa CMakeLists.txt. Bản demo dùng thư viện chuẩn Python và dữ liệu mô phỏng, có thể để trống khóa.

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DSR_H2=ON
cmake --build build --parallel 4
ctest --test-dir build --output-on-failure
$env:SR_H2="ON"
$env:CORE_EXE=(Resolve-Path build/smartroute.exe).Path
$env:MANUAL_EXE=(Resolve-Path build/manual_cli.exe).Path
python -B -m gateway.app
```

Mở http://127.0.0.1:8000 trong Chrome. Dừng bằng Ctrl+C. Nếu cổng bận, đặt `$env:GATEWAY_PORT="8001"` trước khi chạy.

## Chỉ chạy H1

```powershell
cmake -S . -B build-h1 -G Ninja -DCMAKE_BUILD_TYPE=Release -DSR_H2=OFF
cmake --build build-h1 --parallel 4
ctest --test-dir build-h1 --output-on-failure
$env:SR_H2="OFF"
$env:MANUAL_EXE=(Resolve-Path build-h1/manual_cli.exe).Path
python -B -m gateway.app
```

Dùng hai thư mục build khác nhau. Khi đổi lại, đặt lại cả ba biến như phần đầu. Thư mục `core/data/manual` chứa danh mục và lịch cục bộ. Có thể đặt `SR_DRAFTS` vào một thư mục riêng để tập demo. `SR_CACHE` chỉ đường dẫn tệp SQLite. Dùng một máy chủ cho một người. Chỉ lắng nghe localhost. F5 đọc lại phiên còn sống, dừng Core sẽ mất thay đổi chưa lưu và hai ngăn xếp.

## Dữ liệu và tài liệu

- Chọn ô mô phỏng cho H1 hoặc lịch mẫu H2 để chạy ngoại tuyến. Sơ đồ khi thiếu bản đồ nền chỉ nối các điểm theo thứ tự. Nếu dùng dữ liệu riêng, nhập địa điểm, giờ và thời gian đi. Chỉ nhập dữ liệu được phép lưu.
- Các dịch vụ thật phụ thuộc cấu hình riêng. Xem .env.example. Không chia sẻ khóa, bản nháp hay lịch sử. Kiểm tra hạn chế lưu trữ của nhà cung cấp trước khi sử dụng dữ liệu thật.
- [Demo](DEMO_GUIDE.md) · [API](CONTRACT.md) · [Sơ đồ](docs/DIAGRAMS.md) · [Tích hợp](INTEGRATION_REPORT.md) · [Sửa lỗi](CHANGELOG_FIX.md) · [Đối chiếu](REQUIREMENT_TRACEABILITY.md) · [Syllabus](SYLLABUS_CHECK.md) · [QA](TEST_REPORT_FINAL.md) · [Số đo](BENCHMARK_FINAL.csv)

## Bản phát hành 18/12/2026

Dùng lệnh build bên trên cho Final_Source. Muốn chạy ngay, tải gói Demo_Windows riêng từ Drive và làm theo README_DEMO.md. File bat cần bốn EXE trong core/bin của gói demo. Xem [sơ đồ tổng hợp](docs/SmartRoute.png). Các báo cáo Audited ghi lại giai đoạn kiểm định trước phát hành.
