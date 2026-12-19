// Khung kiểm thử tối thiểu không phụ thuộc thư viện ngoài (kết quả: PASS | FAIL | TODO).
#pragma once

#include <cmath>
#include <cstring>
#include <functional>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "sr/Common.h"

namespace tk {

// Ngoại lệ biểu diễn một kiểm chứng thất bại trong ca kiểm thử.
struct Failure : std::runtime_error {
    using std::runtime_error::runtime_error;
};

// Mô tả một ca kiểm thử đã đăng ký.
struct Case {
    const char* owner;         // Mã thành viên sở hữu ca test (vd "N2")
    const char* name;          // Tên mô tả ngắn của ca test
    std::function<void()> fn;  // Hàm thực thi ca kiểm thử
};

// Danh sách đăng ký toàn cục (khởi tạo an toàn theo mẫu Meyers singleton).
inline std::vector<Case>& registry() {
    static std::vector<Case> r;
    return r;
}

// Đối tượng tĩnh tự động đăng ký ca test vào registry trước khi vào main.
struct Reg {
    Reg(const char* o, const char* n, std::function<void()> f) {
        registry().push_back({o, n, std::move(f)});
    }
};

// Ném ngoại lệ Failure kèm vị trí tệp, dòng và thông điệp lỗi.
inline void fail(const char* file, int line, const std::string& msg) {
    // Ghép vị trí lỗi và nội dung kiểm chứng
    std::ostringstream o;
    o << file << ':' << line << ": " << msg;
    throw Failure(o.str());
}

// Chạy toàn bộ ca kiểm thử (hoặc lọc theo đối số owner, vd: contract_tests N2).
inline int runAll(int argc, char** argv) {
    // Đọc bộ lọc thành viên nếu được truyền qua dòng lệnh
    const char* only = argc > 1 ? argv[1] : nullptr;
    int pass = 0;
    int failN = 0;
    int todo = 0;

    // Duyệt và thực thi từng ca test đã đăng ký
    for (const auto& c : registry()) {
        // Bỏ qua nếu không khớp mã thành viên đang lọc
        if (only && std::strcmp(only, c.owner) != 0) {
            continue;
        }

        std::string status;
        std::string detail;

        // Phân loại kết quả thực thi: PASS, TODO (NotImplemented) hoặc FAIL
        try {
            c.fn();
            status = "PASS";
            ++pass;
        } catch (const sr::NotImplemented& e) {
            status = "TODO";
            detail = e.what();
            ++todo;
        } catch (const Failure& e) {
            status = "FAIL";
            detail = e.what();
            ++failN;
        } catch (const std::exception& e) {
            status = "FAIL";
            detail = std::string("unexpected exception: ") + e.what();
            ++failN;
        }

        // In kết quả từng ca test
        std::cout << status << "  [" << c.owner << "] " << c.name;
        if (!detail.empty()) {
            std::cout << "  -- " << detail;
        }
        std::cout << '\n';
    }

    // In tổng kết số lượng PASS / FAIL / TODO và trả mã thoát
    std::cout << "\nTong: " << pass << " PASS, " << failN << " FAIL, " << todo << " TODO\n";
    return failN == 0 && pass + todo > 0 ? 0 : 1;
}

}  // namespace tk

// --- Macro đăng ký ca kiểm thử ---

#define TK_CAT2(a, b) a##b
#define TK_CAT(a, b) TK_CAT2(a, b)

// Khai báo và tự động đăng ký một ca test theo mã thành viên và tên.
#define TEST(owner, name)                                                              \
    static void TK_CAT(tk_fn_, __LINE__)();                                            \
    static tk::Reg TK_CAT(tk_reg_, __LINE__)(owner, name, TK_CAT(tk_fn_, __LINE__));   \
    static void TK_CAT(tk_fn_, __LINE__)()

// --- Macro kiểm chứng ---

// Kiểm tra điều kiện đúng; sai thì báo lỗi tại dòng hiện tại.
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            tk::fail(__FILE__, __LINE__, "CHECK(" #cond ")");                    \
        }                                                                        \
    } while (0)

// Kiểm tra bằng nhau giữa hai biểu thức và in giá trị khi lệch.
#define CHECK_EQ(a, b)                                                                                       \
    do {                                                                                                     \
        const auto tk_a = (a);                                                                               \
        const auto tk_b = (b);                                                                               \
        if (!(tk_a == tk_b)) {                                                                               \
            std::ostringstream tk_o;                                                                         \
            tk_o << #a " == " #b " (" << tk_a << " vs " << tk_b << ")";                                      \
            tk::fail(__FILE__, __LINE__, tk_o.str());                                                        \
        }                                                                                                    \
    } while (0)

// Kiểm tra hai số thực gần nhau trong sai số eps.
#define CHECK_NEAR(a, b, eps)                                                                        \
    do {                                                                                             \
        if (!(std::fabs((a) - (b)) <= (eps))) {                                                      \
            tk::fail(__FILE__, __LINE__, "CHECK_NEAR(" #a ", " #b ")");                              \
        }                                                                                            \
    } while (0)

// Kiểm tra biểu thức ném đúng kiểu ngoại lệ Type (NotImplemented luôn được ném tiếp để tính TODO).
#define CHECK_THROWS(expr, Type)                                                                     \
    do {                                                                                             \
        bool tk_ok = false;                                                                          \
        try {                                                                                        \
            (void)(expr);                                                                            \
        } catch (const sr::NotImplemented&) {                                                        \
            throw;                                                                                   \
        } catch (const Type&) {                                                                      \
            tk_ok = true;                                                                            \
        } catch (...) {                                                                              \
        }                                                                                            \
        if (!tk_ok) {                                                                                \
            tk::fail(__FILE__, __LINE__, "CHECK_THROWS(" #expr ", " #Type ")");                      \
        }                                                                                            \
    } while (0)
