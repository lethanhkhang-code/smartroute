#pragma once
#include <filesystem>
#include <memory>
#include <string>
#include <vector>
// Windows truyen dong lenh UTF-16. Chuyen mot lan truoc khi doc co va duong dan.
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#endif
inline std::vector<std::string> utf8Args(int argc, char** argv) {
#ifdef _WIN32
    (void)argv;
    wchar_t** wide = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!wide) throw std::runtime_error("arguments");
    std::unique_ptr<wchar_t*, decltype(&LocalFree)> owner(wide, LocalFree);
    std::vector<std::string> args;
    for(int i=0;i<argc;++i) args.push_back(std::filesystem::path(wide[i]).u8string());
    return args;
#else
    return std::vector<std::string>(argv,argv+argc);
#endif
}
