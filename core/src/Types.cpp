// [N1] Kiểm tra hợp lệ khung tọa độ, ngày lịch và cấu trúc bản nháp H1.
#include "sr/manual/Types.h"

namespace sr::manual {

// --- Kiểm tra khung tọa độ ---

// Kiểm tra tọa độ hai góc hợp lệ và thứ tự biên south <= north, west <= east
void Bounds::validate() const {
    // Kiểm hợp lệ giá trị tọa độ hai góc bằng constructor Coordinates
    (void)Coordinates{south, west};
    (void)Coordinates{north, east};

    // Kiểm tra thứ tự biên nam-bắc và tây-đông
    if (south > north || west > east) {
        throw InvalidInput("bounds order");
    }
}

// Kiểm tra tọa độ p có nằm trong hình chữ nhật [south, north] x [west, east]
bool Bounds::contains(const Coordinates& p) const noexcept {
    return south <= p.lat() && p.lat() <= north && west <= p.lng() && p.lng() <= east;
}

// --- Kiểm tra chuyến đi & bản nháp ---

// Kiểm tra metadata chuyến đi, giới hạn số học và tính hợp lệ ngày lịch YYYY-MM-DD
void Trip::validate() const {
    if (destination && (destinationLabel.find_first_not_of(" \t\r\n")==std::string::npos || destinationLabel.size()>1000))
        throw InvalidInput("destination label");
    if (note.size() > 8000) throw InvalidInput("trip note too long");
    // Kiểm tra tiêu đề, điểm xuất phát không rỗng và phương tiện hợp lệ
    if (title.find_first_not_of(" \t\r\n") == std::string::npos ||
        startLabel.find_first_not_of(" \t\r\n") == std::string::npos ||
        (transport != "WALK" && transport != "MOTORBIKE" &&
         transport != "CAR" && transport != "BICYCLE" &&
         transport != "BUS" && transport != "METRO")) {
        throw InvalidInput("invalid trip metadata");
    }

    // Kiểm tra giới hạn số người, khoảng thời gian, chờ tối đa và ngân sách
    if (people < 1 || departure < 0 || deadline <= departure || deadline > 1440 ||
        maxWait < 0 || (budget && *budget < 0)) {
        throw InvalidInput("trip limits");
    }

    // Kiểm tra đúng mẫu độ dài và dấu phân cách YYYY-MM-DD
    if (date.size() != 10 || date[4] != '-' || date[7] != '-') {
        throw InvalidInput("expected YYYY-MM-DD");
    }

    // Kiểm tra tất cả các ký tự còn lại là chữ số thập phân
    for (std::size_t i = 0; i < date.size(); ++i) {
        if (i != 4 && i != 7 && (date[i] < '0' || date[i] > '9')) {
            throw InvalidInput("invalid date digit");
        }
    }

    // Tách năm/tháng/ngày và đối chiếu số ngày hợp lệ theo lịch Gregory (kể cả năm nhuận)
    const int year = std::stoi(date.substr(0, 4));
    const int month = std::stoi(date.substr(5, 2));
    const int day = std::stoi(date.substr(8, 2));
    const bool leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
    const int days[] = {0, 31, leap ? 29 : 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (year < 1 || month < 1 || month > 12 || day < 1 || day > days[month]) {
        throw InvalidInput("invalid calendar date");
    }
}

// Kiểm tra toàn bộ cấu trúc bản nháp: thông tin chuyến, sức chứa, từng điểm dừng và trùng ID
void Draft::validateShape() const {
    // Kiểm tra phần thông tin chung của chuyến đi
    trip.validate();

    // Kiểm tra số lượng điểm dừng không vượt quá sức chứa
    if (count > kCapacity) {
        throw InvalidInput("draft fields");
    }

    // Kiểm tra từng điểm dừng và đảm bảo không trùng mã địa điểm
    for (std::size_t i = 0; i < count; ++i) {
        const auto& s = stops[i];
        if (trip.destination && s.id=="END") throw InvalidInput("reserved destination id");
        if (s.note.size() > 8000) throw InvalidInput("stop note too long");
        // Kiểm tra mã ID sạch, khác kStartId, thời lượng trong (0, 1440] và đơn giá dương
        if (s.id.empty() || s.id.find_first_not_of(" \t\r\n") != 0 ||
            s.id.find_last_not_of(" \t\r\n") != s.id.size() - 1 || s.id == kStartId ||
            s.visit <= 0 || s.visit > 1440 || (s.estimate && *s.estimate <= 0)) {
            throw InvalidInput("stop fields");
        }
        // Kiểm tra trùng lặp ID với các điểm dừng trước đó
        for (std::size_t j = 0; j < i; ++j) {
            if (stops[j].id == s.id) {
                throw InvalidInput("duplicate id");
            }
        }
    }
}

} // namespace sr::manual
