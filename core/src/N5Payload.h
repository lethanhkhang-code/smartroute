#pragma once
#include "sr/N2Csv.h"
#include <string_view>
#include <charconv>
#include <cstdint>

namespace sr::history {
// Gateway da chuan hoa JSON khong co khoang trang ngoai chuoi.
// Chi kiem tra cu phap de loai dong hong. Khong dung lai hay doi byte payload.
// Moi ky tu duoc duyet mot lan. Stack theo do sau, co chan de tranh tran.
class PayloadCheck {
    std::string_view text;
    std::size_t pos = 0;

    bool take(char c) {
        if (pos >= text.size() || text[pos] != c) return false;
        ++pos;
        return true;
    }

    // V1 chi dung so nguyen cho tien va thoi gian. Khong chap nhan so tran.
    bool number() {
        const char* first = text.data() + pos;
        const char* end = text.data() + text.size();
        std::int64_t amount = 0;
        const auto parsed = std::from_chars(first,end,amount);
        if (parsed.ec != std::errc{}) return false;
        if (*first == '-') ++first;
        if (*first == '0' && parsed.ptr - first > 1) return false;
        pos = parsed.ptr - text.data();
        return true;
    }

    int hexUnit() {
        if (text.size() - pos < 4) return -1;
        unsigned int unit = 0;
        const char* first = text.data() + pos;
        const auto parsed = std::from_chars(first,first+4,unit,16);
        if (parsed.ec != std::errc{} || parsed.ptr != first+4) return -1;
        pos += 4;
        return static_cast<int>(unit);
    }

    bool unicodeEscape() {
        const int high = hexUnit();
        if (high < 0) return false;
        if (high < 0xD800 || high > 0xDFFF) return true;
        // Ky tu ngoai BMP can du cap ma UTF-16, cao truoc thap sau.
        if (high > 0xDBFF || !take('\\') || !take('u')) return false;
        const int low = hexUnit();
        return low >= 0xDC00 && low <= 0xDFFF;
    }

    bool quoted() {
        if (!take('"')) return false;
        while (pos < text.size()) {
            if (take('"')) return true;
            if (take('\\')) {
                if (take('u')) {
                    if (!unicodeEscape()) return false;
                } else {
                    const std::string_view escapes = "\"\\/bfnrt";
                    if (pos == text.size() || escapes.find(text[pos]) == text.npos) return false;
                    ++pos;
                }
            } else {
                if (static_cast<unsigned char>(text[pos]) < 32) return false;
                ++pos;
            }
        }
        return false;
    }

    bool value(int depth) {
        if (pos == text.size() || depth > 128) return false;
        if (text[pos] == '"') return quoted();
        if (text[pos] == '{' || text[pos] == '[') {
            const bool object = text[pos] == '{';
            ++pos;
            const char end = object ? '}' : ']';
            if (take(end)) return true;
            do {
                if (object && (!quoted() || !take(':'))) return false;
                if (!value(depth+1)) return false;
            } while (take(','));
            return take(end);
        }
        for (std::string_view word : {"null","true","false"}) {
            if (text.substr(pos,word.size()) == word) {
                pos += word.size();
                return true;
            }
        }
        return number();
    }

public:
    explicit PayloadCheck(const std::string& input) : text(input) {}
    bool valid() {
        return !text.empty() && text.front() == '{' && value(0) && pos == text.size();
    }
};
inline bool validPayload(const std::string& text) {
    return csv::validUtf8(text) && PayloadCheck(text).valid();
}
} // namespace sr::history
