// [Owner: N4] Place.h — Thực thể địa điểm bất biến (MC1) và danh mục sở hữu địa điểm (MC2)
#pragma once

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "sr/Common.h"
#include "sr/Coordinates.h"

namespace sr {

// --- Giá tham quan/ăn uống (đơn giá theo người, VND) ---
// Nguồn gốc thông tin giá ("UNKNOWN" ở JSON ánh xạ sang std::nullopt<PriceInfo>)
enum class Source {
    Verified,          // Đã kiểm chứng thực tế ("VERIFIED")
    GoogleRange,       // Khoảng giá từ Google ("GOOGLE_RANGE")
    GoogleLevel,       // Mức giá từ Google ("GOOGLE_LEVEL")
    CategoryEstimate,  // Ước lượng theo danh mục ("CATEGORY_ESTIMATE")
    UserEstimate       // Ước lượng do người dùng nhập ("USER_ESTIMATE")
};

// Phân tích chuỗi nguồn giá JSON; sai ném InvalidInput
Source parseSource(const std::string& s);

// Chuyển Source sang chuỗi JSON viết hoa
const char* toString(Source s) noexcept;

// Thông tin khung giá theo đầu người (VND)
struct PriceInfo {
    Money low = 0;                     // Giá thấp nhất (JSON: min)
    Money expected = 0;                // Giá kỳ vọng (JSON: expected)
    Money high = 0;                    // Giá cao nhất (JSON: max)
    Source source = Source::Verified;  // Nguồn xác thực giá
    std::string checkedOn;             // Ngày kiểm tra "YYYY-MM-DD" hoặc rỗng

    // Kiểm tra hợp lệ: 0 <= low <= expected <= high; expected == 0 chỉ khi Verified; sai ném InvalidInput
    void validate() const;
};

// --- Giờ hoạt động ---
// Khung giờ mở cửa [open, close] tính theo phút từ 0h ngày khởi hành (close > open)
struct TimeWindow {
    Minute open = 0;   // Phút mở cửa
    Minute close = 0;  // Phút đóng cửa
};

using Windows = std::vector<TimeWindow>;  // Danh sách khung giờ đã sắp tăng và không chồng lấn

// Nguồn dữ liệu giờ mở cửa (JSON hours_source: "CURRENT", "REGULAR", "UNKNOWN")
// Quy ước: null -> Hours::Unknown + rỗng; [] -> đóng cả ngày (Current/Regular + rỗng)
enum class Hours {
    Current,  // Giờ thực tế ngày hiện hành ("CURRENT")
    Regular,  // Giờ hoạt động định kỳ ("REGULAR")
    Unknown   // Không rõ giờ mở cửa ("UNKNOWN")
};

// Phân tích chuỗi nguồn giờ mở cửa JSON; sai ném InvalidInput
Hours parseHours(const std::string& s);

// Chuyển Hours sang chuỗi JSON viết hoa
const char* toString(Hours h) noexcept;

// --- Thực thể địa điểm ---
// Địa điểm bất biến luôn hợp lệ sau khi khởi tạo
class Place {
public:
    // Khởi tạo và kiểm tra toàn bộ bất biến địa điểm; sai ném InvalidInput
    Place(std::string id, std::string name, Coordinates pos, TagMask tags, std::optional<double> rating,
          Minute visitMinutes, std::optional<PriceInfo> price, Hours hours, Windows windows);

    // Lấy mã định danh duy nhất
    const std::string& id() const noexcept { return id_; }

    // Lấy tên hiển thị địa điểm
    const std::string& name() const noexcept { return name_; }

    // Lấy tọa độ địa lý
    const Coordinates& pos() const noexcept { return pos_; }

    // Lấy mặt nạ tập tag
    TagMask tags() const noexcept { return tags_; }

    // Kiểm tra địa điểm có chứa tag t
    bool has(Tag t) const noexcept { return (tags_ & tagBit(t)) != 0; }

    // Lấy điểm đánh giá tùy chọn trong [0, 5]
    const std::optional<double>& rating() const noexcept { return rating_; }

    // Lấy thời lượng tham quan (phút > 0)
    Minute visit() const noexcept { return visit_; }

    // Lấy thông tin giá tùy chọn
    const std::optional<PriceInfo>& price() const noexcept { return price_; }

    // Lấy nguồn giờ mở cửa
    Hours hours() const noexcept { return hours_; }

    // Lấy danh sách khung giờ mở cửa đã chuẩn hóa
    const Windows& windows() const noexcept { return windows_; }

    // Tạo bản sao địa điểm với thông tin giá mới (giá mới phải hợp lệ)
    Place withPrice(std::optional<PriceInfo> price) const;

private:
    std::string id_;                  // Mã định danh (khác rỗng, không khoảng trắng đầu/cuối, khác "START")
    std::string name_;                // Tên địa điểm (không toàn khoảng trắng)
    Coordinates pos_;                 // Tọa độ WGS84
    TagMask tags_;                    // Mặt nạ bit tag (khác 0)
    std::optional<double> rating_;    // Điểm đánh giá [0..5] hoặc rỗng
    Minute visit_;                    // Thời lượng tham quan (phút > 0)
    std::optional<PriceInfo> price_;  // Thông tin giá hoặc rỗng (UNKNOWN)
    Hours hours_;                     // Nguồn giờ hoạt động
    Windows windows_;                 // Các khung giờ mở cửa hợp lệ
};

// --- Danh mục địa điểm ---
// Sở hữu các Place qua unique_ptr; tra cứu trả con trỏ mượn chỉ hợp lệ trước khi remove/hủy
class PlaceCatalog {
public:
    // Thêm địa điểm mới (nhận quyền sở hữu); nullptr hoặc trùng ID ném InvalidInput
    void add(std::unique_ptr<Place> p);

    // Tìm địa điểm theo ID; trả nullptr nếu không có
    const Place* find(const std::string& id) const noexcept;

    // Xóa và hủy địa điểm theo ID; trả false nếu không tồn tại
    bool remove(const std::string& id);

    // Số lượng địa điểm hiện có trong danh mục
    std::size_t size() const noexcept { return items_.size(); }

    // Trả danh sách con trỏ mượn theo đúng thứ tự thêm (ổn định cho Planner)
    std::vector<const Place*> all() const;

private:
    std::vector<std::unique_ptr<Place>> items_;  // Danh sách sở hữu Place theo thứ tự thêm
};

}  // namespace sr
