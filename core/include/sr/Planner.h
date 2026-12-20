// [Owner: N1] Điều phối lập lịch: Filter -> score/q -> Greedy -> quay lui -> chẩn đoán FALLBACK.
// plan() không ghi tệp và không phụ thuộc repository.
#pragma once

#include <optional>
#include <string>
#include <vector>

#include "sr/Common.h"
#include "sr/PlanComparator.h"
#include "sr/Route.h"
#include "sr/SearchContext.h"

namespace sr {

// Thống kê quá trình tìm kiếm lập lịch.
struct PlanStats {
    std::size_t nodes = 0;       // Số nút DFS của lượt tìm kiếm chính
    std::size_t totalNodes = 0;  // Tổng số nút của mọi lượt tìm kiếm
    int searches = 0;            // Số lượt tìm kiếm đã chạy (<= 7)
    bool greedyFound = false;    // Đánh dấu Greedy tìm được phương án khởi tạo
    bool exhaustive = true;      // Tìm kiếm vét cạn hoàn tất (ngắt -> SearchInterrupted)
    long long elapsedMs = 0;     // Tổng thời gian thực thi (ms)
};

// Kết quả lập lịch: phương án hợp lệ (Ok) hoặc chẩn đoán thất bại (Fallback).
struct PlanOutcome {
    // Phân loại kết quả đầu ra.
    enum class Kind {
        Ok,       // Tìm được lịch trình tối ưu
        Fallback  // Không tìm được lịch khả thi, trả chẩn đoán
    };

    Kind kind = Kind::Fallback;  // Trạng thái kết quả

    // --- Nhánh Ok ---
    std::optional<Route> route;  // Lịch trình tối ưu tìm được
    PlanKey key;                 // Khóa so sánh phương án tối ưu

    // --- Nhánh Fallback (đúng một lý do theo quy trình 4 bước) ---
    FallbackCode reason = FallbackCode::NoFeasiblePlan;  // Mã lý do chẩn đoán chính
    std::string message;                                 // Thông báo tiếng Việt cho người dùng
    std::string suggestion;                              // Gợi ý điều chỉnh (có thể rỗng)
    std::optional<Minute> suggestedDeparture;            // Giờ khởi hành gợi ý (WAIT_TOO_LONG)
    std::optional<Money> extraBudgetNeeded;              // Ngân sách cần thêm (OVER_BUDGET)
    std::optional<Minute> extraMinutesNeeded;            // Quỹ thời gian cần thêm (TIME_TOO_SHORT)
    std::vector<std::string> evidenceIds;                // Danh sách ID điểm/chặng làm bằng chứng

    // --- Dữ liệu dùng chung ---
    std::vector<std::pair<std::string, std::string>> filtered;  // Cặp (id, FilterReason) cảnh báo đã lọc
    PlanStats stats;                                            // Số liệu thống kê tìm kiếm
};

// Bộ điều phối lập lịch trình tối ưu.
class Planner {
public:
    // Khởi tạo Planner; times và policy phải sống lâu hơn đối tượng Planner.
    Planner(const ITravelTimeProvider& times, const ScoringPolicy& policy, SearchLimits limits = {});

    // Lập lịch tối đa 50 ứng viên; vượt số ứng viên -> InvalidInput, vượt tài nguyên -> SearchInterrupted.
    // Luồng: filterCandidates -> q -> greedy -> quay lui (undoLast, cắt nhánh an toàn) -> Ok hoặc chẩn đoán (<= 6 lượt).
    PlanOutcome plan(const Request& r, const std::vector<const Place*>& candidates) const;

private:
    const ITravelTimeProvider& times_;  // Nguồn thời gian di chuyển giữa các điểm
    const ScoringPolicy& policy_;       // Chiến lược chấm điểm địa điểm
    SearchLimits limits_;               // Giới hạn số nút, thời gian và số lượt
};

}  // namespace sr
