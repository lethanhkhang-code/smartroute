// [Owner: N1] Common.h — Kiểu dữ liệu dùng chung, hằng số, ngoại lệ, tag và mã kết quả
// Mọi thay đổi trong tệp này phải thông báo cả nhóm.
#pragma once

#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>

namespace sr {

// --- Đơn vị & kiểu dữ liệu (không dùng số thực cho tiền, phút, trọng số cạnh) ---
using Minute     = int;           // Phút tính từ 0h ngày khởi hành (có thể > 1440)
using Money      = std::int64_t;  // Số tiền nguyên (VND)
using Millimeter = std::int64_t;  // Trọng số cạnh đồ thị (mm, làm tròn từ length_m * 1000)
using VertexId   = std::int32_t;  // Chỉ số đỉnh liên tiếp [0..V-1]
using EdgeId     = std::int32_t;  // Chỉ số cung liên tiếp [0..E-1]
using OsmId      = std::int64_t;  // Mã nút OSM 64-bit

// --- Hằng số giới hạn hệ thống ---
constexpr int        kMaxStops       = 4;                                    // Số điểm dừng tối đa
constexpr int        kMaxCandidates  = 15;                                   // Số ứng viên tối đa (không tính START)
constexpr int        kMaxPoints      = 16;                                   // Tổng số điểm tối đa (START + 15)
constexpr Minute     kDefaultMaxWait = 15;                                   // Thời gian chờ mặc định (phút)
constexpr Minute     kMinutesPerDay  = 1440;                                 // Số phút trong 1 ngày
constexpr Millimeter kInfDist        = std::numeric_limits<Millimeter>::max(); // Khoảng cách vô cùng
constexpr VertexId   kNoVertex       = -1;                                   // Đỉnh không tồn tại
constexpr EdgeId     kNoEdge         = -1;                                   // Cung không tồn tại
inline const std::string kStartId    = "START";                              // Mã điểm xuất phát mặc định

// --- Ngoại lệ chuẩn ---
// Lỗi dữ liệu đầu vào (JSON, tham số, ngoài miền) -> ERROR INVALID_INPUT, exit 2
struct InvalidInput : std::invalid_argument {
    using std::invalid_argument::invalid_argument;
};

// Lỗi tệp dữ liệu hỏng/thiếu (CSV, JSONL, khóa tệp) -> ERROR DATA_ERROR, exit 4
struct DataError : std::runtime_error {
    using std::runtime_error::runtime_error;
};

// Lỗi vượt giới hạn nút duyệt hoặc thời gian -> ERROR SEARCH_INTERRUPTED, exit 3
struct SearchInterrupted : std::runtime_error {
    using std::runtime_error::runtime_error;
};

// Lỗi hàm chưa cài đặt (stub) -> ERROR INTERNAL, exit 5
struct NotImplemented : std::logic_error {
    // Khởi tạo thông điệp stub chuẩn
    explicit NotImplemented(const std::string& what)
        : std::logic_error("NOT_IMPLEMENTED: " + what) {}
};

// --- Tag địa điểm (8 tag cố định, lưu dạng bitmask) ---
// Danh sách 8 thẻ phân loại địa điểm
enum class Tag : std::uint8_t {
    Food = 0,       // Ăn uống
    Cafe,           // Cà phê
    History,        // Lịch sử
    Culture,        // Văn hóa
    Nature,         // Thiên nhiên
    Shopping,       // Mua sắm
    Entertainment,  // Giải trí
    Checkin         // Check-in / chụp ảnh
};

using TagMask = std::uint8_t;  // Mặt nạ bit biểu diễn tập tag

// Tạo bit mặt nạ cho một tag
constexpr TagMask tagBit(Tag t) noexcept { return static_cast<TagMask>(1u << static_cast<unsigned>(t)); }

// Kiểm tra have chứa đủ toàn bộ bit của need
constexpr bool hasAll(TagMask have, TagMask need) noexcept { return (have & need) == need; }

// Phân tích chuỗi tag chữ thường ("food".."checkin"); sai ném InvalidInput
Tag parseTag(const std::string& s);

// Chuyển Tag sang chuỗi JSON chữ thường
const char* toString(Tag t) noexcept;

// --- Mã kết quả JSON ---
// Mã lỗi cấp hệ thống trả ra JSON
enum class ErrorCode {
    InvalidInput,       // Đầu vào không hợp lệ
    DataError,          // Lỗi dữ liệu/tệp
    SearchInterrupted,  // Ngắt tìm kiếm do vượt ngưỡng
    Internal            // Lỗi nội bộ / stub
};

// Mã nguyên nhân dự phòng (fallback) khi không lập được lộ trình chuẩn
enum class FallbackCode {
    RequiredMissing,   // Thiếu điểm bắt buộc
    SnapFailed,        // Không gắn được tọa độ lên đồ thị
    TravelMissing,     // Thiếu thời gian di chuyển giữa cặp điểm
    HoursUnknown,      // Không rõ giờ mở cửa
    PriceUnknown,      // Không rõ giá
    PriceUnverified,   // Giá chưa được xác thực
    NoRoute,           // Không có đường đi
    WaitTooLong,       // Thời gian chờ vượt giới hạn
    MealWindowMissed,  // Lỡ khung giờ ăn
    Closed,            // Địa điểm đóng cửa
    TimeTooShort,      // Không đủ quỹ thời gian
    OverBudget,        // Vượt ngân sách
    NoFeasiblePlan     // Không tồn tại phương án khả thi
};

// Trạng thái thao tác lưu lịch sử/nháp
enum class SaveStatus {
    Saved,         // Đã lưu mới
    AlreadySaved,  // Đã lưu trước đó (trùng khớp)
    IdConflict,    // Xung đột mã định danh
    SaveFailed     // Lưu thất bại do lỗi I/O
};

// Chuyển ErrorCode sang chuỗi JSON viết hoa
const char* toString(ErrorCode c) noexcept;

// Chuyển FallbackCode sang chuỗi JSON viết hoa
const char* toString(FallbackCode c) noexcept;

// Chuyển SaveStatus sang chuỗi JSON viết hoa
const char* toString(SaveStatus s) noexcept;

// --- Mã thoát tiến trình (Gateway đọc cả exit code và JSON) ---
namespace exitcode {

constexpr int kOk                = 0;  // Thành công (OK/FALLBACK hoặc SAVED/ALREADY_SAVED)
constexpr int kInvalidInput      = 2;  // Lỗi đầu vào không hợp lệ
constexpr int kSearchInterrupted = 3;  // Lỗi ngắt tìm kiếm
constexpr int kDataError         = 4;  // Lỗi tệp dữ liệu
constexpr int kInternal          = 5;  // Lỗi nội bộ
constexpr int kIdConflict        = 6;  // Lỗi xung đột mã định danh
constexpr int kSaveFailed        = 7;  // Lỗi ghi/lưu tệp

}  // namespace exitcode

}  // namespace sr
