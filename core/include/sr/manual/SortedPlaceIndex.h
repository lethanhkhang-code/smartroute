// [N3] Chỉ mục mảng động sắp tăng theo khóa (lat, id); không giữ con trỏ Place.
#pragma once

#include "sr/DynamicArray.h"
#include "sr/manual/Types.h"

namespace sr::manual {

// Chỉ mục tìm kiếm vùng theo dải vĩ độ kết hợp lọc kinh độ
class SortedPlaceIndex {
    DynamicArray<PointKey> keys_; // Mảng khóa đã sắp tăng theo (lat, id)

public:
    // Dựng mới toàn bộ chỉ mục từ mảng n khóa đầu vào
    void build(const PointKey* keys, std::size_t n);

    // Chèn một khóa vào đúng vị trí giữ thứ tự tăng (lat, id)
    void insert(const PointKey& key);

    // Xóa khóa theo (lat, id); trả false nếu không tồn tại
    bool erase(double lat, const std::string& id);

    // Tìm vị trí đầu tiên có vĩ độ >= lat (tìm kiếm nhị phân); O(log n)
    std::size_t lower(double lat) const;

    // Tìm vị trí đầu tiên có vĩ độ > lat (tìm kiếm nhị phân); O(log n)
    std::size_t upper(double lat) const;

    // Trả danh sách chỉ số slot thuộc khung tọa độ box theo thứ tự (lat, id)
    std::vector<std::size_t> range(Bounds box) const;

    // Số lượng khóa hiện có trong chỉ mục
    std::size_t size() const noexcept { return keys_.size(); }
};

} // namespace sr::manual
