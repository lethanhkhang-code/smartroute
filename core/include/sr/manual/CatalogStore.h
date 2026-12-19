// Lưu trữ và nạp danh mục địa điểm theo ngày (places.jsonl).
#pragma once

#include "sr/manual/Types.h"

namespace sr::manual {

// Dữ liệu danh mục đọc/ghi cho một ngày cụ thể
struct CatalogData {
    std::string date;                 // Ngày áp dụng khung giờ hoạt động
    std::vector<Place> places;        // Danh sách địa điểm đang hoạt động
    std::vector<std::string> retired; // Danh sách mã địa điểm đã gỡ
};

// Kho đọc/ghi tệp danh mục địa điểm trên đĩa
class CatalogStore {
    std::string dir_; // Thư mục chứa tệp danh mục

public:
    // Khởi tạo kho với thư mục dữ liệu
    explicit CatalogStore(const std::string& dir) : dir_(dir) {}

    // Nạp danh mục địa điểm và khung giờ ứng với ngày date
    CatalogData load(const std::string& date) const;

    // Dưới FileLock: đọc places.jsonl hiện có, chỉ cập nhật hours_by_date[data.date]
    // và retired, giữ nguyên ca các ngày khác rồi ghi tệp tạm + thay nguyên tử
    void save(const CatalogData& data);
};

} // namespace sr::manual
