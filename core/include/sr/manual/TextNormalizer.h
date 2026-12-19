// [N4] Chuẩn hóa chuỗi UTF-8 phục vụ so khớp tên địa điểm.
#pragma once

#include "sr/manual/Types.h"

namespace sr::manual {

// Chuẩn hóa NFC, bỏ dấu tiếng Việt (kể cả đ/Đ) và đưa về khóa tìm kiếm chữ thường
std::string searchKey(const std::string& utf8);

} // namespace sr::manual
