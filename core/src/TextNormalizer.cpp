// N4. Chuyen chu Viet ve khoa ASCII, ten hien thi van giu UTF-8 goc.
#include "sr/manual/TextNormalizer.h"
namespace sr::manual {
namespace {
char baseLetter(const std::string& letter) {
    static const std::string groups[] = {
        u8"àáảãạăằắẳẵặâầấẩẫậÀÁẢÃẠĂẰẮẲẴẶÂẦẤẨẪẬ",
        u8"đĐ", u8"èéẻẽẹêềếểễệÈÉẺẼẸÊỀẾỂỄỆ", u8"ìíỉĩịÌÍỈĨỊ",
        u8"òóỏõọôồốổỗộơờớởỡợÒÓỎÕỌÔỒỐỔỖỘƠỜỚỞỠỢ",
        u8"ùúủũụưừứửữựÙÚỦŨỤƯỪỨỬỮỰ", u8"ỳýỷỹỵỲÝỶỸỴ"
    };
    for (int i=0; i<7; ++i)
        if (groups[i].find(letter)!=std::string::npos) return "adeiouy"[i];
    return 0;
}
}
std::string searchKey(const std::string& utf8) {
    std::string result;
    result.reserve(utf8.size());
    const std::string marks = u8"\u0300\u0301\u0303\u0309\u0323\u0302\u0306\u031B";
    for (std::size_t i=0; i<utf8.size();) {
        const unsigned char c=utf8[i];
        if (c<128) {
            result += static_cast<char>(c>='A' && c<='Z' ? c-'A'+'a' : c);
            ++i;
            continue;
        }
        std::size_t n = c<0xe0 ? 2 : c<0xf0 ? 3 : 4;
        if (c<0xc2 || c>0xf4 || n>utf8.size()-i) throw InvalidInput("UTF-8");
        for (std::size_t j=1; j<n; ++j)
            if ((utf8[i+j]&0xc0)!=0x80) throw InvalidInput("UTF-8 continuation");
        const unsigned char b=utf8[i+1];
        if ((c==0xe0 && b<0xa0) || (c==0xed && b>=0xa0) ||
            (c==0xf0 && b<0x90) || (c==0xf4 && b>=0x90)) throw InvalidInput("UTF-8 range");
        auto letter=utf8.substr(i,n);
        i+=n;
        if (marks.find(letter)!=std::string::npos) continue;
        char base=baseLetter(letter);
        if (base) result+=base;
        else result+=letter;
    }
    return result;
}
}
