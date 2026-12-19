// [Owner: N1] Common.cpp — Chuyển đổi chuỗi cho Tag, ErrorCode, FallbackCode và SaveStatus
#include "sr/Common.h"

namespace sr {

namespace {

// Bảng tên chuỗi JSON tương ứng thứ tự enum Tag
const char* const kTagNames[] = {
    "food",
    "cafe",
    "history",
    "culture",
    "nature",
    "shopping",
    "entertainment",
    "checkin"
};

}  // namespace

// --- Chuyển đổi Tag ---
// Phân tích chuỗi tag chữ thường sang enum Tag; không khớp ném InvalidInput
Tag parseTag(const std::string& s) {
    // Đối chiếu tuyến tính với 8 tag cố định
    for (int i = 0; i < 8; ++i) {
        if (s == kTagNames[i]) {
            return static_cast<Tag>(i);
        }
    }
    // Báo lỗi tag không hợp lệ
    throw InvalidInput("unknown tag: " + s);
}

// Chuyển enum Tag sang chuỗi JSON chữ thường
const char* toString(Tag t) noexcept {
    return kTagNames[static_cast<int>(t)];
}

// --- Chuyển đổi mã kết quả JSON ---
// Chuyển ErrorCode sang chuỗi mã lỗi JSON
const char* toString(ErrorCode c) noexcept {
    // Ánh xạ từng mã lỗi hệ thống
    switch (c) {
        case ErrorCode::InvalidInput:      return "INVALID_INPUT";
        case ErrorCode::DataError:         return "DATA_ERROR";
        case ErrorCode::SearchInterrupted: return "SEARCH_INTERRUPTED";
        case ErrorCode::Internal:          return "INTERNAL";
    }
    // Giá trị dự phòng an toàn
    return "INTERNAL";
}

// Chuyển FallbackCode sang chuỗi mã dự phòng JSON
const char* toString(FallbackCode c) noexcept {
    // Ánh xạ từng nguyên nhân không lập được kế hoạch
    switch (c) {
        case FallbackCode::RequiredMissing:  return "REQUIRED_MISSING";
        case FallbackCode::SnapFailed:       return "SNAP_FAILED";
        case FallbackCode::TravelMissing:    return "TRAVEL_MISSING";
        case FallbackCode::HoursUnknown:     return "HOURS_UNKNOWN";
        case FallbackCode::PriceUnknown:     return "PRICE_UNKNOWN";
        case FallbackCode::PriceUnverified:  return "PRICE_UNVERIFIED";
        case FallbackCode::NoRoute:          return "NO_ROUTE";
        case FallbackCode::WaitTooLong:      return "WAIT_TOO_LONG";
        case FallbackCode::MealWindowMissed: return "MEAL_WINDOW_MISSED";
        case FallbackCode::Closed:           return "CLOSED";
        case FallbackCode::TimeTooShort:     return "TIME_TOO_SHORT";
        case FallbackCode::OverBudget:       return "OVER_BUDGET";
        case FallbackCode::NoFeasiblePlan:   return "NO_FEASIBLE_PLAN";
    }
    // Giá trị dự phòng an toàn
    return "NO_FEASIBLE_PLAN";
}

// Chuyển SaveStatus sang chuỗi trạng thái lưu JSON
const char* toString(SaveStatus s) noexcept {
    // Ánh xạ từng trạng thái lưu
    switch (s) {
        case SaveStatus::Saved:        return "SAVED";
        case SaveStatus::AlreadySaved: return "ALREADY_SAVED";
        case SaveStatus::IdConflict:   return "ID_CONFLICT";
        case SaveStatus::SaveFailed:   return "SAVE_FAILED";
    }
    // Giá trị dự phòng an toàn
    return "SAVE_FAILED";
}

}  // namespace sr
