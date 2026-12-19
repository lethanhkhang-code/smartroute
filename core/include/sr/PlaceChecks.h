// N4. Dung chung khi doc kho, kiem gia va tao Place.
#pragma once
#include "sr/Common.h"
namespace sr {
inline void checkPlaceId(const std::string& id) {
    const char* spaces = " \t\n\r\f\v";
    if (id.empty() || id == kStartId || id.find_first_not_of(spaces) != 0 ||
        id.find_last_not_of(spaces) != id.size()-1)
        throw InvalidInput("invalid place id");
}
inline void checkDate(const std::string& date) {
    if (date.size()!=10 || date[4]!='-' || date[7]!='-') throw InvalidInput("date format");
    for (std::size_t i=0; i<10; ++i)
        if (i!=4 && i!=7 && (date[i]<'0' || date[i]>'9')) throw InvalidInput("date digit");
    int y=std::stoi(date.substr(0,4)), m=std::stoi(date.substr(5,2)), d=std::stoi(date.substr(8,2));
    bool leap=y%4==0 && (y%100!=0 || y%400==0);
    const int days[]={0,31,leap?29:28,31,30,31,30,31,31,30,31,30,31};
    if (y==0 || m<1 || m>12 || d<1 || d>days[m]) throw InvalidInput("calendar date");
}
}
