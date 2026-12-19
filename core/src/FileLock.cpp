#include "sr/FileLock.h"
#include "sr/Common.h"
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <filesystem>
#else
#include <cerrno>
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#endif

namespace sr {
// RAII: khoa tu luc mo den het pham vi, ke ca khi co ngoai le.
// Khong xoa tep khoa vi tien trinh khac co the dang doi tren cung tep.
FileLock::FileLock(const std::string& path) {
    if (path.empty() || path.find('\0') != std::string::npos) throw DataError("invalid lock path");
#ifdef _WIN32
    handle_ = CreateFileW(std::filesystem::u8path(path).c_str(), GENERIC_READ | GENERIC_WRITE,
                          FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (handle_ == INVALID_HANDLE_VALUE) throw DataError("open lock: " + path);
    OVERLAPPED offset{};
    if (!LockFileEx(handle_, LOCKFILE_EXCLUSIVE_LOCK, 0, 1, 0, &offset)) {
        CloseHandle(handle_);
        throw DataError("lock: " + path);
    }
#else
    fd_ = ::open(path.c_str(), O_CREAT | O_RDWR | O_CLOEXEC, 0644);
    if (fd_ < 0) throw DataError("open lock: " + path);
    while (flock(fd_, LOCK_EX) != 0) {
        if (errno == EINTR) continue;
        ::close(fd_);
        throw DataError("lock: " + path);
    }
#endif
}

FileLock::~FileLock() {
#ifdef _WIN32
    OVERLAPPED offset{};
    UnlockFileEx(handle_, 0, 1, 0, &offset);
    CloseHandle(handle_);
#else
    flock(fd_, LOCK_UN);
    ::close(fd_);
#endif
}
} // namespace sr
