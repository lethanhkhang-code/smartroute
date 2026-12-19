// [N4] Lọc và chia trang dùng chung cho place.range (N1) và alternatives (N6).
#pragma once

#include "sr/manual/Types.h"

namespace sr::manual {

constexpr std::size_t kPageSize = 10; // Kích thước cố định mỗi trang kết quả

// Bộ tiêu chí lọc và chia trang địa điểm
struct PlaceFilter {
    Bounds box{};                 // Khung tọa độ lọc vùng
    std::optional<Tag> tag{};     // Nhãn lọc (rỗng = mọi nhãn)
    std::string text{};           // Chuỗi lọc tên qua searchKey(name) (rỗng = không lọc)
    std::size_t page = 1;         // Số trang cần lấy (đếm từ 1)
    bool excludeSelected = false; // Loại mọi ID đang có trong draft
};

// Kết quả một trang địa điểm sau lọc
struct PlacePage {
    PlaceRefs items;       // Danh sách điểm thứ tự (lat, id), tối đa kPageSize
    std::size_t total = 0; // Tổng điểm qua lọc trước chia trang
    std::size_t page = 1;  // Số trang hiện tại
};

// Lọc toàn vùng, giữ thứ tự (lat, id); kiểm kinh độ trước tag, text và ID đã chọn; bỏ qua page
// (box sai/NaN hoặc excludeSelected mà selected == nullptr -> InvalidInput)
PlaceRefs filterPlaces(const IPlaces& places, const PlaceFilter& filter, const Draft* selected);

// Kiểm tra page (page == 0 -> InvalidInput), gọi filterPlaces rồi chia trang
// (page vượt số trang -> items rỗng, total vẫn đúng)
PlacePage selectPlaces(const IPlaces& places, const PlaceFilter& filter, const Draft* selected);

} // namespace sr::manual
