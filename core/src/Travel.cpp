// Cài đặt MatrixProvider lưu trữ và tra cứu thời gian di chuyển theo cặp điểm.
#include "sr/Travel.h"

namespace sr {

// Ghi hoặc cập nhật thông tin di chuyển cho chặng (from -> to).
void MatrixProvider::put(const std::string& from, const std::string& to, Travel t) {
    // Kiểm tra ID hai đầu chặng không rỗng và khác nhau
    if (from.empty() || to.empty() || from == to) {
        throw InvalidInput("matrix: bad leg " + from + "->" + to);
    }

    // Lưu hoặc ghi đè bản ghi vào bảng tra cứu
    data_.insert_or_assign({from, to}, t);
}

// Tra cứu thông tin di chuyển cho cặp điểm; không tồn tại trả Travel::missing().
Travel MatrixProvider::get(const std::string& from, const std::string& to) const {
    // Tìm khóa cặp (from, to) trong bảng
    auto it = data_.find({from, to});
    return it == data_.end() ? Travel::missing() : it->second;
}

}  // namespace sr
