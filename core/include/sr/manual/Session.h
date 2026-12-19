// [N1] Phiên làm việc H1 giữ trạng thái nội bộ; tầng HTTP không tự xử lý MC1/MC2.
#pragma once

#include "sr/manual/CatalogStore.h"
#include "sr/manual/DraftImport.h"
#include "sr/manual/Editor.h"
#include "sr/manual/IndexedCatalog.h"
#include "sr/manual/LoadedLegs.h"
#include "sr/manual/ManualStore.h"
#include "sr/manual/PlaceQuery.h"
#include "sr/manual/SessionPlaces.h"
#include "sr/manual/Validation.h"

namespace sr::manual {

// Quản lý phiên thao tác thủ công; check, alternatives và place.range luôn dùng SessionPlaces view(catalog_, imported_)
class Session {
    IndexedCatalog catalog_;                // Kho địa điểm chính có chỉ mục
    IndexedCatalog demo_;
    bool simulated_=false;
    bool persistent_=true;
    LoadedLegs entered_; // Chi luu lai thoi gian do nguoi dung tu nhap.
    void selectDay(const std::string& date);
    CatalogStore files_;                    // Kho tệp danh mục địa điểm theo ngày
    std::vector<Place> imported_;           // Danh mục tạm của phiên (từ draft.import)
    std::string sourceRouteId_;
    std::string origin_;
    std::string activeId_;                  // Mã bản nháp đang mở
    std::uint64_t revision_ = 0;            // Phiên bản đồng bộ hiện hành
    bool dirty_ = false;                    // Cờ đánh dấu có chỉnh sửa chưa lưu
    std::string catalogDate_;               // Ngày của ca hoạt động (rỗng khi chưa nạp)
    std::optional<ItineraryEditor> editor_; // Trình chỉnh sửa bản nháp hiện tại
    LoadedLegs legs_;                       // Bảng chặng di chuyển đã nạp
    ScheduleValidator validator_;           // Bộ kiểm tra lịch trình
    ReplacementFinder replacements_;        // Bộ tìm điểm thay thế
    ManualStore store_;                     // Kho lưu trữ bản chụp bản nháp

public:
    // Khởi tạo phiên với thư mục dữ liệu chung cho danh mục và bản nháp
    explicit Session(const std::string& dir) : files_(dir), store_(dir) {}

    // Xử lý một dòng lệnh JSON đầu vào và trả về dòng JSON phản hồi
    std::string handle(const std::string& jsonLine);
};

} // namespace sr::manual
