# SmartRoute V2.5 · Demo Windows x64

1. Giải nén toàn bộ SmartRoute_V2.5_Demo_Windows.zip vào thư mục có quyền ghi. Máy cần Windows x64 và Python 3.10 trở lên có lệnh python trong PATH. Bản demo kèm bốn chương trình C++ Release. Không cần CMake hay Visual Studio.
2. Nhấp đúp START_SMARTROUTE.bat. Giữ cửa sổ chạy. Trình duyệt mở khi Gateway sẵn sàng. Có thể mở http://127.0.0.1:8000 thủ công. Nếu cổng bận, tạo .env cùng cấp file bat và đặt GATEWAY_PORT=8001.
3. Chọn **Tự tạo lịch trình**, chọn ô mô phỏng hoặc nhập điểm cá nhân. Chọn **Gợi ý lịch trình** rồi lịch mẫu để đổi phương án, thay điểm và sửa lịch. Chọn **Lịch trình của tôi** để mở lịch đã xác nhận lưu.
4. Lưu trước khi dừng bằng Ctrl+C. Giữ lại kho core/data/manual khi chuyển máy nếu cần lịch đã lưu. Không chia sẻ lại thư mục đã dùng chứa dữ liệu cá nhân.

## Kiểm thử Gemini sau khi phát hành

Sao chép .env.example thành .env cạnh file bat. Nhập GEMINI_API_KEY và GEMINI_MODEL phù hợp với tài khoản. Để chạy trọn luồng tìm điểm và di chuyển trực tuyến, cấu hình thêm GOONG_API_KEY. GOONG_API_MAPTILES phục vụ bản đồ nền. Khởi động lại rồi chọn Gợi ý lịch trình và nhập yêu cầu bằng chữ. Khóa thật do người dùng tự quản lý. Lịch mẫu chạy độc lập với Gemini.

Source dành cho phát triển có hướng dẫn build riêng trong README.md. Các giới hạn kiểm thử được ghi ở RELEASE_NOTES.md trên Drive.
