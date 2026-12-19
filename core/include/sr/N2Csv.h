// N2. Doc tung dong CSV cua mang duong va bang gia.
#pragma once
#include "sr/Common.h"
#include <charconv>
#include <fstream>
#include <filesystem>
#include <utility>
#include <vector>

namespace sr::csv {
inline std::int64_t integer(const std::string& field) {
    std::int64_t value = 0;
    const char* end = field.data() + field.size();
    const auto result = std::from_chars(field.data(), end, value);
    if (result.ec != std::errc{} || result.ptr != end) throw InvalidInput("invalid integer");
    return value;
}

// Kiem tra UTF-8 ngay tren dong goc de bao dung vi tri loi.
inline bool validUtf8(const std::string& line) {
    std::size_t i = 0;
    while (i < line.size()) {
        const unsigned char lead = line[i++];
        if (lead < 128) continue;
        if (lead < 0xC2 || lead > 0xF4) return false;
        int remaining = 1;
        if (lead >= 0xE0) remaining = 2;
        if (lead >= 0xF0) remaining = 3;
        if (i == line.size()) return false;
        const unsigned char second = line[i];
        // Loai ma qua dai, vung surrogate va ma lon hon U+10FFFF.
        if (lead == 0xE0 && second < 0xA0) return false;
        if (lead == 0xED && second >= 0xA0) return false;
        if (lead == 0xF0 && second < 0x90) return false;
        if (lead == 0xF4 && second >= 0x90) return false;
        for (int j = 0; j < remaining; ++j) {
            if (i == line.size()) return false;
            const unsigned char byte = line[i++];
            if (byte < 0x80 || byte > 0xBF) return false;
        }
    }
    return true;
}

class Reader {
    std::string path_;
    std::ifstream input_;
    std::size_t line_ = 0;

    bool readLine(std::string& line) {
        while (std::getline(input_, line)) {
            ++line_;
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line_ == 1 && line.compare(0, 3, "\xEF\xBB\xBF") == 0) line.erase(0, 3);
            if (line.find('\0') != std::string::npos || line.find('\x1a') != std::string::npos)
                fail("invalid control character");
            if (!validUtf8(line)) fail("invalid UTF-8");
            if (!line.empty()) return true;
        }
        if (input_.bad()) fail("read error");
        return false;
    }

public:
    Reader(const std::string& path, const std::string& header) : path_(path), input_(std::filesystem::u8path(path), std::ios::binary) {
        if (!input_) fail("cannot open file");
        std::string line;
        if (!readLine(line) || line != header) fail("invalid header");
    }

    [[noreturn]] void fail(const std::string& message) const {
        throw DataError(path_ + ":" + std::to_string(line_) + ": " + message);
    }

    bool next(std::vector<std::string>& fields, std::size_t count) {
        std::string line;
        if (!readLine(line)) return false;
        fields.clear();
        std::size_t i = 0;
        while (true) {
            std::string field;
            if (i < line.size() && line[i] == '"') {
                // Trong cot co ngoac kep, hai dau kep lien nhau la mot ky tu kep.
                ++i;
                while (true) {
                    if (i == line.size()) fail("unclosed quote");
                    char c = line[i++];
                    if (c == '"') {
                        if (i == line.size() || line[i] != '"') break;
                        ++i;
                    }
                    field += c;
                }
            } else {
                while (i < line.size() && line[i] != ',') {
                    if (line[i] == '"') fail("unexpected quote");
                    field += line[i++];
                }
            }
            if (fields.size() == count) fail("too many columns");
            fields.push_back(std::move(field));
            if (i == line.size()) break;
            if (line[i] != ',') fail("expected comma");
            ++i;
        }
        if (fields.size() != count) fail("wrong number of columns");
        return true;
    }
};
} // namespace sr::csv
