// [Owner: N1] Ngữ cảnh tìm kiếm dùng chung cho Greedy (N6) và quay lui (N1); tạo một lần trong Planner::plan.
#pragma once

#include <chrono>
#include <cstddef>
#include <vector>

#include "sr/Place.h"
#include "sr/Request.h"
#include "sr/Scoring.h"
#include "sr/Travel.h"

namespace sr {

// Giới hạn tài nguyên cho phiên lập lịch và chẩn đoán.
struct SearchLimits {
    std::size_t maxNodesPerSearch = 8'000'000;  // Đủ duyệt hoán vị 50 điểm, độ sâu 4; vẫn giữ hạn thời gian
    std::chrono::milliseconds totalTime{5000};  // Quỹ thời gian tổng cho tối đa 7 lượt tìm kiếm
    int maxSearches = 7;                        // Số lượt tối đa: 1 chính + <= 5 chẩn đoán + 1 thử giờ mới
};

// Dữ liệu bất biến dùng chung truyền vào Greedy và quay lui.
struct SearchContext {
    const Request& request;                       // Yêu cầu lập lịch hiện hành
    const std::vector<const Place*>& candidates;  // Danh sách ứng viên sau Filter (thứ tự ổn định, <= 50)
    const std::vector<long long>& q;              // Điểm lượng tử hóa q[i] (thiếu giá khi cần -> đặt 1)
    const ITravelTimeProvider& times;             // Nguồn tra cứu thời gian di chuyển
    PolicyKind policy;                            // Chính sách chấm điểm đang áp dụng
};

}  // namespace sr
