// [N1] Cài đặt góc nhìn hợp nhất kho chính và danh mục tạm trong phiên.
#include "sr/manual/SessionPlaces.h"

namespace sr::manual {

// Tra cứu địa điểm theo ID: ưu tiên danh mục tạm extra_ trước kho chính base_
const Place* SessionPlaces::find(const std::string& id) const {
    // Duyệt tuyến tính danh mục tạm (tối đa kCapacity phần tử)
    for (const auto& p : extra_) {
        if (p.id() == id) {
            return &p;
        }
    }
    // Chuyển tiếp sang kho chính nếu không thấy trong extra_
    return base_.find(id);
}

// Hợp nhất kết quả truy vấn vùng từ base_ và extra_ theo thứ tự (lat, id), không trùng ID
PlaceRefs SessionPlaces::range(Bounds box) const {
    // Kiểm hợp lệ khung tọa độ và lấy danh sách từ kho chính
    box.validate();
    auto result = base_.range(box);

    // Trả nhanh khi phiên không có danh mục tạm
    if (extra_.empty()) {
        return result;
    }

    // Tiêu chí sắp xếp chuẩn (lat, id) tăng dần
    auto before = [](const Place* a, const Place* b) {
        if (a->pos().lat() != b->pos().lat()) {
            return a->pos().lat() < b->pos().lat();
        }
        return a->id() < b->id();
    };

    // Tối đa 20 điểm nhập; bản nhập che ID gốc kể cả khi nằm ngoài vùng
    for (const Place& p : extra_) {
        // Loại bỏ bản ghi trùng ID từ kho chính nếu có
        for (auto it = result.begin(); it != result.end(); ++it) {
            if ((*it)->id() == p.id()) {
                result.erase(it);
                break;
            }
        }
        // Bỏ qua điểm tạm nằm ngoài khung box
        if (!box.contains(p.pos())) {
            continue;
        }
        // Chèn vào đúng vị trí để bảo toàn thứ tự (lat, id)
        auto it = result.begin();
        while (it != result.end() && before(*it, &p)) {
            ++it;
        }
        result.insert(it, &p);
    }
    return result;
}

} // namespace sr::manual
