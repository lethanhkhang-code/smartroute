// [N1] Các kiểu DTO và giao diện biên cho H1; không lưu con trỏ mượn dài hạn.
#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include "sr/Leg.h"
#include "sr/Place.h"

namespace sr::manual {

// --- Giới hạn & Khung tọa độ ---

constexpr std::size_t kCapacity = 20; // Số điểm dừng tối đa trong một bản nháp

// Hình chữ nhật tọa độ địa lý [south, north] x [west, east]
struct Bounds {
    double south; // Vĩ độ biên nam
    double west;  // Kinh độ biên tây
    double north; // Vĩ độ biên bắc
    double east;  // Kinh độ biên đông

    // Kiểm tra hợp lệ tọa độ và thứ tự biên (sai -> InvalidInput)
    void validate() const;

    // Kiểm tra tọa độ p có nằm trong hoặc trên biên khung không
    bool contains(const Coordinates& p) const noexcept;
};

// --- Cấu trúc bản nháp lịch trình ---

// Một điểm dừng trong bản nháp lịch trình
struct Stop {
    std::string id;                 // Mã địa điểm
    Minute visit = 1;               // Thời lượng tham quan (phút)
    std::optional<Money> estimate;  // Đơn giá dự kiến (VND/người; rỗng = dùng giá danh mục)
    std::string meal;               // Nhãn bữa ăn (metadata từ H2; H1 không tự gán)
    std::string note;
};

// Thông tin chung và ràng buộc của chuyến đi
struct Trip {
    std::string title;           // Tiêu đề chuyến đi
    std::string date;            // Ngày thực hiện (YYYY-MM-DD)
    std::string startLabel;      // Tên điểm xuất phát
    std::string transport;       // Phương tiện di chuyển ("WALK" hoặc "MOTORBIKE")
    Coordinates start{0, 0};     // Tọa độ điểm xuất phát
    Minute departure = 480;      // Giờ khởi hành (phút từ 0h)
    Minute deadline = 960;       // Mốc kết thúc tối đa (phút từ 0h)
    Minute maxWait = 15;         // Thời gian chờ mở cửa tối đa (phút)
    int people = 1;              // Số người tham gia
    std::optional<Money> budget; // Ngân sách tối đa cho cả nhóm (VND)
    std::string note;
    std::optional<Coordinates> destination;
    std::string destinationLabel;

    // Kiểm tra hợp lệ metadata, giới hạn thời gian và ngày lịch (sai -> InvalidInput)
    void validate() const;
};

// Bản nháp lịch trình gồm thông tin chuyến và mảng cố định tối đa kCapacity điểm dừng
struct Draft {
    Trip trip;                 // Thông tin chuyến đi
    Stop stops[kCapacity]{};   // Mảng điểm dừng theo thứ tự tham quan
    std::size_t count = 0;     // Số điểm dừng đang sử dụng

    // Kiểm tra hợp lệ chuyến đi, giới hạn count, từng điểm dừng và trùng ID (sai -> InvalidInput)
    void validateShape() const;
};

// --- Chỉ mục & Tập tham chiếu mượn ---

// Khóa chỉ mục vị trí gắn với chỉ số slot trong kho địa điểm
struct PointKey {
    double lat = 0;   // Vĩ độ
    double lng = 0;   // Kinh độ
    std::string id;   // Mã địa điểm (phá hòa khi trùng vĩ độ)
    std::size_t slot; // Chỉ số slot lưu trữ trong kho
};

// Tập con trỏ mượn trong một thao tác đọc; không giữ qua lần cập nhật kho hoặc phiên
using PlaceRefs = std::vector<const Place*>;

// --- Kết quả kiểm lịch ---

// Các mã cảnh báo và xung đột khi kiểm tra lịch trình
enum class Issue {
    MissingPlace,  // Thiếu thông tin địa điểm trong kho
    MissingTravel, // Chưa có thời gian di chuyển cho chặng
    NoRoute,       // Không tìm thấy tuyến đường di chuyển
    UnknownHours,  // Chưa rõ khung giờ mở cửa
    Closed,        // Địa điểm đóng cửa vào thời điểm đến
    LongWait,      // Thời gian chờ mở cửa vượt maxWait
    Late,          // Kết thúc trễ hơn mốc deadline
    UnknownPrice,  // Chưa rõ đơn giá địa điểm
    OverBudget     // Tổng chi phí vượt quá ngân sách
};

// Kết quả đánh giá chi tiết cho một điểm dừng trong lịch trình
struct Row {
    std::string id;                    // Mã điểm dừng
    std::optional<Minute> arrival;     // Thời điểm đến nơi (phút)
    std::optional<Minute> wait;        // Thời gian chờ mở cửa (phút)
    std::optional<Minute> begin;       // Thời điểm bắt đầu tham quan (phút)
    std::optional<Minute> finish;      // Thời điểm rời điểm (phút)
    std::optional<Money> groupCost;    // Chi phí cho cả nhóm (VND)
    std::optional<Source> priceSource; // Nguồn giá đã áp dụng
    std::optional<Minute> shortBy;     // Số phút thiếu giờ mở cửa (khi Closed có ca chứa giờ đến)
    std::vector<Issue> issues;         // Danh sách vấn đề phát sinh tại điểm này
};

// Kết luận tổng thể sau khi kiểm tra lịch trình
enum class Verdict {
    Ok,         // Hợp lệ hoàn toàn, không lỗi và không cảnh báo
    Warning,    // Hợp lệ nhưng có cảnh báo (vd: chờ lâu, vượt ngân sách nhẹ tùy quy tắc)
    Incomplete, // Thiếu dữ liệu (giờ mở cửa, giá, hoặc thời gian di chuyển)
    Conflict    // Xung đột lịch trình (đóng cửa, trễ giờ, không có đường, thiếu điểm)
};

// Báo cáo tổng hợp kết quả kiểm tra bản nháp
struct Report {
    Verdict verdict = Verdict::Incomplete; // Kết luận tổng thể
    std::vector<Row> rows;                 // Kết quả chi tiết từng điểm dừng
    std::vector<Issue> issues;             // Danh sách vấn đề mức toàn chuyến
    Money knownCost = 0;                   // Tổng chi phí đã biết của cả nhóm (VND)
    std::size_t unknownCount = 0;          // Số điểm chưa rõ giá
    std::optional<Minute> finish;          // Thời điểm kết thúc điểm cuối (nếu tính được)
    bool hasDestination = false;
    std::optional<Minute> destinationArrival;
};

// --- Giao diện kho địa điểm & chặng di chuyển ---

// Giao diện chỉ đọc để tra cứu và lọc địa điểm
class IPlaces {
public:
    virtual ~IPlaces() = default;

    // Tra cứu con trỏ mượn tới địa điểm theo ID (không có -> nullptr)
    virtual const Place* find(const std::string& id) const = 0;

    // Lấy danh sách địa điểm nằm trong khung box theo thứ tự (lat, id)
    virtual PlaceRefs range(Bounds box) const = 0;

    // Kiểm tra mã địa điểm có đã bị gỡ không
    virtual bool retired(const std::string&) const { return false; }
};

// Bản ghi đầu vào cho một chặng di chuyển có hướng
struct LegInput {
    std::string from;                 // Mã điểm xuất phát của chặng
    std::string to;                   // Mã điểm đích của chặng
    Travel value = Travel::missing(); // Thông tin thời gian/trạng thái di chuyển
};

// Giao diện chỉ đọc để tra cứu thời gian di chuyển có hướng
class ILegs {
public:
    virtual ~ILegs() = default;

    // Tra cứu thông tin di chuyển từ điểm from đến điểm to
    virtual Travel get(const std::string& from, const std::string& to) const = 0;
};

} // namespace sr::manual
