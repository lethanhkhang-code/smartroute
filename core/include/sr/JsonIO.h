// [Owner: N1] SmartRoute V2.3 - JsonIO.h
// Chuyển đổi JSON <-> đối tượng nghiệp vụ (nlohmann/json 3.11.3 chỉ include trong JsonIO.cpp; CONTRACT.md mục 4).
#pragma once

#include <iosfwd>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "sr/Common.h"
#include "sr/Place.h"
#include "sr/Planner.h"
#include "sr/Request.h"
#include "sr/Repository.h"
#include "sr/Travel.h"

namespace sr {

// Gói dữ liệu đầu vào lõi sau khi phân tích JSON
struct CoreInput {
    std::unique_ptr<Request> request;  // Yêu cầu lập lịch (dùng unique_ptr vì không có ctor mặc định)
    PlaceCatalog places;               // Danh mục địa điểm giữ đúng thứ tự mảng "places"
    MatrixProvider matrix{"matrix"};   // Bảng thời gian từ "travel_minutes" ("fake" khi Fake, rỗng khi Graph)
};

// Dữ liệu đầu vào lệnh save
struct SaveInput {
    std::string routeId;  // Mã định danh lộ trình cần lưu
    std::string payload;  // Chuỗi JSON chuẩn hóa lấy nguyên văn từ "payload_canonical"
};

// --- Phân tích đầu vào ---

// Đọc và chuẩn hóa JSON đầu vào từ luồng; ném InvalidInput ("<đường dẫn JSON>: <lý do>") nếu sai cú pháp/kiểu/miền
CoreInput parseCoreInput(std::istream& in, ProviderKind provider);

// Đọc JSON đầu vào lệnh save ({"route_id","payload_canonical"}); ném InvalidInput nếu sai định dạng
SaveInput parseSaveInput(std::istream& in);

// --- Chuyển đổi thời gian ISO-8601 ---

// Chuyển chuỗi ISO-8601 ("YYYY-MM-DDTHH:MM:00+HH:MM|Z") sang phút từ 0h địa phương (0..1439); ném InvalidInput nếu sai
Minute minuteOfDay(const std::string& iso8601);

// Giữ ngày và múi giờ của baseIso, đặt thời điểm thành phút m (m >= 1440 chuyển sang ngày kế tiếp)
std::string isoAtMinute(const std::string& baseIso, Minute m);

// --- Xuất kết quả JSON (đúng một dòng) ---

// Ghi một dòng JSON kết quả lập lịch ra luồng out
void writePlanResult(std::ostream& out, const PlanOutcome& o, const Request& r, const ITravelTimeProvider& times);

// Ghi một dòng JSON báo lỗi ra luồng out
void writeError(std::ostream& out, ErrorCode code, const std::string& message);

// Ghi một dòng JSON danh sách lịch sử lộ trình đã lưu ra luồng out
void writeHistoryResult(std::ostream& out, const std::vector<SavedRoute>& rows);

// Ghi một dòng JSON kết quả lưu lộ trình ra luồng out
void writeSaveResult(std::ostream& out, SaveStatus s, const std::string& routeId);

}  // namespace sr
