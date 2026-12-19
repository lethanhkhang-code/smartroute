#include "sr/manual/LoadedLegs.h"
#include <utility>
#include <type_traits>

namespace sr::manual {
namespace {
bool validId(const std::string& id) {
    const char* spaces = " \t\r\n\v\f";
    return !id.empty() && id.find_first_not_of(spaces) == 0 &&
           id.find_last_not_of(spaces) == id.size() - 1;
}
}

std::string LoadedLegs::key(const std::string& from, const std::string& to) {
    // Do dai theo byte cho biet diem cat ngay ca khi ID chua dau hai cham.
    return std::to_string(from.size()) + ":" + from + to;
}

void LoadedLegs::load(std::vector<LegInput> rows) {
    LoadedLegs replacement;
    replacement.upsert(rows);
    rows_ = std::move(replacement.rows_);
}

void LoadedLegs::upsert(const std::vector<LegInput>& rows) {
    if (rows.empty()) return;
    for (const LegInput& row : rows) {
        if (!validId(row.from) || !validId(row.to) || row.from == row.to ||
            row.to == kStartId || row.value.status() == Status::SnapFailed ||
            (row.value.ok() && row.value.minutes() > kMinutesPerDay)) {
            throw InvalidInput("invalid manual leg");
        }
    }

    // Mot dong: tao khoa truoc, Travel chi gom trang thai va so phut.
    // Gan Travel khong nem loi. Chen moi cap phat xong moi noi nut vao bang.
    static_assert(std::is_nothrow_copy_assignable_v<Travel>);
    if (rows.size() == 1) {
        const LegInput& row = rows.front();
        rows_.insertOrAssign(key(row.from, row.to), row.value);
        return;
    }

    // Chi chuyen quyen so huu sau khi ca lo thanh cong. Dong cuoi thang.
    HashMap<std::string, Travel> updated(rows_);
    for (const LegInput& row : rows) {
        updated.insertOrAssign(key(row.from, row.to), row.value);
    }
    rows_ = std::move(updated);
}

// Xoa dung cac canh vao va ra khoi diem doi toa do. Khong xoa khi dang duyet.
void LoadedLegs::invalidate(const std::string& id) {
    std::vector<std::string> stale;
    rows_.forEach([&](const std::string& k, const Travel&) {
        const auto offset=k.find(':')+1;
        const auto length=std::stoull(k.substr(0,offset-1));
        if(k.substr(offset,length)==id || k.substr(offset+length)==id) stale.push_back(k);
    });
    for(const auto& k:stale) rows_.erase(k);
}

Travel LoadedLegs::get(const std::string& from, const std::string& to) const {
    const Travel* value = rows_.find(key(from, to));
    if (!value) return Travel::missing();
    return *value;
}
} // namespace sr::manual
