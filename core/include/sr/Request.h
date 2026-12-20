// [Owner: N4] Mô hình yêu cầu lập lịch đã chuẩn hóa ngân sách cả nhóm và luôn hợp lệ sau khởi tạo.
#pragma once

#include <optional>
#include <map>
#include <string>
#include <vector>

#include "sr/Common.h"
#include "sr/Coordinates.h"
#include "sr/Place.h"

namespace sr {

// --- Enum cấu hình yêu cầu ---

// Chế độ kiểm soát ngân sách ("STRICT", "FLEXIBLE").
enum class BudgetMode {
    Strict,   // Khống chế chặt theo giá trần đã xác minh
    Flexible  // Khống chế theo chi phí kỳ vọng
};

// Phạm vi đơn vị ngân sách đầu vào ("WHOLE_GROUP", "PER_PERSON").
enum class BudgetScope {
    WholeGroup,  // Tổng ngân sách cho cả nhóm
    PerPerson    // Ngân sách tính trên từng người
};

// Chính sách tối ưu điểm ("RATING", "BALANCED", "COST").
enum class PolicyKind {
    Rating,    // Ưu tiên điểm đánh giá
    Balanced,  // Cân bằng đánh giá và chi phí
    Cost       // Ưu tiên chi phí thấp
};

// Loại nguồn cung cấp thời gian di chuyển (CLI --provider=matrix|graph|fake).
enum class ProviderKind {
    Matrix,  // Bảng thời gian từ ma trận JSON
    Graph,   // Tính trực tiếp trên đồ thị mạng đường
    Fake     // Bảng thời gian giả lập kiểm thử
};

// --- Chuyển đổi chuỗi và chuẩn hóa ngân sách ---

// Phân tích chuỗi chế độ ngân sách (sai -> InvalidInput).
BudgetMode parseBudgetMode(const std::string& s);

// Phân tích chuỗi phạm vi ngân sách (sai -> InvalidInput).
BudgetScope parseBudgetScope(const std::string& s);

// Phân tích chuỗi chính sách chấm điểm, không phân biệt hoa thường (sai -> InvalidInput).
PolicyKind parsePolicy(const std::string& s);

// Phân tích chuỗi loại nguồn thời gian (sai -> InvalidInput).
ProviderKind parseProvider(const std::string& s);

// Chuyển BudgetMode sang chuỗi chuẩn JSON.
const char* toString(BudgetMode m) noexcept;

// Chuyển PolicyKind sang chuỗi chuẩn JSON.
const char* toString(PolicyKind p) noexcept;

// Chuyển ProviderKind sang chuỗi chuẩn CLI/JSON.
const char* toString(ProviderKind p) noexcept;

// Chuẩn hóa ngân sách về phạm vi cả nhóm (amount < 0, people < 1 hoặc tràn int64 -> InvalidInput).
Money normalizeBudget(Money amount, int people, BudgetScope scope);

// --- Dữ liệu đầu vào yêu cầu ---

// Ràng buộc một bữa ăn bắt buộc trong lịch trình.
struct MealRequirement {
    std::string meal;       // Mã bữa không rỗng, duy nhất trong request (vd "LUNCH")
    Tag tag = Tag::Food;    // Nhãn địa điểm phù hợp để gán bữa
    TimeWindow window;      // Khung giờ [open, close] tính từ 0h ngày đi (+1440 hôm sau)
};

// Tập trường dữ liệu thô theo đơn vị chuẩn dùng để dựng Request.
struct RequestFields {
    std::string startLabel;                        // Nhãn hiển thị điểm xuất phát
    Coordinates start{0.0, 0.0};                   // Tọa độ điểm xuất phát
    std::string departureAt;                       // Chuỗi ISO 8601 có múi giờ (giữ để xuất lại)
    Minute departure = 0;                          // Phút khởi hành từ 0h địa phương (0..1439)
    Minute timeMinutes = 0;                        // Tổng quỹ thời gian chuyến đi (phút)
    Money budget = 0;                              // Ngân sách cả nhóm đã chuẩn hóa
    BudgetMode budgetMode = BudgetMode::Flexible;  // Chế độ kiểm soát ngân sách
    int partySize = 1;                             // Số lượng người tham gia
    int minStops = 1;                              // Số điểm dừng tối thiểu
    int maxStops = kMaxStops;                      // Số điểm dừng tối đa (<= kMaxStops)
    std::optional<double> minRating;               // Ngưỡng sao tối thiểu (nullopt = không lọc)
    double maxDistanceKm = 0;                      // Bán kính tìm kiếm tối đa từ START (km)
    PolicyKind policy = PolicyKind::Balanced;      // Chính sách chấm điểm ưu tiên
    TagMask required = 0;                          // Tập nhãn bắt buộc phải có
    TagMask preferred = 0;                         // Tập nhãn ưu tiên (không giao required)
    std::vector<MealRequirement> meals;            // Danh sách ràng buộc bữa ăn
    Minute maxWait = kDefaultMaxWait;              // Thời gian chờ tối đa cho phép (phút)
    std::vector<std::vector<std::string>> requiredPlaceGroups;
    bool optimizeDistance = false;
    std::map<std::pair<std::string,std::string>,double> distanceEdges;
    std::optional<Coordinates> destination;
    std::string destinationLabel;
};

// --- Lớp Request bất biến ---

// Yêu cầu lập lịch đã xác thực đầy đủ ràng buộc nghiệp vụ.
class Request {
public:
    // Khởi tạo và kiểm tra toàn bộ bất biến đầu vào (vi phạm -> InvalidInput).
    explicit Request(RequestFields f);

    // Trả tham chiếu hằng tới toàn bộ bộ trường gốc.
    const RequestFields& fields() const noexcept { return f_; }

    // --- Truy cập nhanh ---
    Minute departure() const noexcept { return f_.departure; }                    // Phút khởi hành
    Minute timeMinutes() const noexcept { return f_.timeMinutes; }                // Quỹ thời gian (phút)
    Minute tripEnd() const noexcept { return f_.departure + f_.timeMinutes; }     // Mốc kết thúc chuyến
    Money budget() const noexcept { return f_.budget; }                           // Ngân sách cả nhóm
    BudgetMode budgetMode() const noexcept { return f_.budgetMode; }              // Chế độ ngân sách
    int partySize() const noexcept { return f_.partySize; }                       // Số người trong nhóm
    int minStops() const noexcept { return f_.minStops; }                         // Số điểm tối thiểu
    int maxStops() const noexcept { return f_.maxStops; }                         // Số điểm tối đa
    PolicyKind policy() const noexcept { return f_.policy; }                      // Chính sách chấm điểm
    TagMask required() const noexcept { return f_.required; }                     // Nhãn bắt buộc
    TagMask preferred() const noexcept { return f_.preferred; }                   // Nhãn ưu tiên
    const std::vector<MealRequirement>& meals() const noexcept { return f_.meals; }  // Danh sách bữa ăn
    Minute maxWait() const noexcept { return f_.maxWait; }                        // Thời gian chờ tối đa

    // --- Tạo bản sao điều chỉnh điều kiện (dùng cho chẩn đoán / thử giờ mới, luôn validate lại) ---

    // Tạo bản sao thay đổi mốc giờ khởi hành.
    Request withDeparture(Minute departure, std::string departureAt) const;

    // Tạo bản sao thay đổi quỹ thời gian.
    Request withTimeMinutes(Minute t) const;

    // Tạo bản sao thay đổi ngân sách cả nhóm.
    Request withBudget(Money b) const;

    // Tạo bản sao thay đổi ngưỡng chờ tối đa.
    Request withMaxWait(Minute w) const;

    // Tạo bản sao nới rộng khung giờ bữa ăn (giữ nguyên tên, tag và số lượng bữa).
    Request withoutMealWindows() const;

private:
    RequestFields f_;  // Bộ trường dữ liệu đã xác thực
};

}  // namespace sr
