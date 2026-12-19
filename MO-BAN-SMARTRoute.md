# SmartRoute chạy độc lập trên ổ D

Mở http://127.0.0.1:8004/ nếu máy chủ đang chạy. Khi cần mở lại, chạy START_SMARTROUTE.bat trong thư mục này. Cần Python 3.10 trở lên.

- Giao diện nằm trong web, mã máy chủ trong gateway và mã C++ trong core.
- Danh mục, lịch và bộ nhớ đệm của bản này nằm trong core/data. Hai bản chạy cũ có kho dữ liệu riêng.
- Tệp .env là cấu hình cục bộ chứa khóa thật. Bản này đọc cấu hình trực tiếp từ thư mục D.
- Bản chụp và mã của các lịch chuyển từ hai phiên cũ nằm trong du-lieu-di-chuyen. Lịch đã khôi phục hiện trong Lịch trình của tôi.
