// [N1] Góc nhìn hợp nhất kho chính N4 và danh mục tạm của phiên (từ draft.import); không sở hữu.
#pragma once

#include "sr/manual/Types.h"

namespace sr::manual {

// Lớp ghép chỉ đọc giữa kho chính và danh sách địa điểm tạm (extra_ <= kCapacity)
class SessionPlaces final : public IPlaces {
    const IPlaces& base_;             // Tham chiếu kho địa điểm chính
    const std::vector<Place>& extra_; // Danh sách địa điểm tạm trong phiên (tra tuyến tính)

public:
    // Khởi tạo góc nhìn mượn từ base và extra (cả hai phải sống lâu hơn SessionPlaces)
    SessionPlaces(const IPlaces& base, const std::vector<Place>& extra)
        : base_(base), extra_(extra) {}

    // Chặn khởi tạo từ rvalue để bảo vệ vòng đời tham chiếu
    SessionPlaces(const IPlaces&, const std::vector<Place>&&) = delete;
    SessionPlaces(const IPlaces&&, const std::vector<Place>&) = delete;

    // Tìm trong extra_ trước rồi mới tới base_ (validateImport đã chặn ID trùng khác tọa độ)
    const Place* find(const std::string& id) const override;

    // Hợp base_.range(box) và các điểm extra_ thuộc box theo thứ tự (lat, id), không trùng ID
    PlaceRefs range(Bounds box) const override;

    // Chuyển tiếp kiểm tra trạng thái gỡ từ kho chính
    bool retired(const std::string& id) const override { return base_.retired(id); }
};

} // namespace sr::manual
