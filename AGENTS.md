# Quy ước bảo trì SmartRoute

- Làm trong bản sao riêng. Bảo toàn hồ sơ D1/D2, dữ liệu lịch, hợp đồng và quyền chia sẻ.
- C++17, UTF-8. Giữ H1 độc lập với sr_auto. Bổ sung nguồn qua CMakeLists.txt và kiểm cả SR_H2=OFF lẫn ON theo README.
- N1 điều phối Session, API, Web và Planner. N2 sở hữu băm, sắp xếp, chặng và đồ thị. N3 sở hữu chỉ mục vị trí, heap đường đi. N4 quản lý Place và danh mục. N5 quản lý bộ nhớ, lịch sử, lưu và Route. N6 kiểm tra lịch, xếp hạng, thay thế và chính sách điểm.
- Ưu tiên vòng lặp tường minh, chú thích tiếng Việt không dấu cho bất biến khó. Không giữ Place* sau khi cập nhật danh mục. Không chuyển xử lý xếp hạng và hoàn tác khỏi Core.
- Mỗi thay đổi hợp đồng cần ca kiểm thử đúng, sai và không đổi trạng thái. Kiểm tra từng lỗi theo TEST_REPORT_FINAL.md. Chạy Chrome bằng kho thử riêng và khóa trống. Đối chứng trong tests không thuộc production.
- Không đóng gói .env, khóa, cache, lịch sử, bản nháp, build hay tệp thực thi. Chỉ cập nhật bản chính khi nhóm chấp nhận.
